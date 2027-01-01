"""Staff and club histories, honours and manager totals."""
import unittest

import game_inventory as gi
import staff_records_audit as audit
from adapter_inventory_checks import ProductionChecks


class StaffRecords(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "staff_records"
    verify = staticmethod(audit.require_staff_records_index)
    instruction_count = 8470
    gaps = 57, 5
    root_types = {0x10389580: {"pointer"}}
    call_counts = 578, 68, 491
    incoming_digest = "192591fdb8d1ddcd8a6f27cadbd69308bbacee8591e662be1eca35d81da29ec0"
    outgoing_digest = "5bf4012033f0392ef2f8ae61c26fc6bb446d8c422e714a0ce828f64c3c200370"

    def test_source_and_manager_comparator(self):
        self.assertEqual(gi.source_pools(self.export)[-0x4d94], ["STAFF_RECORDS.CPP"])
        self.assertEqual(self.loads(-0x4d94), {
            0x10381140, 0x10381bb0, 0x10382314, 0x103828a8, 0x10382e7c, 0x1038344c, 0x10383b9c,
            0x10384050, 0x10384518, 0x10384700, 0x10384840, 0x10384998, 0x103853e8, 0x10385534,
            0x10386a54, 0x10386bf4, 0x10386da4, 0x10388078, 0x103883e8, 0x1038886c, 0x1038892c,
            0x10388a00, 0x10388cc8, 0x10388e8c, 0x1038927c,
        })
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, {0x10389580})
        self.assertEqual(self.data_references(), {0x108b9244: 0x10389580})
        self.assertEqual(self.export.word(gi.TOC - 0x4da0), 0x108b9244)
        self.assertEqual(self.loads(-0x4da0), {0x10388bcc})
        self.assertEqual(self.export.target[0x10388bd8], 0x10768300)


if __name__ == "__main__":
    unittest.main()
