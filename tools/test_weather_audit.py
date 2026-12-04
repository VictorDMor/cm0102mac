"""Pins WEATHER.CPP's inventory (tools/weather_audit.py) to the private export: the sixteen entries, their ends and digests, the callers (the daily
update, the screens, the match set-up, the match day and the match record), the two jump tables (the zone value's and the weather text's), the unit's
TOC slots, the routine lines and the generator's hooks. The export is required evidence: without it the suite fails ("cannot be certified")."""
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
import weather_audit as audit
from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / '.local/current/export'
DIGESTS = {
    0x10432540: "f9469cde024e3ef3", 0x10432690: "68e8617b098b7435", 0x10432710: "d971290b84550ca4", 0x10432d90: "13c30731b8077373",
    0x10432ea0: "417736e481555d0f", 0x10433080: "a1dd98e1cff750a5", 0x10433410: "cb6a9754532cb1b2", 0x104339b0: "6efbecf38e5c858e",
    0x10433b80: "187fbb644b8b6af8", 0x10433da0: "be03b03f88f4a872", 0x10434ad0: "82b9fd7064202c36", 0x10434eb0: "30033841abed3f5f",
    0x10434fd0: "b802581042b8dbbe", 0x10435100: "138685985700207d", 0x104353f0: "4813b79cd6b11377", 0x10435520: "844429499124bff0",
}
INSTRUCTIONS = {
    0x10432540: 80, 0x10432690: 31, 0x10432710: 413, 0x10432d90: 66, 0x10432ea0: 120, 0x10433080: 225, 0x10433410: 357, 0x104339b0: 115,
    0x10433b80: 136, 0x10433da0: 844, 0x10434ad0: 245, 0x10434eb0: 69, 0x10434fd0: 73, 0x10435100: 185, 0x104353f0: 73, 0x10435520: 214,
}
# The direct callers outside the unit (a `bl` each), and inside it.
EXTERNAL_CALLERS = {
    0x10432540: {0x10346904, 0x1034b600}, 0x10432690: {0x1034e4a0}, 0x10432710: set(), 0x10432d90: set(), 0x10432ea0: set(),
    0x10433080: {0x1011920c, 0x10119804}, 0x10433410: {0x1002cc20, 0x1002cd98, 0x101d18d4, 0x1029fc14}, 0x104339b0: set(),
    0x10433b80: {0x1002cc34, 0x10291384}, 0x10433da0: {0x101cb1d8, 0x101d18fc}, 0x10434ad0: {0x1002cdac, 0x101d18e8},
    0x10434eb0: {0x1002cdc0}, 0x10434fd0: {0x101cb20c}, 0x10435100: {0x102be438}, 0x104353f0: {0x101cdb98}, 0x10435520: {0x102be40c},
}
INTERNAL_CALLERS = {
    0x10432710: {0x10432668}, 0x10432d90: {0x104329cc}, 0x10432ea0: {0x10432e04, 0x10432e24, 0x10432e44, 0x10432e64},
    0x10433410: {0x104340d0},
    0x104339b0: {0x1043376c, 0x104337b0, 0x104337d0, 0x104337f0, 0x10433810, 0x10433830, 0x10433850, 0x10433870, 0x10433880},
}
# The two jump tables' targets (the zone value's, then the weather text's).
SWITCH_TARGETS = (
    [0x10433a24, 0x104339fc, 0x10433a4c, 0x10433a7c, 0x10433a9c, 0x10433acc, 0x10433af4],
    [0x10433c58, 0x10433c84, 0x10433c94, 0x10433cb4, 0x10433d04, 0x10433ca4, 0x10433ce4, 0x10433cf4, 0x10433cc4, 0x10433cd4],
)
SWITCH_ROUTINES = (0x104339b0, 0x10433b80)
SLOT_USERS = {-0x4aa4: 1, -0x4aa0: 1, -0x4a9c: 3, -0x4a98: 8, -0x4a94: 1, -0x4a90: 1}
OWNED = (0x10433080, 0x10433410, 0x104339b0, 0x10433da0, 0x10434ad0)


def export_db():
    path = EXPORT / 'instructions.sqlite'
    if not path.is_file():
        raise AssertionError("Private export unavailable: WEATHER's inventory cannot be certified")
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


class WeatherAudit(unittest.TestCase):
    def test_inventory(self):
        self.assertEqual(len(audit.ROUTINES), 16)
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
            self.assertEqual(total, 3246)
        # The routines tile the unit: the next entry follows each end by the compiler's alignment words only.
        self.assertEqual(audit.ENTRIES[0], audit.MODULE[0])
        for entry, following in zip(audit.ENTRIES, audit.ENTRIES[1:] + (audit.MODULE[1],)):
            self.assertLessEqual(following - audit.END[entry], 12, hex(entry))
        self.assertEqual(audit.END[audit.ENTRIES[-1]], audit.MODULE[1])

    def test_callers(self):
        with closing(export_db()) as db:
            calls = {}
            for (body,) in db.execute("SELECT body FROM instructions WHERE body LIKE '%\"assembly\":\"b%0x1043%'"):
                record = json.loads(body)
                parts = record["assembly"].split()
                if parts[0] in ("bl", "b") and parts[-1].startswith("0x") and int(parts[-1], 16) in audit.END:
                    calls.setdefault(int(parts[-1], 16), []).append((parts[0], record["address"]))
        for entry in audit.ENTRIES:
            sites = calls.get(entry, [])
            inside = {site for kind, site in sites if audit.MODULE[0] <= site < audit.MODULE[1]}
            outside = {site for kind, site in sites if not audit.MODULE[0] <= site < audit.MODULE[1]}
            self.assertEqual(outside, EXTERNAL_CALLERS[entry], hex(entry))
            self.assertEqual(inside, INTERNAL_CALLERS.get(entry, set()), hex(entry))
            self.assertTrue(all(kind == "bl" for kind, _ in sites), hex(entry))

    def test_jump_tables(self):
        segments, word = segment_words()
        # No function pointer names a routine of the unit: the only words of the program that point into it are the two jump tables' entries.
        named = []
        for start, data in segments:
            for offset in range(0, len(data) - 3, 4):
                value = struct.unpack_from(">I", data, offset)[0]
                if audit.MODULE[0] <= value < audit.MODULE[1]:
                    named.append((start + offset, value))
        expected = []
        for (bctr, slot, count), targets in zip(audit.SWITCHES, SWITCH_TARGETS):
            table = word(audit.TOC + slot)
            self.assertEqual(count, len(targets))
            expected += [(table + 4 * n, target) for n, target in enumerate(targets)]
        self.assertEqual(sorted(named), sorted(expected))
        with closing(export_db()) as db:
            for (bctr, slot, count), targets, routine in zip(audit.SWITCHES, SWITCH_TARGETS, SWITCH_ROUTINES):
                assembly = dict(db.execute("SELECT address, json_extract(body, '$.assembly') FROM instructions WHERE address BETWEEN ? AND ?", (bctr - 4 * 12, bctr)))
                self.assertEqual(assembly[bctr], "bctr")
                self.assertRegex(assembly[bctr - 4], r"mtspr CTR,r\d+")
                self.assertTrue(any(re.fullmatch(rf"lwz r\d+,-0x{-slot:x}\(r2\)", text) for text in assembly.values()), hex(bctr))
                # Every target of a table is inside its routine.
                for target in targets:
                    self.assertTrue(routine <= target < audit.END[routine], hex(target))

    def test_unit_slots(self):
        pattern = re.compile(r"(?:lwz|lbz|lha|lhz|addi|stw) r\d+,(-0x4a[0-9a-f]{2})\(r2\)")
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
        owned = [e for e in audit.ENTRIES if audit.OWNER[e] == "weather"]
        self.assertEqual(owned, list(OWNED))
        self.assertEqual([(e, x) for e, x, _ in listed], sorted((e, audit.END[e]) for e in owned))
        self.assertEqual({e: d for e, _, d in listed}, {e: DIGESTS[e] for e in owned})
        self.assertEqual(audit.rewritten(), listed)  # all five routed
        self.assertEqual(set(audit.WEATHER_HOOKED), set(owned))
        self.assertEqual(audit.REQUIRED, set(owned))

    def test_hooks(self):
        with closing(export_db()) as db:
            audit.require_weather_index(db)
        code = "i_10433da0: " + audit.weather_hook(0x10433da0) + " s.step(0x10433da0); i_10433da4:"
        audit.require_weather_hooks(0x10433, [{"address": 0x10433da0}], code)
        with self.assertRaises(ValueError):
            audit.require_weather_hooks(0x10433, [{"address": 0x10433da0}], "i_10433da0: s.step(0x10433da0); i_10433da4:")
        # A hook after the step is refused, and so is a hook on an entry the unit does not route (the weather text).
        with self.assertRaises(ValueError):
            audit.require_weather_hooks(0x10433, [{"address": 0x10433da0}], "i_10433da0: s.step(0x10433da0); " + audit.weather_hook(0x10433da0) + " i_10433da4:")
        with self.assertRaises(ValueError):
            audit.require_weather_hooks(0x10433, [{"address": 0x10433b80}], "i_10433b80: " + audit.weather_hook(0x10433b80) + " s.step(0x10433b80); i_10433b84:")


if __name__ == "__main__":
    unittest.main()
