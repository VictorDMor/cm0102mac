"""Verify the screen helper boundaries and the calls into each builder."""
import unittest

import game_inventory as gi
import gui_utils_audit as audit
from adapter_inventory_checks import ProductionChecks


class GuiUtilities(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "gui_utils"
    verify = staticmethod(audit.require_gui_utils_index)
    instruction_count = 1239
    gaps = 11, 2
    call_counts = 164, 0, 71
    incoming_digest = "6983cacd943c29f4c8d7a69f024f0ea9b3a77088b7fee4b1596478e767a61508"
    outgoing_digest = "99a37181465ada863becac374ea3f92e5b0aea67f035dc3a754551c017142ccf"

    def test_panels_between_history_and_text(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.data_references())
        self.assertFalse(self.vectors & self.addresses)
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x3e2c], ["FILE_LLIST.CPP"])
        self.assertEqual(pools[-0x3e28], ["GUI_UTILS.CPP"])
        self.assertEqual(pools[-0x3e20], ["comp_text.CPP"])
        self.assertEqual(self.loads(-0x3e28), {0x1074a668, 0x1074aac8, 0x1074b0c8, 0x1074b298})
        self.assertEqual(self.export.assembly[0x1074a344], "blr")
        self.assertEqual(self.export.assembly[0x1074b6d8], "blr")
        self.assertIn("call", self.starts[0x1074b6e0])
        # Only the first panel constructs its own document. Both panels
        # create a display table and delegate line layout to comp_text.
        for pc in (0x1074a3d8, 0x1074a574, 0x1074a8ac, 0x1074b120):
            self.assertEqual(self.export.target[pc], 0x107198c0)
        self.assertEqual(self.export.target[0x1074a390], 0x1074b6e0)
        for pc in (0x1074a49c, 0x1074a4d4, 0x1074a5f8, 0x1074a630):
            self.assertEqual(self.export.target[pc], 0x1074bcd0)


if __name__ == "__main__":
    unittest.main()
