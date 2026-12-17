"""Independent export-side checks for ABI-aligned routine families."""
from contextlib import closing
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import struct
from unittest.mock import patch

import adapter_contract
import compile_recomp as compiler
import game_inventory as gi
import production_routes as routes

DEFAULT_EXPORT = Path(__file__).resolve().parents[1] / ".local/current/export"
EXPORT = Path(os.environ.get("CM_ORACLE_DIR", DEFAULT_EXPORT)).resolve()


def edges_digest(edges):
    return hashlib.sha256(b"".join(struct.pack(">II", *edge) for edge in sorted(edges))).hexdigest()


class InventoryChecks:
    """A module supplies its own bounds, caller digests and exceptional root types."""
    root_types = {}
    unreachable_branches = {}
    padding_after_returns = frozenset()

    @classmethod
    def setUpClass(cls):
        super().setUpClass()
        if not (EXPORT / "instructions.sqlite").is_file():
            raise RuntimeError("Adapter inventory requires the private export")
        cls.export = gi.Export(EXPORT)
        cls.vectors = gi.transition_vectors(cls.export)
        cls.starts = gi.entries(cls.export, cls.vectors, gi.discovery_roots())
        cls.addresses = {pc for lo, hi in adapter_contract.ranges(cls.audit) for pc in range(lo, hi)}
        cls.tables = {}
        for pc, flow in cls.export.flow.items():
            if flow == "COMPUTED_JUMP":
                cases = gi.table_cases(cls.export.assembly, cls.export.word, pc)
                if cases and (pc in cls.addresses or any(c in cls.addresses for c in cases)):
                    cls.tables[pc] = cases
        cls.bodies = {entry: gi.body(cls.export, entry, cls.starts, cls.tables)
                      for entry in sorted(cls.starts) if entry in cls.addresses}
        cls.owners = {pc: entry for entry, (body, *_) in cls.bodies.items() for pc in body}

    def test_inventory_and_gaps(self):
        self.assertEqual(tuple(self.bodies), self.audit.ENTRIES)
        self.assertEqual(len(self.owners), self.instruction_count)
        self.assertEqual(set(self.owners), {pc for pc in self.export.flow if pc in self.addresses})
        self.assertEqual(tuple((entry, max(body) + 4, len(body)) for entry, (body, *_) in self.bodies.items()),
                         tuple(row[:3] for row in self.audit.ROUTINES))
        free = {pc for pc in self.addresses if not pc & 3}
        holes = set()
        for entry, end, *_ in self.audit.ROUTINES:
            self.assertEqual(self.starts[entry], self.root_types.get(entry, {"call"}))
            body, _, tails, unresolved, missing = self.bodies[entry]
            self.assertEqual((tails, unresolved, missing), ([], [], []))
            span = set(range(entry, end, 4))
            self.assertLessEqual(body, span)
            self.assertLessEqual(span, free)
            free -= span
            holes.update(span - body)
        self.assertEqual((len(free), len(holes)), self.gaps)
        self.assertTrue(all(self.export.word(pc) == 0 for pc in free))
        self.assertLessEqual(self.unreachable_branches.keys(), holes)
        self.assertLessEqual(self.padding_after_returns, holes - self.unreachable_branches.keys())
        for pc in sorted(holes):
            if pc in self.padding_after_returns:
                self.assertEqual(self.export.flow[pc - 4], "TERMINATOR")
                self.assertEqual(self.export.assembly[pc - 4], "blr")
            elif pc - 4 not in self.unreachable_branches:
                self.assertEqual(self.export.flow[pc - 4], "UNCONDITIONAL_JUMP")
            if pc in self.unreachable_branches:
                target = self.unreachable_branches[pc]
                self.assertIn(target, self.owners)
                self.assertEqual(self.owners[pc - 4], self.owners[target])
                self.assertEqual(self.export.word(pc), 0x48000000 | ((target - pc) & 0x03fffffc))
            else:
                self.assertEqual(self.export.word(pc), 0x60000000)

    def test_digests_and_duplicate_entry(self):
        audit = self.audit
        with closing(sqlite3.connect((EXPORT / "instructions.sqlite").as_uri() + "?mode=ro", uri=True)) as db:
            self.verify(db)
            with patch.object(adapter_contract, "digest", return_value="changed"):
                with self.assertRaisesRegex(ValueError, hex(audit.ENTRIES[0])):
                    self.verify(db)
            with patch.object(audit, "ROUTINES", (audit.ROUTINES[0],) + audit.ROUTINES):
                with self.assertRaisesRegex(ValueError, "interval"):
                    self.verify(db)
            with patch.object(audit, "ENTRIES", audit.ENTRIES[:-1]):
                with self.assertRaisesRegex(ValueError, "inventory"):
                    self.verify(db)
            with patch.object(audit, "FRAGMENTS", {(0, 0): (0, "changed")}):
                with self.assertRaisesRegex(ValueError, "page contracts"):
                    self.verify(db)

    def test_direct_calls_and_no_crossing_branches(self):
        incoming, outgoing = [], []
        for pc, target in self.export.target.items():
            if target in self.addresses and self.export.flow[pc] == "UNCONDITIONAL_CALL":
                self.assertIn(target, self.bodies)
                incoming.append((pc, target))
            elif pc in self.addresses and target not in self.addresses:
                self.assertEqual(self.export.flow[pc], "UNCONDITIONAL_CALL")
                outgoing.append((pc, target))
            elif target in self.addresses:
                self.assertEqual(self.owners.get(pc), self.owners[target])
        for pc, target in self.export.next.items():
            if target in self.addresses or pc in self.addresses:
                self.assertEqual(self.owners[pc], self.owners[target])
        for pc, cases in self.tables.items():
            for target in cases:
                self.assertEqual(self.owners[pc], self.owners[target])
        self.assertEqual((len(incoming), sum(a in self.addresses for a, _ in incoming), len(outgoing)), self.call_counts)
        self.assertEqual(edges_digest(incoming), self.incoming_digest)
        self.assertEqual(edges_digest(outgoing), self.outgoing_digest)

    def data_references(self):
        return {start + i * 4: word for start, data in self.export.segments
                for i, (word,) in enumerate(struct.iter_unpack(">I", memoryview(data)[:len(data) // 4 * 4]))
                if word in self.addresses}

    def loads(self, slot):
        return {pc for pc, op in self.export.assembly.items() if op.endswith(f",{slot:#x}(r2)")}


class ProductionChecks(InventoryChecks):
    """Verify native slots, sparse experimental pages and pinned production fragments."""

    def test_native_binding_slots(self):
        audit = routes.ADAPTERS[self.adapter]
        family = routes.declarations()["family"][self.adapter]
        bindings = family["bindings"]
        body = (routes.NATIVE / bindings).read_text()
        routes.verify_bindings(self.adapter, bindings, audit.ENTRIES)
        for entry in audit.ENTRIES:
            wrong = body.replace(hex(entry), hex(entry + 16))
            with self.subTest(entry=hex(entry)), patch.object(Path, "read_text", return_value=wrong):
                with self.assertRaisesRegex(ValueError, "native bindings"):
                    routes.verify_bindings(self.adapter, bindings, audit.ENTRIES)

    def test_partial_and_changed_pages(self):
        audit = routes.ADAPTERS[self.adapter]
        bounds = adapter_contract.ranges(audit)
        manifest = routes.resolve(routes.declarations(), compiler.OWNER_REPLACEMENTS)
        enabled = compiler.production_hook_options(manifest)
        bounded = compiler.production_hook_options(manifest, complete=False)
        self.assertFalse(bounded[f"{self.adapter}_hooks"])
        userops = json.loads((EXPORT / "program.json").read_text())["userops"]
        with closing(sqlite3.connect((EXPORT / "instructions.sqlite").as_uri() + "?mode=ro", uri=True)) as db:
            records = [r for lo, hi in bounds for r in adapter_contract.routine_records(db, lo, hi)]
            if audit.FRAGMENTS:
                with patch.object(self.audit, "FRAGMENTS", {}), self.assertRaisesRegex(ValueError, "page contracts"):
                    self.verify(db)
        for page in sorted({pc >> 12 for pc in self.addresses}):
            part = [r for r in records if r["address"] >> 12 == page]
            selected = {r["address"] for r in part}
            hooks = routes.adapter_hooks(page, part, selected, enabled)
            self.assertEqual(set(hooks), set(audit.ENTRIES) & selected)
            # A bounded experiment may hold just one instruction, including
            # a middle page without an entry, or a call into another page.
            sample = next((r for r in part if self.export.target.get(r["address"]) in audit.ENTRIES), part[0])
            code = compiler.generate_page(page, [sample], {sample["address"]}, userops=userops,
                                          direct_owner_calls=compiler.DirectOwnerCalls(), **bounded)
            self.assertNotIn(f"try_modern_{self.adapter}", code)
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
