"""Pin both start-screen descriptors and the shared background and colour callers."""
import unittest

import setup_start_audit as audit
from adapter_inventory_checks import ProductionChecks


class StartScreen(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "setup_start"
    verify = staticmethod(audit.require_setup_start_index)
    instruction_count = 1603
    gaps = 13, 4
    call_counts = 139, 14, 165
    incoming_digest = "38f427e36b3783079f19dcee3854b421e9da437cb912353c31f13c52472c55cf"
    outgoing_digest = "8e7d1c2eb8365e0ab678f9527a1659ba094c8c7fc95378e0cb64138b6fb23ab1"
    root_types = {0x10334550: {"pointer"}, 0x10334940: {"pointer"}}

    def test_dispatch(self):
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        targets = [0x10343324 + i * 60 for i in range(11)]
        self.assertEqual(self.tables, {0x10343320: targets})
        references = {0x108b91ec: 0x10334940, 0x108b91f4: 0x10334550}
        references.update({0x108ced80 + 4 * i: pc for i, pc in enumerate(targets)})
        self.assertEqual(self.data_references(), references)
        self.assertEqual(self.export.target[0x10334e14], 0x10335330)
        self.assertEqual(self.export.target[0x10335420], 0x10343200)
        self.assertEqual(self.export.target[0x103349b8], 0x103417b0)
        self.assertEqual(self.loads(-0x4e18) & self.addresses,
                         {0x10334574, 0x1033497c, 0x10335358, 0x103417b8, 0x1034324c, 0x10355d00})


if __name__ == "__main__":
    unittest.main()
