"""Pin both start-screen descriptors and the shared background and colour callers."""
import unittest

import setup_start_audit as audit
from adapter_inventory_checks import ProductionChecks


class StartScreen(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "setup_start"
    verify = staticmethod(audit.require_setup_start_index)
    instruction_count = 1222
    gaps = 11, 3
    call_counts = 134, 12, 137
    incoming_digest = "e0526418cfb40eea36c918d17a1bd882407f6f6221e8939c8eaa02e4fb2a77d7"
    outgoing_digest = "ced7079b70d7486aaccccf5b9e74d6887444a63dba73883656b1e544224218e5"
    root_types = {0x10334550: {"pointer"}, 0x10334940: {"pointer"}}

    def test_dispatch(self):
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        self.assertEqual(self.data_references(), {0x108b91ec: 0x10334940, 0x108b91f4: 0x10334550})
        self.assertEqual(self.export.target[0x103349b8], 0x103417b0)
        self.assertEqual(self.loads(-0x4e18) & self.addresses, {0x10334574, 0x1033497c, 0x103417b8, 0x10355d00})


if __name__ == "__main__":
    unittest.main()
