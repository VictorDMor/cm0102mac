"""Verify the guio boundaries and original callers."""
import unittest

import game_inventory as gi
import guio_audit as audit
from adapter_inventory_checks import ProductionChecks


class Guio(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "guio"
    verify = staticmethod(audit.require_guio_index)
    instruction_count = 1132
    gaps = 11, 1
    call_counts = 47, 3, 59
    incoming_digest = "1cd0b88293f3038b11ac1dc1d9325c4c3be5ed62ec063fafbc54ae762b3317c0"
    outgoing_digest = "6ca1bdf5170421e6fbaa7c9f970a56145d0edf7ee9fbc4579d432ee96184ca34"

    def test_display_boundaries(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.data_references())
        self.assertFalse(self.vectors & self.addresses)
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x3f88], ["GUIO.CPP"])
        self.assertEqual(pools[-0x3e98], ["LANGLIB.CPP"])
        self.assertEqual(self.loads(-0x3f88), {0x10725a0c, 0x10725f10, 0x107268d8})
        # Display owns the preceding draw loop and calls the control
        # constructor, disposal and colour conversion. Language helpers follow.
        self.assertEqual(self.export.assembly[0x107259f8], "blr")
        self.assertEqual(self.export.assembly[0x10726bdc], "blr")
        self.assertIn(0x10726be0, self.starts)
        calls = {0x10719854: 0x10725a00, 0x10718df0: 0x10726a50, 0x1071fe50: 0x10726ae0,
                 0x107143e0: 0x10725ec0, 0x1071557c: 0x10725ec0}
        for site, target in calls.items():
            self.assertEqual(self.export.target[site], target)


if __name__ == "__main__":
    unittest.main()
