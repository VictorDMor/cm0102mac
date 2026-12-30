"""Pin the startup, league and season screen descriptors and their callers."""
import unittest

import setup_start_audit as audit
from adapter_inventory_checks import ProductionChecks


class StartScreen(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "setup_start"
    verify = staticmethod(audit.require_setup_start_index)
    instruction_count = 3989
    padding_after_returns = {0x1034178c}
    gaps = 26, 9
    call_counts = 142, 22, 326
    incoming_digest = "d49e2404151917c51ee7257b21bc9d63ca68f2e21d71ee090a2ef181d9d05a21"
    outgoing_digest = "8d3c70e5420cd6067094ce1b701290f942a3cad1fea43bd1e5124927e30e31d7"
    root_types = dict.fromkeys((0x10334550, 0x10334940, 0x10335500, 0x103366f0, 0x103373a0, 0x10337620), {"pointer"})

    def test_dispatch(self):
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        targets = [0x10343324 + i * 60 for i in range(11)]
        self.assertEqual(self.tables, {0x10343320: targets})
        references = {0x108b91bc: 0x10337620, 0x108b91c4: 0x103373a0,
                      0x108b91cc: 0x103366f0, 0x108b91d4: 0x10335500,
                      0x108b91ec: 0x10334940, 0x108b91f4: 0x10334550}
        references.update({0x108ced80 + 4 * i: pc for i, pc in enumerate(targets)})
        self.assertEqual(self.data_references(), references)
        self.assertEqual(self.export.target[0x10334e14], 0x10335330)
        self.assertEqual(self.export.target[0x10335420], 0x10343200)
        self.assertEqual(self.export.target[0x1034398c], 0x1034e8a0)
        self.assertEqual(self.export.target[0x103349b8], 0x103417b0)
        self.assertEqual(self.loads(-0x4e18) & self.addresses,
                         {0x10334574, 0x1033497c, 0x10335358, 0x10335540,
                          0x10336730, 0x103373cc, 0x1033763c, 0x103417b8, 0x1034324c, 0x10355d00})


if __name__ == "__main__":
    unittest.main()
