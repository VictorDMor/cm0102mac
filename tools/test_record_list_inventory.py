"""Check linked-list operations independently of the lifetime owners."""
import unittest

import record_list_audit as audit
from adapter_inventory_checks import ProductionChecks
from utility_object_audit import UTILITY_OBJECT_ENTRIES


class RecordListInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "record_list"
    verify = staticmethod(audit.require_record_list_index)
    instruction_count = 229
    gaps = 12, 3
    call_counts = 739, 1, 8
    incoming_digest = "7bbca2170fbdae8c610410425c5086393090e38688792a1e1616544814b43881"
    outgoing_digest = "fede0e7e71efc5f6654bd6a5ef9d71abc01e83f2751bf714c63211e0a913c0ae"

    def test_list_boundaries_and_lifetimes(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.vectors & set(self.owners))
        self.assertFalse(self.data_references())
        self.assertEqual(self.export.assembly[0x10738d04], "blr")
        self.assertEqual(self.starts[audit.MODULE[1]], {"call"})
        self.assertEqual(UTILITY_OBJECT_ENTRIES[:5],
                         (0x10738b20, 0x10738ba0, 0x10738c00, 0x10738c20, 0x10738ca0))
        self.assertTrue(set(UTILITY_OBJECT_ENTRIES).isdisjoint(self.owners))
        construct, destroy = UTILITY_OBJECT_ENTRIES[:2]
        for site, target in ((0x10738d5c, construct), (0x10738d98, construct), (0x10738f10, destroy),
                             (0x10738fcc, destroy), (0x10739040, destroy), (0x10739088, audit.ENTRIES[0])):
            self.assertEqual(self.export.target[site], target)
        self.assertEqual(self.export.target[0x104894f4], 0x10738f50)


if __name__ == "__main__":
    unittest.main()
