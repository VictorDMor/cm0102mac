"""Base methods shared by monthly, annual and team results."""
import unittest

import award_base_audit as audit
import game_inventory as gi
from adapter_inventory_checks import ProductionChecks


class AwardBase(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "award_base"
    verify = staticmethod(audit.require_award_base_index)
    instruction_count = 298
    gaps = 14, 0
    root_types = {0x10435c00: {"pointer", "call"}, 0x10436050: {"pointer"}, 0x10436060: {"pointer"},
                  0x10436070: {"pointer"}}
    call_counts = 11, 0, 2
    incoming_digest = "24798d7cbf9ca6749a6858f0c3b777a9d24304dea039a1369d456f0d2627a37f"
    outgoing_digest = "32f1e42f7681bc5cde59531e4e85c426281700f915f0c943a957c1e4f77a5b8e"

    def test_base_and_derived_classes(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.loads(-0x6208), {0x10435ba8, 0x10435c18})
        vtable = self.export.word(gi.TOC - 0x6208)
        self.assertEqual(vtable, 0x108cf394)
        self.assertEqual([self.export.word(self.export.word(vtable + i)) for i in range(8, 24, 4)],
                         [0x10435c00, 0x10436050, 0x10436060, 0x10436070])
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        self.assertEqual(self.data_references(), {0x108b95ec: 0x10436050, 0x108b95f4: 0x10436060,
                                                  0x108b95fc: 0x10436070, 0x108b9604: 0x10435c00})
        for target, sites in (
            (0x10435ba0, (0x10442958, 0x1044cb10, 0x1044a608)),
            (0x10435c00, (0x10442aac, 0x1044cc24, 0x1044a6fc)),
            (0x10435c50, (0x10442ec0, 0x1044d038, 0x1044d104, 0x1044d1d0, 0x1044b554)),
        ):
            for site in sites:
                self.assertEqual(self.export.target[site], target)
        self.assertEqual(self.export.target[0x10435c28], 0x107735a0)
        self.assertEqual(self.export.target[0x10435eb8], 0x10363ca0)


if __name__ == "__main__":
    unittest.main()
