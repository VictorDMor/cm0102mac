"""Identify the overrides through the shared manager, country records and ordered vtables."""
from collections import defaultdict
from pathlib import Path
import re
import unittest

import game_inventory as gi
import national_transfer_rules_audit as audit
from adapter_inventory_checks import ProductionChecks


def methods():
    for lo, hi in audit.RANGES:
        # Only the constructor and window initializer have direct callers.
        yield from [entry for entry in audit.ENTRIES if lo <= entry < hi][2:]


class NationalTransferRules(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "national_transfer_rules"
    verify = staticmethod(audit.require_national_transfer_rules_index)
    instruction_count = 9284
    gaps = 224, 12
    root_types = {pc: {"pointer"} for pc in methods()}
    call_counts = 54, 27, 619
    incoming_digest = "6a7fd3f767f1478f6277900106ebc19528e39b836af058d17c8763236cfb0d89"
    outgoing_digest = "3690962c809a51b8dc1c8beb00f8c6db49c1f12a6ace7e63b08cedd6a5831639"

    def test_constructor_order_and_ownership(self):
        manager = Path(__file__).resolve().parents[1] / "native/transfer_manager_nations.cpp"
        pattern = r"NationRecord\{(\d+), (0x[0-9a-f]+), (-0x[0-9a-f]+)\}"
        records = [(int(index), int(pc, 16), int(slot, 16))
                   for index, pc, slot in re.findall(pattern, manager.read_text())]
        self.assertCountEqual([index for index, _, _ in records], range(27))
        self.assertCountEqual([pc for _, pc, _ in records], [lo for lo, _ in audit.RANGES])
        for order, (index, constructor, nation) in enumerate(records):
            site = 0x103fd470 + order * 48
            self.assertEqual(self.export.target[site], constructor)
            self.assertIn(nation, {int(m[1], 0) for pc in range(site - 32, site, 4)
                                  if (m := gi.TOC_LOAD.match(self.export.assembly.get(pc, "")))})
            hi = dict(audit.RANGES)[constructor]
            setup = next(entry for entry in audit.ENTRIES if constructor < entry < hi)
            targets = [self.export.target[pc] for pc in sorted(self.bodies[constructor][0])
                       if self.export.flow[pc] == "UNCONDITIONAL_CALL"]
            self.assertEqual(targets, [0x105c4120, setup])
            if index in (0, 6, 23):
                name = {0: "Europe", 6: "Denmark", 23: "Sweden"}[index]
                self.assertEqual(audit.UNNAMED[name], (constructor, hi))
                self.assertEqual(nation, {0: -0x7a70, 6: -0x750c, 23: -0x7514}[index])

    def test_vtables_and_pools(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        self.assertEqual((len(audit.MODULES), len(audit.RANGES)), (24, 27))
        word = self.export.word
        pools = gi.source_pools(self.export)
        sources = {bounds: name for name, bounds in audit.MODULES.items()}
        loads = defaultdict(set)
        for pc, owner in self.owners.items():
            if m := gi.TOC_LOAD.match(self.export.assembly[pc]):
                loads[owner].add(int(m[1], 0))
        slots = (*range(-0x5ef4, -0x5eb4, 4), -0x5e58, *range(-0x5d64, -0x5d3c, 4))
        base = word(gi.TOC - 0x5eb4)
        refs = {}
        for (lo, hi), slot in zip(audit.RANGES, slots, strict=True):
            with self.subTest(entry=hex(lo)):
                self.assertEqual(loads[lo], {slot})
                table = word(gi.TOC + slot)
                own = [entry for entry in audit.ENTRIES if lo <= entry < hi]
                name = sources.get((lo, hi))
                expected = {name + (".CPP" if name.isupper() else ".cpp")} if name else set()
                for group in (own, [own[1]]):
                    self.assertEqual({source for entry in group for cell in loads[entry]
                                      for source in pools.get(cell, [])}, expected)
                overrides = set()
                for offset in range(8, 60, 4):
                    descriptor = word(table + offset)
                    self.assertEqual(word(descriptor + 4), gi.TOC)
                    entry = word(descriptor)
                    if lo <= entry < hi:
                        refs[descriptor] = entry
                        overrides.add(entry)
                    else:
                        self.assertEqual(entry, word(word(base + offset)))
                self.assertEqual(overrides, set(own[2:]))
        self.assertEqual(set(refs.values()), set(self.root_types))
        self.assertEqual(self.data_references(), refs)


if __name__ == "__main__":
    unittest.main()
