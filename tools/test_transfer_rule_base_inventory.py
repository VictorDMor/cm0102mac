"""Common transfer rules shared by the twenty-seven country records."""
import unittest

import game_inventory as gi
import transfer_rule_base_audit as audit
from adapter_inventory_checks import ProductionChecks


class TransferRuleBase(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "transfer_rule_base"
    verify = staticmethod(audit.require_transfer_rule_base_index)
    instruction_count = 1444
    gaps = 18, 2
    root_types = {pc: {"pointer", "call"} for pc in (
        0x105c41c0, 0x105c4230, 0x105c4550, 0x105c47d0, 0x105c49b0, 0x105c55e0,
    )}
    root_types[0x105c54b0] = {"pointer"}
    call_counts = 145, 2, 90
    incoming_digest = "e87ed2c6e50791bb9ac84175900d4d3a3eaec626b56253b6628d2195e11fdbd4"
    outgoing_digest = "53b23ab188fb5c1cbdae43d300b8bd6a1dce17a6470a82b5fac20f252f109ef1"

    def test_shared_table_and_descriptors(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        self.assertEqual(self.loads(-0x5eb4), {0x105c4120, 0x105c41e0})
        word = self.export.word
        vtable = word(gi.TOC - 0x5eb4)
        self.assertEqual(vtable, 0x108dd0d4)
        # The other slots are shared with TRANSFER_MANAGER.CPP. The
        # deleting destructor has a descriptor but no slot in this table.
        methods = (0x103eae90, 0x103fac60, 0x103fac50, 0x105c4230, 0x105c4550,
                   0x103f8810, 0x105c47d0, 0x103f9780, 0x103e76b0, 0x103fa840,
                   0x105c49b0, 0x105c54b0, 0x105c55e0)
        for i, entry in enumerate(methods):
            desc = word(vtable + 8 + 4 * i)
            self.assertEqual((word(desc), word(desc + 4)), (entry, gi.TOC))
        self.assertEqual(word(vtable + 60), 0)
        refs = self.data_references()
        self.assertEqual(refs, {0x108bbd44 - i * 8: entry
                                for i, entry in enumerate(sorted(self.root_types))})
        self.assertTrue(all(word(desc + 4) == gi.TOC for desc in refs))

    def test_national_constructors_and_neighbors(self):
        # The initializer calls every derived constructor. Each delegates
        # here, including the two neighbors of the shared methods.
        constructors = {target for pc, target in self.export.target.items()
                        if 0x103fd420 <= pc < 0x103fdae0 and target in self.starts
                        and self.export.flow[pc] == "UNCONDITIONAL_CALL"
                        and target < 0x10700000}
        sites = [pc for pc, target in self.export.target.items() if target == 0x105c4120]
        self.assertEqual((len(constructors), len(sites)), (27, 27))
        self.assertEqual({max(address for address in self.starts if address <= pc) for pc in sites}, constructors)
        self.assertEqual(self.export.assembly[0x105c411c], "blr")
        self.assertEqual(self.export.assembly[0x105c57f8], "blr")
        self.assertEqual(self.loads(-0x4330), {0x105c55ec})
        pools = gi.source_pools(self.export)
        self.assertNotIn(-0x4330, pools)
        self.assertEqual(pools[-0x4334], ["SPAIN_RULES.CPP"])
        self.assertEqual(pools[-0x432c], ["HOL_SUPER.CPP"])
        self.assertIn(0x105c5818, self.loads(-0x432c))


if __name__ == "__main__":
    unittest.main()
