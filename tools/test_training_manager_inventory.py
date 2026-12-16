"""Independent source, entry and call checks for TRAINING_MANAGER.CPP."""
from contextlib import closing
import hashlib
import json
from pathlib import Path
import sqlite3
import struct
import unittest
from unittest.mock import patch

import compile_recomp as compiler
import game_inventory as gi
import production_routes as routes
import training_manager_audit as audit

EXPORT = Path(__file__).resolve().parents[1] / ".local/current/export"
LO, HI = audit.MODULE


def edges_digest(edges):
    return hashlib.sha256(b"".join(struct.pack(">II", *edge) for edge in sorted(edges))).hexdigest()


class TrainingManagerInventory(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not (EXPORT / "instructions.sqlite").is_file():
            raise RuntimeError("Training inventory requires the private export")
        cls.export = gi.Export(EXPORT)
        cls.vectors = gi.transition_vectors(cls.export)
        cls.starts = gi.entries(cls.export, cls.vectors, gi.discovery_roots())
        cls.bodies = {entry: gi.body(cls.export, entry, cls.starts, {})
                      for entry in sorted(cls.starts) if LO <= entry < HI}
        cls.owners = {pc: entry for entry, (body, *_) in cls.bodies.items() for pc in body}

    def test_inventory_and_gaps(self):
        self.assertEqual(len(self.bodies), 32)
        self.assertEqual(len(self.owners), 6129)
        self.assertEqual(set(self.owners), {pc for pc in self.export.flow if LO <= pc < HI})
        self.assertEqual(tuple((entry, max(body) + 4, len(body)) for entry, (body, *_) in self.bodies.items()),
                         tuple(row[:3] for row in audit.ROUTINES))
        free = set(range(LO, HI, 4))
        holes = set()
        for entry, end, *_ in audit.ROUTINES:
            self.assertEqual(self.starts[entry], {"call", "pointer"} if entry == 0x103d5f00 else {"call"})
            body, _, tails, unresolved, missing = self.bodies[entry]
            self.assertEqual((tails, unresolved, missing), ([], [], []))
            span = set(range(entry, end, 4))
            self.assertLessEqual(body, span)
            self.assertLessEqual(span, free)
            free -= span
            holes.update(span - body)
        self.assertEqual((len(free), len(holes)), (50, 13))
        self.assertTrue(all(self.export.word(pc) == 0 for pc in free))
        for pc in holes:
            self.assertEqual(self.export.flow[pc - 4], "UNCONDITIONAL_JUMP")
            self.assertEqual(self.export.word(pc), 0x60000000)

    def test_digests_and_duplicate_entry(self):
        with closing(sqlite3.connect((EXPORT / "instructions.sqlite").as_uri() + "?mode=ro", uri=True)) as db:
            audit.require_training_manager_index(db)
            with patch.object(audit, "digest", return_value="changed"):
                with self.assertRaisesRegex(ValueError, "0x103cfe50"):
                    audit.require_training_manager_index(db)
            with patch.object(audit, "ROUTINES", (audit.ROUTINES[0],) + audit.ROUTINES):
                with self.assertRaisesRegex(ValueError, "interval"):
                    audit.require_training_manager_index(db)

    def test_native_binding_slots(self):
        family = routes.declarations()["family"]["training_manager"]
        bindings = family["bindings"]
        body = (routes.NATIVE / bindings).read_text()
        routes.verify_bindings("training_manager", bindings, audit.ENTRIES)
        for entry in audit.ENTRIES:
            wrong = body.replace(hex(entry), hex(entry + 16))
            with self.subTest(entry=hex(entry)), patch.object(Path, "read_text", return_value=wrong):
                with self.assertRaisesRegex(ValueError, "native bindings"):
                    routes.verify_bindings("training_manager", bindings, audit.ENTRIES)

    def test_partial_and_changed_pages(self):
        manifest = routes.resolve(routes.declarations(), compiler.OWNER_REPLACEMENTS)
        enabled = compiler.production_hook_options(manifest)
        bounded = compiler.production_hook_options(manifest, complete=False)
        self.assertFalse(bounded["training_manager_hooks"])
        userops = json.loads((EXPORT / "program.json").read_text())["userops"]
        with closing(sqlite3.connect((EXPORT / "instructions.sqlite").as_uri() + "?mode=ro", uri=True)) as db:
            records = audit.routine_records(db, LO, HI)
            with patch.object(audit, "FRAGMENTS", {}), self.assertRaisesRegex(ValueError, "page contracts"):
                audit.require_training_manager_index(db)
        for page in range(LO >> 12, ((HI - 1) >> 12) + 1):
            part = [r for r in records if r["address"] >> 12 == page]
            selected = {r["address"] for r in part}
            hooks = routes.adapter_hooks(page, part, selected, enabled)
            self.assertEqual(set(hooks), set(audit.ENTRIES) & selected)
            # A bounded experiment may hold just one instruction, including
            # a middle page without an entry, or a call into another page.
            sample = next((r for r in part if self.export.target.get(r["address"]) in audit.ENTRIES), part[0])
            code = compiler.generate_page(page, [sample], {sample["address"]}, userops=userops,
                                          direct_owner_calls=compiler.DirectOwnerCalls(), **bounded)
            self.assertNotIn("try_modern_training_manager", code)
            for entry, end, *_ in audit.ROUTINES:
                if not entry >> 12 <= page <= (end - 1) >> 12:
                    continue
                first = next(i for i, ins in enumerate(part) if entry <= ins["address"] < end)
                corrupt = part.copy()
                corrupt[first] = {**part[first], "assembly": "changed"}
                with self.subTest(entry=hex(entry), page=hex(page)), self.assertRaisesRegex(ValueError, "contract"):
                    routes.adapter_hooks(page, corrupt, selected, enabled)
                with self.subTest(missing=hex(entry), page=hex(page)), self.assertRaisesRegex(ValueError, "contract"):
                    routes.adapter_hooks(page, [], {part[first]["address"]}, enabled)

    def test_direct_calls_and_no_crossing_branches(self):
        incoming, outgoing = [], []
        for pc, target in self.export.target.items():
            if LO <= target < HI and self.export.flow[pc] == "UNCONDITIONAL_CALL":
                self.assertIn(target, self.bodies)
                incoming.append((pc, target))
            elif LO <= pc < HI and not LO <= target < HI:
                self.assertEqual(self.export.flow[pc], "UNCONDITIONAL_CALL")
                outgoing.append((pc, target))
            elif LO <= target < HI:
                self.assertEqual(self.owners.get(pc), self.owners[target])
        for pc, target in self.export.next.items():
            if LO <= target < HI or LO <= pc < HI:
                self.assertEqual(self.owners[pc], self.owners[target])
        self.assertEqual((len(incoming), sum(LO <= a < HI for a, _ in incoming), len(outgoing)), (97, 57, 344))
        self.assertEqual(edges_digest(incoming), "deba0df1d4ff9137f27b4741db49414f214e7928c7db9fc8f6087ceceae1b0f2")
        self.assertEqual(edges_digest(outgoing), "cc2f6a66ab792cbd3838bc62b06a5ee6beb347d643c2f69ccf41a681cf666b79")

    def test_comparator_and_source_boundaries(self):
        pools = gi.source_pools(self.export)
        self.assertEqual((pools[-0x4c8c], pools[-0x4c78], pools[-0x4c6c]),
                         (["TRAINING_EDIT_SESSION.CPP"], ["TRAINING_MANAGER.CPP"], ["TRAINING_SCHEDULE.CPP"]))
        # The last editor method writes the selected schedule. The callback
        # following the manager's comparator constructs a schedule.
        self.assertEqual(self.export.target[0x103cfe0c], 0x103d66a0)
        self.assertEqual(self.export.target[0x103d5f28], 0x103df0a0)
        self.assertEqual(self.starts[HI], {"call", "pointer"})
        self.assertEqual(self.vectors & set(self.owners), {0x103d5f00})
        stored = {start + i * 4 for start, data in self.export.segments
                  for i, (word,) in enumerate(struct.iter_unpack(">I", memoryview(data)[:len(data) // 4 * 4]))
                  if LO <= word < HI}
        self.assertEqual(stored, {0x108b9314})
        self.assertEqual(self.export.word(gi.TOC - 0x4c88), 0x108b9314)
        self.assertEqual(self.export.word(0x108b9318), gi.TOC)
        # Search and sorting share the transition vector. The bounds
        # checks also invoke its target directly.
        loads = {pc for pc, op in self.export.assembly.items() if op.endswith(",-0x4c88(r2)")}
        self.assertEqual(loads, {0x103d59a4, 0x103d5ba0, 0x103d5cf0})
        self.assertEqual({pc for pc, target in self.export.target.items() if target == 0x103d5f00},
                         {0x103d5bd8, 0x103d5c0c})


if __name__ == "__main__":
    unittest.main()
