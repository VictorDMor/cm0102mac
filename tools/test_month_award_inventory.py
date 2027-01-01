"""Pin monthly award ownership across the vtable and the country-specific callers."""
import unittest

import game_inventory as gi
import month_award_audit as audit
from adapter_inventory_checks import ProductionChecks


class MonthAward(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "month_award"
    verify = staticmethod(audit.require_month_award_index)
    instruction_count = 957
    gaps = 13, 2
    root_types = {pc: {"pointer"} for pc in (0x10442a80, 0x10442c40, 0x10443290)}
    call_counts = 168, 4, 96
    incoming_digest = "1b0e0186d50aabe964f8204ba3452eccb70fc2467de25c76ff87e96e48f1b0bd"
    outgoing_digest = "be058121614c0a891be4825889fe162317f6d846fe3fc423b38d896417f455ec"

    def test_vtable_and_monthly_history(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.export.assembly[0x10442914], "blr")
        self.assertEqual(self.starts[0x10443850], {"call"})
        self.assertEqual(gi.source_pools(self.export)[-0x4a38], ["MONTH_AWARD.CPP"])
        self.assertEqual(self.loads(-0x4a38), {0x10442b08, 0x10442c60, 0x104432b0})
        self.assertEqual(self.loads(-0x61d4), {0x1044295c, 0x10442aa0})
        vtable = self.export.word(gi.TOC - 0x61d4)
        self.assertEqual(vtable, 0x108cf4e0)
        self.assertEqual([self.export.word(self.export.word(vtable + i)) for i in range(8, 24, 4)],
                         [0x10442a80, 0x10442c40, 0x10436060, 0x10443290])
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        self.assertEqual(self.data_references(),
                         {0x108b974c: 0x10443290, 0x108b9754: 0x10442c40, 0x108b975c: 0x10442a80})
        for caller, target in (
            (0x10442958, 0x10435ba0), (0x10442a50, 0x10442ae0), (0x10442aac, 0x10435c00),
            (0x10442d98, 0x10444180), (0x10442dd4, 0x10442e10), (0x10442dec, 0x10442e10),
            (0x10442ec0, 0x10435c50), (0x10442ecc, 0x10442fd0), (0x10442f08, 0x103854f0),
            (0x10442f34, 0x103854f0),
        ):
            self.assertEqual(self.export.target[caller], target)


if __name__ == "__main__":
    unittest.main()
