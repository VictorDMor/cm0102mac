"""Verify the area boundaries and original callers."""
import unittest

import game_inventory as gi
import area_audit as audit
from adapter_inventory_checks import ProductionChecks


class Area(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "area"
    verify = staticmethod(audit.require_area_index)
    instruction_count = 1602
    gaps = 29, 5
    call_counts = 100, 7, 70
    incoming_digest = "058f0cc0cc1f36a6cb423a93c2b135715d476c1d74807bbe48e39e4c3a052d38"
    outgoing_digest = "44ab75b6cad1947a21a4924f561f41af1472fe3bc0a576c3d9247a5a3dae3cf4"

    def test_display_boundaries(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.data_references())
        self.assertFalse(self.vectors & self.addresses)
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x3ff4], ["BACKGROUND.CPP"])
        self.assertEqual(pools[-0x3fec], ["AREA.CPP"])
        self.assertEqual(pools[-0x3fa0], ["DATE.CPP"])
        self.assertEqual(self.loads(-0x3fec), {0x10714128, 0x10714644, 0x10714c38, 0x10714f04, 0x1071512c})
        # The display builds, closes, scrolls and recolours areas here.
        # The final two-instruction file search stub belongs to neither screen family.
        self.assertEqual(self.export.assembly[0x10713d0c], "blr")
        self.assertEqual(self.export.assembly[0x10715698], "blr")
        self.assertIn(0x107156a0, self.starts)
        calls = {0x1071a0b4: 0x10713d10, 0x1071ac40: 0x10714000, 0x1071bff8: 0x10715340,
                 0x1071ebb0: 0x10715650, 0x10714088: 0x10714000, 0x107260e0: 0x10714c30}
        for site, target in calls.items():
            self.assertEqual(self.export.target[site], target)


if __name__ == "__main__":
    unittest.main()
