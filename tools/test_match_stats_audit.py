"""Pins MATCH_STATS.CPP's inventory (tools/match_stats_audit.py) to the private export: the twelve entries, their ends and digests, the callers
(the match day's entry after a match, the record build's four, the screens' queries), the one function-pointer entry (the incidents' comparator,
reached only through its descriptor at 0x108b8cdc, which TOC -0x5180 holds), the jump table, the unit's TOC slots, the routine lines and the
generator's hooks. The export is required evidence: without it the suite fails ("cannot be certified")."""
from contextlib import closing
from pathlib import Path
import hashlib
import json
import re
import sqlite3
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import match_stats_audit as audit
from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / '.local/current/export'
DIGESTS = {
    0x1029e610: "1276787be5372e8c", 0x1029e970: "d55c98b88c9e0016", 0x1029e9e0: "0fda172a8a81fa25", 0x1029eb20: "678e9b24bf404b27",
    0x1029ec40: "667135630384fd1e", 0x1029eec0: "50ee589ab9ffdcbc", 0x1029f320: "327caec4fa8aa55d", 0x1029f600: "452a49009ecc3c5a",
    0x1029f920: "002ca3a160a5e8e5", 0x102a07b0: "1cf0fc3111080fd9", 0x102a0bd0: "c943c9196b550de5", 0x102a0f80: "8714d43b57928b85",
}
INSTRUCTIONS = {
    0x1029e610: 212, 0x1029e970: 26, 0x1029e9e0: 80, 0x1029eb20: 71, 0x1029ec40: 159, 0x1029eec0: 277, 0x1029f320: 181, 0x1029f600: 198,
    0x1029f920: 931, 0x102a07b0: 263, 0x102a0bd0: 235, 0x102a0f80: 57,
}
# The direct callers outside the unit (a `bl` each), and inside it. Two entries have many callers (the screens): their count and the hash of
# their sorted sites are pinned.
EXTERNAL_CALLERS = {
    0x1029e610: {0x10344b7c, 0x103498b8}, 0x1029e970: {0x1034e1f8}, 0x1029e9e0: {0x101cbff8, 0x101cc358, 0x101ccc9c, 0x101cd828, 0x101ced48},
    0x1029eec0: set(), 0x1029f320: set(), 0x1029f600: {0x1028f370, 0x102a88c4, 0x103c4d18}, 0x1029f920: {0x101ccd88, 0x101cd178, 0x10371c9c},
    0x102a07b0: set(), 0x102a0bd0: {0x1034cc50}, 0x102a0f80: set(),
}
MANY_CALLERS = {0x1029eb20: (54, "212fd62b3849715c"), 0x1029ec40: (9, "a1b8010070744bc9")}
INTERNAL_CALLERS = {0x1029eec0: {0x1029eb04}, 0x1029f320: {0x1029f170}, 0x1029f920: {0x1029eac8}, 0x102a07b0: {0x1029e758}}
SWITCH_TARGETS = [0x1029f5ac, 0x1029f5a4, 0x1029f5ac, 0x1029f5ac, 0x1029f5ac, 0x1029f59c, 0x1029f520, 0x1029f5ac, 0x1029f4a0, 0x1029f59c]
SLOT_USERS = {-0x5184: 1, -0x5180: 1, -0x517c: 1, -0x5178: 1, -0x5174: 9, -0x5170: 1, -0x516c: 1}


def export_db():
    path = EXPORT / 'instructions.sqlite'
    if not path.is_file():
        raise AssertionError("Private export unavailable: MATCH_STATS's inventory cannot be certified")
    return sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)


def segment_words():
    metadata = json.loads((EXPORT / "program.json").read_text())
    segments = [(s["address"], (EXPORT / s["file"]).read_bytes()) for s in metadata["segments"] if s.get("initialized") and "file" in s]

    def word(address):
        for start, data in segments:
            if start <= address and address + 4 <= start + len(data):
                return struct.unpack_from(">I", data, address - start)[0]
        return None
    return segments, word


class MatchStatsAudit(unittest.TestCase):
    def test_inventory(self):
        self.assertEqual(len(audit.ROUTINES), 12)
        self.assertEqual(set(DIGESTS), set(audit.ENTRIES))
        with closing(export_db()) as db:
            total = 0
            for entry, end in audit.ROUTINES:
                records = routine_records(db, entry, end)
                self.assertEqual([r["address"] for r in records], [a for a in range(entry, end, 4) if a not in audit.UNREACHABLE], hex(entry))
                self.assertEqual(digest(records), DIGESTS[entry], hex(entry))
                self.assertEqual(len(records), INSTRUCTIONS[entry], hex(entry))
                self.assertEqual(records[-1]["assembly"], "blr", hex(entry))
                total += len(records)
            self.assertEqual(total, 2690)
        # The routines tile the unit: the next entry follows each end by the compiler's alignment words only.
        self.assertEqual(audit.ENTRIES[0], audit.MODULE[0])
        for entry, following in zip(audit.ENTRIES, audit.ENTRIES[1:] + (audit.MODULE[1],)):
            self.assertLessEqual(following - audit.END[entry], 12, hex(entry))
        self.assertEqual(audit.END[audit.ENTRIES[-1]], audit.MODULE[1])

    def test_callers(self):
        with closing(export_db()) as db:
            calls = {}
            for (body,) in db.execute("SELECT body FROM instructions WHERE body LIKE '%\"assembly\":\"b%0x1029%' OR body LIKE '%\"assembly\":\"b%0x102a%'"):
                record = json.loads(body)
                parts = record["assembly"].split()
                if parts[0] in ("bl", "b") and parts[-1].startswith("0x") and int(parts[-1], 16) in audit.END:
                    calls.setdefault(int(parts[-1], 16), []).append((parts[0], record["address"]))
        for entry in audit.ENTRIES:
            sites = calls.get(entry, [])
            inside = {site for kind, site in sites if audit.MODULE[0] <= site < audit.MODULE[1]}
            outside = sorted(site for kind, site in sites if not audit.MODULE[0] <= site < audit.MODULE[1])
            if entry in MANY_CALLERS:
                count, sites_hash = MANY_CALLERS[entry]
                self.assertEqual(len(outside), count, hex(entry))
                self.assertEqual(hashlib.sha256(",".join(hex(site) for site in outside).encode()).hexdigest()[:16], sites_hash, hex(entry))
            else:
                self.assertEqual(set(outside), EXTERNAL_CALLERS[entry], hex(entry))
            self.assertEqual(inside, INTERNAL_CALLERS.get(entry, set()), hex(entry))
            self.assertTrue(all(kind == "bl" for kind, _ in sites), hex(entry))

    def test_comparator_and_switch(self):
        segments, word = segment_words()
        # The comparator is no direct callee: its descriptor (code, TOC) is held at TOC -0x5180 and is the only word of the program that names it.
        self.assertEqual(word(audit.TOC - 0x5180), audit.COMPARATOR_DESCRIPTOR)
        self.assertEqual((word(audit.COMPARATOR_DESCRIPTOR), word(audit.COMPARATOR_DESCRIPTOR + 4)), (audit.COMPARATOR, audit.TOC))
        named = []
        for start, data in segments:
            for offset in range(0, len(data) - 3, 4):
                value = struct.unpack_from(">I", data, offset)[0]
                if value in audit.END or value == audit.COMPARATOR_DESCRIPTOR or (audit.MODULE[0] <= value < audit.MODULE[1] and value not in audit.END):
                    named.append((start + offset, value))
        table = word(audit.TOC + audit.SWITCH[1])
        expected = [(audit.TOC - 0x5180, audit.COMPARATOR_DESCRIPTOR), (audit.COMPARATOR_DESCRIPTOR, audit.COMPARATOR)]
        expected += [(table + 4 * n, target) for n, target in enumerate(SWITCH_TARGETS)]
        self.assertEqual(sorted(named), sorted(expected))
        self.assertEqual(audit.SWITCH[2], len(SWITCH_TARGETS))
        with closing(export_db()) as db:
            assembly = dict(db.execute("SELECT address, json_extract(body, '$.assembly') FROM instructions WHERE address BETWEEN ? AND ?",
                                       (audit.SWITCH[0] - 4 * 8, audit.SWITCH[0])))
        self.assertEqual(assembly[audit.SWITCH[0]], "bctr")
        self.assertEqual(assembly[audit.SWITCH[0] - 4], "mtspr CTR,r3")
        self.assertIn(f"lwz r3,-0x{-audit.SWITCH[1]:x}(r2)", assembly.values())
        # Every target of the table is inside the bucket routine.
        for target in SWITCH_TARGETS:
            self.assertTrue(0x1029f320 <= target < audit.END[0x1029f320])

    def test_unit_slots(self):
        pattern = re.compile(r"(?:lwz|lbz|lha|lhz|addi|stw) r\d+,(-0x51[0-9a-f]{2})\(r2\)")
        users = {}
        with closing(export_db()) as db:
            for address, text in db.execute("SELECT address, json_extract(body, '$.assembly') FROM instructions WHERE json_extract(body, '$.assembly') LIKE '%(r2)'"):
                match = pattern.fullmatch(text)
                if match and int(match.group(1), 16) in audit.SLOTS:
                    users.setdefault(int(match.group(1), 16), []).append(address)
        self.assertEqual({slot: len(sites) for slot, sites in users.items()}, SLOT_USERS)
        # Only the unit's own routines load its slots.
        for slot, sites in users.items():
            for site in sites:
                self.assertTrue(audit.MODULE[0] <= site < audit.MODULE[1], f"{site:x} loads slot {slot:x}")

    def test_routine_lines(self):
        listed = audit.rewritten(drafts=True)
        owned = [e for e in audit.ENTRIES if audit.OWNER[e] == "match_stats"]
        self.assertEqual([(e, x) for e, x, _ in listed], sorted((e, audit.END[e]) for e in owned))
        self.assertEqual({e: d for e, _, d in listed}, {e: DIGESTS[e] for e in owned})
        self.assertEqual(audit.rewritten(), listed)  # all twelve routed
        self.assertEqual(set(audit.MATCH_STATS_HOOKED), set(owned))
        self.assertEqual(audit.REQUIRED, set(owned))
        self.assertEqual(sorted(owned), sorted(audit.ENTRIES))

    def test_hooks(self):
        with closing(export_db()) as db:
            audit.require_match_stats_index(db)
        code = "i_1029f920: " + audit.match_stats_hook(0x1029f920) + " s.step(0x1029f920); i_1029f924:"
        audit.require_match_stats_hooks(0x1029f, [{"address": 0x1029f920}], code)
        with self.assertRaises(ValueError):
            audit.require_match_stats_hooks(0x1029f, [{"address": 0x1029f920}], "i_1029f920: s.step(0x1029f920); i_1029f924:")
        # Every entry of the unit carries its hook once, before its first step: a hook after the step, or a missing one, is refused.
        with self.assertRaises(ValueError):
            audit.require_match_stats_hooks(0x1029f, [{"address": 0x1029f600}], "i_1029f600: s.step(0x1029f600); " + audit.match_stats_hook(0x1029f600) + " i_1029f604:")
        with self.assertRaises(ValueError):
            audit.require_match_stats_hooks(0x1029f, [{"address": 0x1029f600}], "i_1029f600: s.step(0x1029f600); i_1029f604:")


if __name__ == "__main__":
    unittest.main()
