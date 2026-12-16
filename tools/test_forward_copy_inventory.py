"""Original bounds, all direct users and production routes for forward byte copy."""
import unittest

import forward_copy_audit as audit
from adapter_inventory_checks import ProductionChecks


class ForwardCopyInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "forward_copy"
    verify = staticmethod(audit.require_forward_copy_index)
    instruction_count = 13
    gaps = 3, 0
    call_counts = 63, 0, 0
    incoming_digest = "e11d8f7fecf059210d224aaf4f96b294e34a43b2bf7f75c0924fee54072214b5"
    outgoing_digest = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"

    def test_leaf(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.vectors & set(self.owners))
        self.assertEqual(self.data_references(), {})


if __name__ == "__main__":
    unittest.main()
