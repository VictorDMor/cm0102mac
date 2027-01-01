"""Annual award ownership across the World Cup and year-rating boundaries."""
import unittest

import game_inventory as gi
import year_award_audit as audit
from adapter_inventory_checks import ProductionChecks


class YearAward(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "year_award"
    verify = staticmethod(audit.require_year_award_index)
    instruction_count = 1472
    gaps = 20, 0
    root_types = {pc: {"pointer"} for pc in (0x1044cbe0, 0x1044ce60, 0x1044d690, 0x1044e210)}
    call_counts = 283, 2, 149
    incoming_digest = "5d9ef2e57fedf6d6c19ba77fcee4dd68ab4f1b8a285e79a8f7992d67ea0523bc"
    outgoing_digest = "73749006d94a15e42b1bbfda0be2b927122498e46059fd42c9d7ea1fe53f14e6"

    def test_annual_methods_and_shortlist(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.export.assembly[0x1044cac8], "blr")
        self.assertEqual(self.starts[0x1044e220], {"call"})
        self.assertEqual(gi.source_pools(self.export)[-0x49e8], ["YEAR_AWARD.CPP"])
        self.assertEqual(self.loads(-0x49e8), {0x1044cc88, 0x1044ce80, 0x1044d6b4})
        self.assertEqual(self.loads(-0x61a8), {0x1044cb14, 0x1044cc00})
        vtable = self.export.word(gi.TOC - 0x61a8)
        self.assertEqual(vtable, 0x108cf5f0)
        self.assertEqual([self.export.word(self.export.word(vtable + i)) for i in range(8, 24, 4)],
                         [0x1044cbe0, 0x1044ce60, 0x1044e210, 0x1044d690])
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        self.assertEqual(self.data_references(), {0x108b989c: 0x1044e210, 0x108b98a4: 0x1044d690,
                                                  0x108b98ac: 0x1044ce60, 0x108b98b4: 0x1044cbe0})
        for site, target in (
            (0x1044cb10, 0x10435ba0), (0x1044cb70, 0x1044cc60), (0x1044cba4, 0x10437cc0),
            (0x1044cc18, 0x10437e40), (0x1044cc24, 0x10435c00), (0x1044cdc4, 0x10437cc0),
            (0x1044cf74, 0x104380c0), (0x1044cfcc, 0x104370f0), (0x1044cfe0, 0x1044d250),
            (0x1044d058, 0x10384950), (0x1044d124, 0x10384950), (0x1044d1f0, 0x10384950),
            (0x1044d230, 0x10437130),
        ):
            self.assertEqual(self.export.target[site], target)


if __name__ == "__main__":
    unittest.main()
