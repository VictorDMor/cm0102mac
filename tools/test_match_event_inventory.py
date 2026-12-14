"""Check every original MATCH_EVENTS.CPP entry, including the MATCH_ENG-owned cleanup."""
from contextlib import closing
import hashlib
from pathlib import Path
import sqlite3
import struct
import unittest
from unittest.mock import patch

import game_inventory as gi
import match_eng_audit
import match_event_audit as audit
import match_man_audit

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / ".local/current/export"
LO, HI = audit.MODULE


class MatchEventInventory(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (EXPORT / "instructions.sqlite").is_file():
            raise RuntimeError("MATCH_EVENTS.CPP inventory requires the private instruction export")
        cls.export = gi.Export(EXPORT)
        cls.vectors = gi.transition_vectors(cls.export)
        cls.starts = gi.entries(cls.export, cls.vectors, gi.discovery_roots())
        cls.tables = {pc: gi.table_cases(cls.export.assembly, cls.export.word, pc)
                      for pc, kind in cls.export.flow.items() if LO <= pc < HI and kind == "COMPUTED_JUMP"}
        cls.bodies = {entry: gi.body(cls.export, entry, cls.starts, cls.tables)
                      for entry in sorted(cls.starts) if LO <= entry < HI}
        cls.owner = {pc: entry for entry, (body, *_) in cls.bodies.items() for pc in body}

    def test_inventory_and_coverage(self):
        self.assertEqual(len(self.bodies), 21)
        self.assertEqual(len(self.owner), 7568)
        self.assertEqual(set(self.owner), {pc for pc in self.export.flow if LO <= pc < HI})
        self.assertEqual(tuple((entry, max(body) + 4, len(body)) for entry, (body, *_) in self.bodies.items()),
                         tuple(row[:3] for row in audit.ROUTINES))
        padding = set(range(LO, HI, 4))
        holes = {}
        for entry, end, *_ in audit.ROUTINES:
            self.assertEqual(self.starts[entry], {"call"})
            body, _, tails, unresolved, missing = self.bodies[entry]
            self.assertEqual((tails, unresolved, missing), ([], [], []))
            span = set(range(entry, end, 4))
            self.assertLessEqual(body, span)
            self.assertLessEqual(span, padding)
            padding -= span
            for pc in span - body:
                self.assertEqual(self.export.flow[pc - 4], "UNCONDITIONAL_JUMP")
                holes[pc] = self.export.word(pc)
        self.assertEqual(len(padding), 20)
        self.assertTrue(all(self.export.word(pc) == 0 for pc in padding))
        self.assertEqual(len(holes), 48)
        self.assertEqual({pc: word for pc, word in holes.items() if word != 0x60000000}, audit.DEAD_BRANCHES)

    def test_reference_fingerprints(self):
        with closing(sqlite3.connect((EXPORT / "instructions.sqlite").as_uri() + "?mode=ro", uri=True)) as db:
            audit.require_event_inventory(db)
            with patch.object(audit, "digest", return_value="changed"):
                with self.assertRaisesRegex(ValueError, "0x101fee90"):
                    audit.require_event_inventory(db)

    def test_tables_and_data_pointers(self):
        self.assertEqual(set(self.tables), {pc for pc, *_ in audit.SWITCHES})
        expected = set()
        for pc, owner, slot, table, count, pinned in audit.SWITCHES:
            self.assertEqual(self.owner[pc], owner)
            self.assertEqual(self.export.word(gi.TOC + slot), table)
            cases = self.tables[pc]
            self.assertEqual(len(cases), count)
            self.assertEqual(hashlib.sha256(struct.pack(f">{count}I", *cases)).hexdigest(), pinned)
            for index, target in enumerate(cases):
                address = table + index * 4
                self.assertEqual(self.export.word(address), target)
                self.assertEqual(self.owner[target], owner)
                self.assertNotIn(target, self.starts)
                expected.add(address)
        # Only these switch slots point into the module. One apparent match
        # in a constant pool is the tail of the eight powers-of-two bytes.
        alias = 0x1083c878
        self.assertEqual((self.export.word(alias - 4), self.export.word(alias)), (0x01020408, 0x10200000))
        stored = {start + i * 4 for start, data in self.export.segments
                  for i, (word,) in enumerate(struct.iter_unpack(">I", memoryview(data)[:len(data) // 4 * 4]))
                  if LO <= word < HI}
        self.assertEqual(stored, expected | {alias})
        self.assertTrue(self.vectors.isdisjoint(self.owner))

    def test_crossing_edges(self):
        calls = []
        outgoing = 0
        for pc, target in self.export.target.items():
            if LO <= target < HI and self.export.flow[pc] == "UNCONDITIONAL_CALL":
                self.assertIn(target, self.bodies)
                calls.append((pc, target))
            elif LO <= pc < HI and not LO <= target < HI:
                self.assertEqual(self.export.flow[pc], "UNCONDITIONAL_CALL")
                outgoing += 1
            elif LO <= target < HI:
                self.assertEqual(self.owner[pc], self.owner[target])
        for pc, target in self.export.next.items():
            if LO <= target < HI or LO <= pc < HI:
                self.assertEqual(self.owner[pc], self.owner[target])
        self.assertEqual(outgoing, 381)
        self.assertEqual(len(calls), 1404)
        raw = b"".join(struct.pack(">II", pc, target) for pc, target in sorted(calls, key=lambda edge: edge[::-1]))
        self.assertEqual(hashlib.sha256(raw).hexdigest(), "06f96d427e40cea2710a9c959a9ad67a046b4b3c5d5ded4db0c5c1872c9573d1")
        self.assertEqual({pc for pc, target in calls if target == LO}, {0x10204db4, 0x1034df14})

    def test_source_pools_and_cleanup(self):
        pools = gi.source_pools(self.export)
        self.assertEqual((pools[-0x52cc], pools[-0x52a0], pools[-0x5274]),
                         (["MATCH_ENG.CPP"], ["MATCH_EVENTS.CPP"], ["MATCH_MAN.CPP"]))
        self.assertEqual(match_eng_audit.MODULE[1], LO)
        self.assertEqual(match_man_audit.MODULE[0], HI)
        self.assertEqual(self.starts[HI], {"pointer"})
        self.assertEqual(self.export.assembly[HI], "blr")
        self.assertEqual(self.export.word(0x108b8c54), HI)
        for slot, count in (("-0x52a0", 8), ("-0x529c", 3), ("-0x5298", 13), ("-0x3903", 13), ("-0x390c", 4)):
            sites = {pc for pc, text in self.export.assembly.items() if text.endswith(slot + "(r2)")}
            self.assertEqual(len(sites), count)
            owners = {self.owner[pc] for pc in sites}
            if slot == "-0x52a0":
                self.assertEqual((min(sites), max(sites)), (0x101fef88, 0x102064f8))
            else:
                self.assertIn(LO, owners)
                self.assertIn(0x10204d70, owners)
                if slot.startswith("-0x39"):
                    self.assertEqual(owners, {LO, 0x10204d70})

    def test_original_sources_and_production_owners_are_distinct(self):
        import compile_recomp
        owners = dict(compile_recomp.OWNER_REPLACEMENTS)
        self.assertEqual(owners[LO], "match_eng_adapter")
        references = {entry for entry, *_ in audit.CONTRACTS}
        self.assertEqual(references - self.bodies.keys(), {0x101e3180, 0x101fea10})
        self.assertEqual(set(match_eng_audit.MATCH_ENG_ENTRIES) & self.bodies.keys(), {LO})
        self.assertEqual({entry for entry in self.bodies if entry in owners},
                         {LO} | (set(audit.MATCH_EVENT_ENTRIES) & self.bodies.keys()))
        self.assertEqual({owners[e] for e in set(audit.MATCH_EVENT_ENTRIES) & self.bodies.keys()},
                         {"match_event_adapter"})


if __name__ == "__main__":
    unittest.main()
