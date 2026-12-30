"""Pin the startup and league screen descriptors and their callers."""
import unittest

import setup_start_audit as audit
from adapter_inventory_checks import ProductionChecks


class StartScreen(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "setup_start"
    verify = staticmethod(audit.require_setup_start_index)
    instruction_count = 3584
    padding_after_returns = {0x1034178c}
    gaps = 21, 7
    call_counts = 141, 19, 297
    incoming_digest = "4dbec53c181dc415055147dc80bed084bd9de6041ccad51793ca6366b1df30db"
    outgoing_digest = "ea8457b82b3a8eac1216a32333bd56b9d7fa3c0f3ee8ee489accb7821df34f32"
    root_types = dict.fromkeys((0x10334550, 0x10334940, 0x10335500, 0x103366f0), {"pointer"})

    def test_dispatch(self):
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        targets = [0x10343324 + i * 60 for i in range(11)]
        self.assertEqual(self.tables, {0x10343320: targets})
        references = {0x108b91cc: 0x103366f0, 0x108b91d4: 0x10335500,
                      0x108b91ec: 0x10334940, 0x108b91f4: 0x10334550}
        references.update({0x108ced80 + 4 * i: pc for i, pc in enumerate(targets)})
        self.assertEqual(self.data_references(), references)
        self.assertEqual(self.export.target[0x10334e14], 0x10335330)
        self.assertEqual(self.export.target[0x10335420], 0x10343200)
        self.assertEqual(self.export.target[0x103349b8], 0x103417b0)
        self.assertEqual(self.loads(-0x4e18) & self.addresses,
                         {0x10334574, 0x1033497c, 0x10335358, 0x10335540,
                          0x10336730, 0x103417b8, 0x1034324c, 0x10355d00})


if __name__ == "__main__":
    unittest.main()
