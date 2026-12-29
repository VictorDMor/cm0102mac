"""Verify the shared history file routines against the private export."""
import unittest

import file_llist_audit as audit
import game_inventory as gi
from adapter_inventory_checks import ProductionChecks


class FileListInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "file_llist"
    verify = staticmethod(audit.require_file_llist_index)
    instruction_count = 1496
    gaps = 7, 9
    unreachable_branches = {0x10749aa0: 0x10749f94}
    call_counts = 70, 1, 304
    incoming_digest = "a98a4b65209b80ad7fbc315e289b7448f191efd516c7ebec6bb46d0957112e21"
    outgoing_digest = "1fcd5e5c185442172308a0cf67f69ea06b43daf8e17e2869f8309201dad3aa17"

    def test_file_list_boundaries(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.data_references())
        self.assertFalse(self.vectors & self.addresses)
        self.assertEqual(self.export.assembly[0x10748bac], "blr")
        self.assertEqual(self.starts[0x1074a350], {"call"})
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x3e30], ["ZIPDIR.CPP"])
        self.assertEqual(pools[-0x3e2c], ["FILE_LLIST.CPP"])
        self.assertEqual(self.loads(-0x3e2c), {0x10748bb8, 0x10748d00, 0x107495d8, 0x10749ff0})
        self.assertEqual(self.export.target[0x10749a0c], 0x107495b0)


if __name__ == "__main__":
    unittest.main()
