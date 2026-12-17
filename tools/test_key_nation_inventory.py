"""Independent source boundaries, transition vectors and incoming sites."""
import unittest

import game_inventory as gi
import key_nation_audit as audit
from adapter_inventory_checks import ProductionChecks


class KeyNationInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "key_nation"
    verify = staticmethod(audit.require_key_nation_index)
    instruction_count = 3327
    gaps = 36, 9
    padding_after_returns = {0x10191fa4, 0x101926f4, 0x10192724}
    root_types = {0x10193010: {"pointer"}, 0x101935f0: {"pointer"}}
    call_counts = 203, 6, 178
    incoming_digest = "0498a5c5fa908ba26d6e25b8da4401652da2f6044c87292f20bcf4f8782fa9d9"
    outgoing_digest = "2c9d329c7f9d6cec5a24bc09685b4c70ad2e393c45bccd97613a285819fc704c"

    def test_unit_and_neighbors(self):
        op = self.export.assembly
        self.assertEqual(op[0x1019017c], "blr")
        self.assertEqual(op[0x10193628], "blr")
        self.assertEqual(self.export.word(0x1019362c), 0)
        self.assertEqual(op[audit.MODULE[1]], "mfspr r0,LR")
        self.assertFalse(self.tables)
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x5438], ["INJURY.CPP"])
        self.assertEqual(pools[-0x5424], ["KEY_NATION.CPP"])
        self.assertEqual(self.loads(-0x5424), {0x1019019c, 0x10191ce8, 0x10191fd8, 0x10192368, 0x101924c8,
                                               0x1019274c, 0x1019286c, 0x10192d6c, 0x1019342c})
        self.assertEqual(self.loads(-0x542c), {0x10192fdc})
        self.assertEqual(self.loads(-0x5428), {0x10192f38})

    def test_constructor_and_sort_vectors(self):
        self.assertEqual(self.vectors & set(self.owners), set(self.root_types))
        refs = self.data_references()
        # Only aligned code words can be entry points.
        self.assertEqual({p: v for p, v in refs.items() if not v & 3},
                         {0x108b8b5c: 0x101935f0, 0x108b8b64: 0x10193010})
        for slot, vector, target in ((-0x64cc, 0x108b8b5c, 0x101935f0), (-0x542c, 0x108b8b64, 0x10193010)):
            self.assertEqual(self.export.word(gi.TOC + slot), vector)
            self.assertEqual(self.export.word(vector), target)
            self.assertEqual(self.export.word(vector + 4), gi.TOC)
        self.assertEqual(self.export.assembly[0x101935c0], "lwz r4,-0x64cc(r2)")
        self.assertEqual(self.export.target[0x101935d0], 0x10773320)
        self.assertEqual(self.export.target[0x10192fec], 0x10768300)
        for pc in (0x10193608, 0x10193610):
            self.assertEqual(self.export.target[pc], 0x10715880)

    def test_shared_startup_partition(self):
        self.assertEqual(audit.Production.SHARED, {0x101935b0: "engine_initialization"})
        self.assertEqual(self.export.target[0x10000020], audit.INITIALIZER)
        self.assertEqual(tuple(sorted((*audit.Production.ENTRIES, audit.INITIALIZER))), audit.ENTRIES)
        self.assertEqual(len(audit.Production.ENTRIES), 26)

    def test_competition_callbacks(self):
        sites = {pc for pc in self.owners if self.export.target.get(pc) == 0x10781320}
        self.assertEqual(sites, {0x10191d24, 0x10191e80, 0x10191f34})
        for pc in sites:
            self.assertEqual(self.export.assembly[pc + 4], "lwz r2,0x14(r1)")
        self.assertEqual(self.export.assembly[0x10191d14], "lwz r12,0x8(r26)")
        self.assertEqual(self.export.assembly[0x10191e7c], "lwz r12,0x8(r12)")
        self.assertEqual(self.export.assembly[0x10191f30], "lwz r12,0x24(r12)")


if __name__ == "__main__":
    unittest.main()
