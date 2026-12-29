"""Ground manager, match attendance boundary and indirect sorting callbacks."""
import unittest

import game_inventory as gi
import match_attendance_audit
import stadium_audit as audit
from adapter_inventory_checks import ProductionChecks


class StadiumInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "stadium"
    verify = staticmethod(audit.require_stadium_index)
    instruction_count = 2769
    gaps = 23, 8
    call_counts = 36, 16, 185
    root_types = {entry: {"pointer"} for entry in (0x104b36d0, 0x104b3720, 0x104b3770, 0x104b37a0)}
    incoming_digest = "79c64ea3fbf146bae8f1f9b7265ebcb8296816004c22fd97e04a27753babe087"
    outgoing_digest = "1c490eb939a360160d47c2092511dbef99671bb5b62eeb196013a23127a7d7e5"

    def test_unit(self):
        self.assertEqual(self.export.assembly[0x104aef80], "blr")
        self.assertIn(0x104b3880, self.starts)
        self.assertEqual(match_attendance_audit.RANGES, ((audit.RANGES[0][1], audit.RANGES[1][0]),))
        self.assertEqual(gi.source_pools(self.export)[-0x46dc], ["STADIUM.CPP"])
        self.assertEqual(self.loads(-0x46dc), {0x104aefa8, 0x104af468, 0x104afa38, 0x104aff48,
                                              0x104b3128, 0x104b3340})
        self.assertFalse(self.tables)

    def test_comparators(self):
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        refs = {p: v for p, v in self.data_references().items() if not v & 3}
        self.assertEqual(len(refs), 4)
        for slot, callback, readers in (
                (-0x46ec, 0x104b3770, {0x104b06d4}),
                (-0x46e8, 0x104b3720, {0x104b0600}),
                (-0x46e4, 0x104b36d0, {0x104b0608, 0x104b36a8}),
                (-0x46e0, 0x104b37a0, {0x104af428, 0x104b30bc, 0x104b32bc})):
            vector = self.export.word(gi.TOC + slot)
            self.assertEqual(refs[vector], callback)
            self.assertEqual(self.export.word(vector + 4), gi.TOC)
            self.assertEqual(self.loads(slot), readers)


if __name__ == "__main__":
    unittest.main()
