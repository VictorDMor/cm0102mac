"""Check both transport ranges, their callers and the source pool."""
import unittest

import game_inventory as gi
import tcpip_audit as audit
from adapter_inventory_checks import ProductionChecks


class Transport(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "tcpip"
    verify = staticmethod(audit.require_tcpip_index)
    instruction_count = 955
    gaps = 38, 3
    call_counts = 70, 27, 42
    incoming_digest = "d87071ba7c10e25facd7ac3515cf9aa2694482f6c68a8fa0ba143e71abc9230d"
    outgoing_digest = "268ffb6aa6db7302c3ab8e5eef5fbd8a94212fb8df683ee9df14c531b42ce302"

    def test_transport_and_option_helpers(self):
        self.assertEqual(gi.source_pools(self.export)[-0x3e50], ["TCPIP.CPP"])
        self.assertEqual(self.loads(-0x3e50), {0x10744fc8, 0x107452b8, 0x10745368, 0x10745560, 0x10745884})
        self.assertFalse(self.tables)
        self.assertFalse(self.vectors & self.addresses)
        self.assertFalse(self.data_references())
        self.assertEqual(self.export.assembly[0x10744fbc], "blr")
        self.assertIn(0x10745e00, self.starts)
        self.assertIn(0x1074eec0, self.starts)
        for option in (0x1074ed70, 0x1074edf0):
            callers = {self.owners.get(pc) for pc, target in self.export.target.items() if target == option}
            self.assertEqual(callers, {0x10745ba0})
        self.assertEqual(self.export.target[0x1073aa68], 0x10745af0)


if __name__ == "__main__":
    unittest.main()
