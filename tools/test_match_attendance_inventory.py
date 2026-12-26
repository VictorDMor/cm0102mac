"""The attendance path through match setup, including the external draw caller."""
import unittest

import match_attendance_audit as audit
from adapter_inventory_checks import ProductionChecks


class MatchAttendanceInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "match_attendance"
    verify = staticmethod(audit.require_match_attendance_index)
    instruction_count = 1864
    gaps = 3, 1
    call_counts = 8, 6, 15
    incoming_digest = "7b15a0b1a5768b508f7a6e6838de15332c2e7ab5b8487d50eb032c1f617cdd74"
    outgoing_digest = "7abf553479241d06b568aba2947cd94678f181ee6d4c6e66fe59e5358bf2c0c4"

    def test_entry_boundaries(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.vectors & self.addresses)
        self.assertFalse(self.data_references())
        self.assertEqual(self.export.assembly[0x104b0b84], "blr")
        self.assertIn(0x104b28c0, self.starts)
        self.assertEqual(self.export.target[0x101d2614], 0x104b0b90)
        self.assertEqual(self.export.target[0x104b2edc], 0x104b21b0)
        self.assertEqual(self.export.target[0x104b258c], 0x104b21b0)
        self.assertEqual(self.loads(-0x46f0) & self.addresses, {0x104b0bc8, 0x104b21cc, 0x104b2744})


if __name__ == "__main__":
    unittest.main()
