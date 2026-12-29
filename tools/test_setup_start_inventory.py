"""Pin the start-screen descriptor and its one direct call to the command-line loader."""
import unittest

import setup_start_audit as audit
from adapter_inventory_checks import ProductionChecks


class StartScreen(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "setup_start"
    verify = staticmethod(audit.require_setup_start_index)
    instruction_count = 948
    gaps = 5, 3
    call_counts = 1, 1, 117
    incoming_digest = "94fedf08b3f41e7426d0a5f29a7bfd55aee476123ac2ba51c52ff0d723d769ad"
    outgoing_digest = "7d7283117184345927e9f31840ecef730b4e2507b950b92c5e4992bd8a047b61"
    root_types = {0x10334940: {"pointer"}}

    def test_dispatch(self):
        self.assertEqual(self.vectors & self.addresses, {0x10334940})
        self.assertEqual(set(self.data_references().values()), {0x10334940})
        self.assertEqual(self.export.target[0x103349b8], 0x103417b0)
        self.assertEqual(self.loads(-0x4e18) & self.addresses, {0x1033497c, 0x103417b8})


if __name__ == "__main__":
    unittest.main()
