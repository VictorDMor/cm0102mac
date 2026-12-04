"""Pins MATCH_OFFICIAL.CPP's inventory (tools/match_official_audit.py) to the private export: entries, ends, digests, the unit's callers
(the match set-up's constructors and destructor, the match-contact forwarders, the unit's own Random), the routine lines and the
generator's hooks. The export is required evidence: without it the suite fails ("cannot be certified")."""
from contextlib import closing
from pathlib import Path
import json
import sqlite3
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import match_official_audit as audit
from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / '.local/current/export'
DIGESTS = {
    0x1021b010: "6391a0a684049c56", 0x1021b020: "5bf7a789bc21d6ab", 0x1021b2a0: "ef4506279fd7480f", 0x1021b820: "9c18376e691f1af1",
    0x1021b860: "047d04ed6e88f6e9", 0x1021bec0: "fc71f695e43ec643", 0x1021c260: "38cecbb8600ca08a", 0x10221e00: "5bb2036f60f948b6",
    0x10222290: "b061ac83df8c2d6d", 0x10223100: "02fe150331f36e34",
}
# The direct callers outside the unit (the match set-up and the contact forwarders), and the number inside it.
EXTERNAL_CALLERS = {
    0x1021b010: {0x101d1730}, 0x1021b020: {0x101d25a4, 0x101d25bc, 0x101d25d4}, 0x1021b2a0: set(), 0x1021b820: {0x101d3ed4},
    0x1021b860: {0x101f50fc}, 0x1021bec0: {0x101f51cc}, 0x1021c260: {0x101f50a4}, 0x10221e00: {0x101f516c},
    0x10222290: {0x101f526c}, 0x10223100: {0x101f521c},
}
INTERNAL_CALLS_OF_RANDOM = 64


def export_db():
    path = EXPORT / 'instructions.sqlite'
    if not path.is_file():
        raise AssertionError("Private export unavailable: MATCH_OFFICIAL's inventory cannot be certified")
    return sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)


class MatchOfficialAudit(unittest.TestCase):
    def test_inventory(self):
        self.assertEqual(len(audit.ROUTINES), 10)
        self.assertEqual(set(DIGESTS), set(audit.ENTRIES))
        with closing(export_db()) as db:
            total = 0
            for entry, end in audit.ROUTINES:
                records = routine_records(db, entry, end)
                self.assertEqual([r["address"] for r in records], [a for a in range(entry, end, 4) if a not in audit.UNREACHABLE], hex(entry))
                self.assertEqual(digest(records), DIGESTS[entry], hex(entry))
                self.assertEqual(records[-1]["assembly"], "blr", hex(entry))
                total += len(records)
            self.assertEqual(total, 8725)
        # The routines tile the unit: the next entry follows each end by the compiler's alignment words only.
        self.assertEqual(audit.ENTRIES[0], audit.MODULE[0])
        for entry, following in zip(audit.ENTRIES, audit.ENTRIES[1:] + (audit.MODULE[1],)):
            self.assertLessEqual(following - audit.END[entry], 12, hex(entry))

    def test_callers(self):
        with closing(export_db()) as db:
            calls = {}
            for (body,) in db.execute("SELECT body FROM instructions WHERE body LIKE '%\"assembly\":\"b%0x1021%' OR body LIKE '%\"assembly\":\"b%0x1022%'"):
                record = json.loads(body)
                parts = record["assembly"].split()
                if parts[0] in ("bl", "b") and parts[-1].startswith("0x") and int(parts[-1], 16) in audit.END:
                    calls.setdefault(int(parts[-1], 16), []).append((parts[0], record["address"]))
        for entry in audit.ENTRIES:
            inside = [site for kind, site in calls.get(entry, []) if audit.MODULE[0] <= site < audit.MODULE[1]]
            outside = {site for kind, site in calls.get(entry, []) if not audit.MODULE[0] <= site < audit.MODULE[1]}
            self.assertEqual(outside, EXTERNAL_CALLERS[entry], hex(entry))
            self.assertEqual(len(inside), INTERNAL_CALLS_OF_RANDOM if entry == 0x1021b2a0 else 0, hex(entry))
            self.assertTrue(all(kind == "bl" for kind, _ in calls.get(entry, [])), hex(entry))

    def test_routine_lines(self):
        listed = audit.rewritten(drafts=True)
        owned = [e for e in audit.ENTRIES if audit.OWNER[e] == "match_official"]
        self.assertEqual([(e, x) for e, x, _ in listed], sorted((e, audit.END[e]) for e in owned))
        self.assertEqual({e: d for e, _, d in listed}, {e: DIGESTS[e] for e in owned})
        self.assertEqual(audit.rewritten(), listed)  # all ten routed
        self.assertEqual(set(audit.MATCH_OFFICIAL_HOOKED), set(owned))
        self.assertEqual(audit.REQUIRED, set(owned))
        self.assertEqual(set(owned), set(audit.ENTRIES))  # the module is complete: every entry is this unit's C++

    def test_hooks(self):
        with closing(export_db()) as db:
            audit.require_match_official_index(db)
        code = "i_1021b860: " + audit.match_official_hook(0x1021b860) + " s.step(0x1021b860); i_1021b864:"
        audit.require_match_official_hooks(0x1021b, [{"address": 0x1021b860}], code)
        with self.assertRaises(ValueError):
            audit.require_match_official_hooks(0x1021b, [{"address": 0x1021b860}], "i_1021b860: s.step(0x1021b860); i_1021b864:")
        # An entry the page does not hold carries no requirement; a hook before the step is required for each of the ten.
        for entry in audit.ENTRIES:
            hooked = "i_%x: " % entry + audit.match_official_hook(entry) + " s.step(0x%x); i_%x:" % (entry, entry + 4)
            audit.require_match_official_hooks(entry >> 12, [{"address": entry}], hooked)
            with self.assertRaises(ValueError):
                audit.require_match_official_hooks(entry >> 12, [{"address": entry}], "i_%x: s.step(0x%x); i_%x:" % (entry, entry, entry + 4))


if __name__ == "__main__":
    unittest.main()
