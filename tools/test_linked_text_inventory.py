"""Independent callers, source pool and lifetime of the linked-text object."""
import unittest

import game_inventory as gi
import linked_text_audit as audit
from adapter_inventory_checks import ProductionChecks


class LinkedTextInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "linked_text"
    verify = staticmethod(audit.require_linked_text_index)
    instruction_count = 945
    gaps = 9, 2
    root_types = {0x1074b7c0: {"call", "pointer"}}
    call_counts = 2879, 4, 85
    incoming_digest = "08b56d2404195eea4b8570f1264f055ae1c50be79bdc729b1a8eebfda389afbf"
    outgoing_digest = "3f52fc01131b0de02790f4e231922ed5e531efaa74d90bd177409e907707e767"

    def test_source_and_neighbors(self):
        self.assertFalse(self.tables)
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x3e28], ["GUI_UTILS.CPP"])
        self.assertEqual(pools[-0x3e20], ["comp_text.CPP"])
        self.assertEqual(pools[-0x3e14], ["SIPRINT.CPP"])
        self.assertEqual({self.owners[pc] for pc in self.loads(-0x3e20)},
                         {0x1074b830, 0x1074b960, 0x1074bab0, 0x1074bcd0})
        self.assertIn(0x1074b298, self.loads(-0x3e28))
        self.assertEqual(self.export.assembly[0x1074b6d8], "blr")
        self.assertEqual(self.export.assembly[0x1074c5cc], "blr")
        self.assertEqual(self.export.assembly[0x1074c5d0], "addi r6,r3,0x1")

    def test_destructor_vector_and_members(self):
        self.assertEqual(self.data_references(), {0x108bd62c: 0x1074b7c0})
        self.assertEqual(self.export.word(0x108bd630), gi.TOC)
        self.assertEqual(self.vectors & set(self.owners), {0x1074b7c0})
        self.assertEqual({pc: target for pc, target in self.export.target.items()
                          if pc in self.owners and target in self.owners
                          and self.export.flow[pc] == "UNCONDITIONAL_CALL"},
                         {0x1074b708: 0x1074b830, 0x1074b768: 0x1074b830,
                          0x1074b790: 0x1074bab0, 0x1074ba98: 0x1074b830})


if __name__ == "__main__":
    unittest.main()
