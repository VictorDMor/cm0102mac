"""Track the national award history from its monthly reset to the sorted rows."""
import unittest

import game_inventory as gi
import month_ratings_audit as audit
from adapter_inventory_checks import ProductionChecks


class MonthRatings(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "month_ratings"
    verify = staticmethod(audit.require_month_ratings_index)
    instruction_count = 708
    gaps = 11, 1
    root_types = {0x104442b0: {"pointer"}}
    call_counts = 30, 2, 65
    incoming_digest = "a35830cecc7f5c9b1a7cd58ee08d023857480a24491cafd81a37367755448469"
    outgoing_digest = "54123535e5cfe6c547e11c6c260a8f938f41975530b701c350fdfce014e5db5c"

    def test_history_lifetime_and_callback(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.export.assembly[0x1044384c], "blr")
        self.assertEqual(self.starts[0x10444390], {"call"})
        self.assertEqual(gi.source_pools(self.export)[-0x4a30], ["MONTH_RATINGS.CPP"])
        self.assertEqual(self.loads(-0x4a30), {0x10443938, 0x10443c40, 0x10443f88})
        for entry, caller in (
            (0x10443850, 0x10446bd4), (0x104438b0, 0x1044444c),
            (0x10443910, 0x10443888), (0x10443c20, 0x10446d08),
            (0x10443e20, 0x10444568), (0x10443f00, 0x10444534),
            (0x10443f70, 0x10443eb8), (0x10444180, 0x104493a8),
        ):
            self.assertEqual(self.export.target[caller], entry)
        self.assertEqual(self.export.target[0x104441b8], 0x10768300)
        self.assertEqual(self.loads(-0x61d0), {0x10444198})
        self.assertEqual(self.export.word(gi.TOC - 0x61d0), 0x108b9764)
        self.assertEqual(self.data_references(), {0x108b9764: 0x104442b0})
        self.assertEqual(self.vectors & self.addresses, {0x104442b0})
        self.assertEqual({self.export.target[pc] for pc in self.owners if pc in self.export.target
                          and self.export.target[pc] not in self.owners},
                         {0x10727890, 0x10739890, 0x10747a80, 0x10747cc0, 0x10768300, 0x10768810,
                          0x10769b60, 0x107735a0, 0x10775130, 0x10775170, 0x107751b0, 0x1077b720})


if __name__ == "__main__":
    unittest.main()
