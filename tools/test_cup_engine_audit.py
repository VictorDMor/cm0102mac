"""Pins the cup engine's inventory (tools/cup_engine_audit.py) to the private export: entries, ends, digests, roles, the vtables
decoded from segment-1.bin, the constructors' callers, the routine lines and the generator's hooks. The export is required
evidence: without it the suite fails ("cannot be certified")."""
from contextlib import closing
from pathlib import Path
import re
import sqlite3
import struct
import sys
import unittest
import unittest.mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cup_engine_audit as audit
import league_engine_audit
from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / '.local/current/export'
SEGMENT_BASE = 0x108b3a90
DIGESTS = {
    0x104c3280: "1097e040a84fffb7", 0x104c3560: "f51a64354da3f3d1", 0x104c3650: "f63b1af3df6fc040", 0x104c37e0: "c946cdbd37c022ea",
    0x104c3a70: "925719a74e9cb3d2", 0x104c3cc0: "b9f7e8e01d53f125", 0x104c6930: "d61b93ff559eb4f3", 0x104c6c00: "a24de1a65884e1a0",
    0x104c6cf0: "fc9411dbd4a3ce43", 0x104c7150: "9bea90fd3e4f32df", 0x104c7480: "748df733738ed40f", 0x104c76d0: "867f51234ce9a906",
    0x104c1d00: "f8b23a1f15c60ca5", 0x104c1fe0: "f20dc8f7cd8f1271", 0x104c20d0: "64eed13d73ddf9e1", 0x104c26f0: "f48bddeb93b44e7c",
    0x104c2940: "b08e733d53d751da", 0x104c2ef0: "d9f05a1dab88b8e4", 0x104c3140: "84d0528a59bf2f7c", 0x104c31a0: "e182b140daed7275",
    0x104c3250: "05e97f944a66d9c1",
    0x104c3d20: "03ff7434c6a47d02", 0x104c4010: "9b45e6ba257e40cb", 0x104c4100: "3f17fead1d5157b1", 0x104c4930: "adcc8dc791b79de3",
    0x104c5850: "c0ab4aecd59bb821", 0x104c5dd0: "be822b43a568213c", 0x104c6020: "cbbce1b724525b1d", 0x104c6080: "941ee8cbdbbdcc3a",
    0x104c6400: "91b8abbb6d4d2eea", 0x104c64a0: "83c9ac8ddccb4cba", 0x104c6510: "ee0c136491402071", 0x104c65a0: "54870ecdb1188abf",
    0x104c67a0: "91e83f91f05d079e",
    0x104bfd60: "c682a818bfc27a3c", 0x104c0120: "93605494d35aa7fa", 0x104c0280: "c9ce432dc851e79a", 0x104c0800: "4ae777a03a00ba4a",
    0x104c0930: "103b4ee5d3f62138", 0x104c0a50: "1624641166d44b92", 0x104c0e60: "062b9082cf323567", 0x104c0ec0: "1cb19b5f32969ad0",
    0x104c0f00: "1a817e533720797e", 0x104c1380: "b98b6fd55176aa96", 0x104c1560: "9af2a4385991ae5f", 0x104c1620: "689d63df06be9a25",
    0x104c1870: "afa1de483bc8b792", 0x104c19d0: "dc8d9dea7bf02131", 0x104c1c70: "7bc744b8b3b253d5",
}
# The routed modules (the rest are drafts).
ROUTED = frozenset({"CHARITY", "TROPHY", "CC", "FA", "AUTO"})


def export_db():
    path = EXPORT / 'instructions.sqlite'
    if not path.is_file():
        raise AssertionError("Private export unavailable: the cup engine's inventory cannot be certified")
    return sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)


class CupEngineAudit(unittest.TestCase):
    def test_inventory(self):
        self.assertEqual(len(audit.ROUTINES), 49)
        self.assertEqual(set(DIGESTS), set(audit.ENTRIES))
        with closing(export_db()) as db:
            total = 0
            for entry, end in audit.ROUTINES:
                records = routine_records(db, entry, end)
                self.assertEqual([r["address"] for r in records], [a for a in range(entry, end, 4) if a not in audit.UNREACHABLE], hex(entry))
                self.assertEqual(digest(records), DIGESTS[entry], hex(entry))
                self.assertIn(records[-1]["assembly"], ("blr",), hex(entry))
                total += len(records)
            self.assertEqual(total, 7712)
            # Each module's routines tile its span (the zero words of the padding aside).
            for key, (first, last, *_) in audit.MODULES.items():
                entries = sorted(e for e in audit.ENTRIES if audit.module_of(e) == key)
                self.assertEqual(entries[0], first)
                for entry, following in zip(entries, entries[1:] + [last]):
                    self.assertLessEqual(following - audit.END[entry], 12, hex(entry))

    def test_vtables(self):
        segment = (EXPORT / 'segment-1.bin').read_bytes()
        word = lambda address: struct.unpack(">I", segment[address - SEGMENT_BASE:address - SEGMENT_BASE + 4])[0]
        toc = 0x108bba90
        for key, (first, last, slot, vtable) in audit.MODULES.items():
            self.assertEqual(word(toc + slot), vtable, key)
            slots = {s: word(word(vtable + s)) for s in range(0, audit.VTABLE_WORDS * 4, 4) if word(vtable + s)}
            own = {s: e for s, e in slots.items() if first <= e < last}
            expected = {audit.VTABLE_SLOTS[audit.ROLE[e]]: e for e in audit.ENTRIES
                        if audit.module_of(e) == key and audit.ROLE[e] in audit.VTABLE_SLOTS}
            self.assertEqual(own, expected, key)

    def test_callers(self):
        with closing(export_db()) as db:
            calls = {}
            # (0x104bf...: the Auto Windscreens Shield's constructor.)
            for (body,) in db.execute("SELECT body FROM instructions WHERE body LIKE '%\"bl 0x104c%' OR body LIKE '%\"bl 0x104bf%'"):
                text = __import__("json").loads(body)
                target = int(text["assembly"].split()[-1], 16)
                calls.setdefault(target, set()).add(text["address"])
            for entry, site in audit.CONSTRUCTOR_CALLS.items():
                self.assertEqual(calls.get(entry), {site}, hex(entry))
            for entry in audit.ENTRIES:
                if audit.ROLE[entry] == "select_entrants":
                    callers = {next(e for e in audit.ENTRIES if e <= a < audit.END[e]) for a in calls.get(entry, ())}
                    # The Auto Windscreens Shield's new_season inlines it.
                    expected = ({"daily_update"} if audit.module_of(entry) in ("CC", "FA")
                                else {"construct"} if audit.module_of(entry) == "AUTO" else {"construct", "new_season"})
                    self.assertEqual({audit.ROLE[e] for e in callers}, expected, hex(entry))
                elif audit.ROLE[entry] == "random":
                    callers = {next(e for e in audit.ENTRIES if e <= a < audit.END[e]) for a in calls.get(entry, ())}
                    self.assertEqual({audit.ROLE[e] for e in callers}, {"select_entrants", "random"}, hex(entry))
                elif audit.ROLE[entry] in ("select_pool", "create_sections", "create_final"):
                    callers = {next(e for e in audit.ENTRIES if e <= a < audit.END[e]) for a in calls.get(entry, ())}
                    expected = {"advance_stage"} if audit.ROLE[entry] == "create_final" else {"construct", "new_season"}
                    self.assertEqual({audit.ROLE[e] for e in callers}, expected, hex(entry))
                elif audit.ROLE[entry] != "construct":
                    self.assertNotIn(entry, calls, hex(entry))

    def test_shapes(self):
        # The clones the design names: destroy, new_season and configure one shape across the two cups.
        # (shape_key names a family's own callees by the family's ends: the cup engine's here)
        with closing(export_db()) as db, unittest.mock.patch.object(league_engine_audit, "END", audit.END):
            shapes = {e: league_engine_audit.shape_key(routine_records(db, e, x)) for e, x in audit.ROUTINES}
        # destroy one shape in all three; new_season in the two set up at construction (the League Cup's waits for its daily).
        # (The Auto Windscreens Shield's destroy also frees its stages and pool: its own.)
        for role, modules in (("destroy", set(audit.MODULES) - {"AUTO"}), ("new_season", {"CHARITY", "TROPHY"})):
            found = {shapes[e] for e in audit.ENTRIES if audit.ROLE[e] == role and audit.module_of(e) in modules}
            self.assertEqual(len(found), 1, role)

    def test_routine_lines(self):
        listed = audit.rewritten(drafts=True)
        self.assertEqual([(e, x) for e, x, _ in listed], sorted(audit.ROUTINES))
        self.assertEqual({e: d for e, _, d in listed}, DIGESTS)
        self.assertEqual(audit.rewritten(), [r for r in listed if audit.module_of(r[0]) in ROUTED])  # drafts: the others
        self.assertEqual(audit.COMPLETE, ROUTED)
        self.assertEqual(set(audit.CUP_ENGINE_HOOKED), set(audit.ENTRIES))
        text = audit.routine_lines()
        for entry in audit.ENTRIES:
            line = next(l for l in text.splitlines() if f"(0x{entry:x}," in l)
            self.assertIn(f"cup_engine::{audit.ROLE[entry]}(", line)
            self.assertIn(f"cup_engine::england::{audit.PROFILE[audit.module_of(entry)]}", line)

    def test_hooks(self):
        with closing(export_db()) as db:
            audit.require_cup_engine_index(db)
        code = "i_104c3280: " + audit.cup_engine_hook(0x104c3280) + " s.step(0x104c3280); i_104c3284:"
        audit.require_cup_engine_hooks(0x104c3, [{"address": 0x104c3280}], code)
        with self.assertRaises(ValueError):
            audit.require_cup_engine_hooks(0x104c3, [{"address": 0x104c3280}], "i_104c3280: s.step(0x104c3280); i_104c3284:")


if __name__ == "__main__":
    unittest.main()
