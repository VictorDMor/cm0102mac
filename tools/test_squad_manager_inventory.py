"""Independent boundaries, ownership, indirect calls and production routes."""
import unittest

import game_inventory as gi
import squad_manager_audit as audit
from adapter_inventory_checks import ProductionChecks


class SquadManagerInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "squad_manager"
    verify = staticmethod(audit.require_squad_manager_index)
    instruction_count = 2349
    gaps = 21, 14
    call_counts = 136, 30, 146
    incoming_digest = "1a408ef978f7fd0b81727ac8b31bdb4601623116578d65f9c77d7dabe8f57d38"
    outgoing_digest = "0a8cde5bfc772486cb7e2a7790d5c9ebf437398be58be41779f3534167f00010"

    def test_unit_and_neighbors(self):
        # The previous unit ends with vtable methods. No such target
        # points into this unit, including at either edge of its padding.
        self.assertEqual(self.export.assembly[0x104aca40], "blr")
        self.assertTrue(all(self.export.word(pc) == 0 for pc in range(0x104aca44, audit.MODULE[0], 4)))
        self.assertEqual(self.loads(-0x4700), {0x104aac30})
        self.assertFalse(self.vectors & set(self.owners))
        self.assertFalse(self.tables)
        self.assertFalse(self.data_references())
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x46fc], ["SQUAD_MANAGER.CPP"])
        self.assertEqual(pools[-0x46dc], ["STADIUM.CPP"])
        self.assertEqual(self.export.word(gi.TOC - 0x46fc), 0x1083ad5c)
        self.assertEqual(self.loads(-0x46fc), {0x104aca58, 0x104acba8, 0x104accf8, 0x104ade60,
                                               0x104ae57c, 0x104ae700, 0x104ae9b8})
        self.assertEqual(self.loads(-0x46f8), {0x104aca60})
        self.assertEqual(self.loads(-0x46f4), {0x104aca68})
        self.assertEqual(min(self.loads(-0x46dc)), audit.MODULE[1] + 0x18)
        self.assertEqual(self.loads(-0x46d4), {0x104aefb0})

    def test_competition_callbacks(self):
        sites = {pc for pc in self.owners if self.export.target.get(pc) == 0x10781320}
        self.assertEqual(sites, {0x104acf2c, 0x104ae094})
        for pc in sites:
            self.assertEqual(self.export.assembly[pc - 4], "lwz r12,0x60(r12)")
            self.assertEqual(self.export.assembly[pc + 4], "lwz r2,0x14(r1)")


if __name__ == "__main__":
    unittest.main()
