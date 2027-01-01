"""Check both screen descriptors and the bounds between initialization and AWOL."""
import unittest

import award_screens_audit as audit
import game_inventory as gi
from adapter_inventory_checks import ProductionChecks


class AwardScreens(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "award_screens"
    verify = staticmethod(audit.require_award_screens_index)
    instruction_count = 3119
    gaps = 30, 3
    call_counts = 13, 9, 242
    incoming_digest = "f6231c6988d49ce63d870d039a0bbb8ea7418f11b0aeae607122fa53dc2e0ac5"
    outgoing_digest = "b36bdccbb2ce7f5a3b990a59111d67feea6fcdf243a0240577e8430a288fe735"
    root_types = {pc: {"pointer"} for pc in (
        0x10000180, 0x10000700, 0x100020b0, 0x100024d0, 0x10002570, 0x100026d0, 0x10002c70,
    )}
    root_types[0x10002070] = {"call", "pointer"}

    def test_sources_and_screen_pairs(self):
        self.assertFalse(self.tables)
        self.assertEqual(gi.source_pools(self.export)[-0x5a10], ["AWARD_SCREENS.CPP"])
        self.assertEqual({self.owners[pc] for pc in self.loads(-0x5a10)}, {
            0x10000070, 0x10000180, 0x10000710, 0x100011d0, 0x10001500,
            0x100020b0, 0x100025b0, 0x100026d0, 0x10002e10,
        })
        # Show installs the matching builder and event callback.
        for slot, method, callers in (
            (-0x5a14, 0x10000180, {0x10000070, 0x100020b0}),
            (-0x5a18, 0x100020b0, {0x10000070, 0x100020b0}),
            (-0x5a20, 0x100026d0, {0x100025b0}),
            (-0x5a24, 0x10002c70, {0x100025b0}),
        ):
            self.assertEqual(self.export.word(self.export.word(gi.TOC + slot)), method)
            self.assertEqual({self.owners[pc] for pc in self.loads(slot)}, callers)

    def test_method_table(self):
        word = self.export.word
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        methods = [0x10002c70, 0x100026d0, 0x10002570, 0x100024d0, 0x10002070,
                   0x10000700, 0x100020b0, 0x10000180]
        refs = self.data_references()
        first = word(gi.TOC - 0x5a24)
        for i, target in enumerate(methods):
            self.assertEqual(refs.pop(first + 8 * i), target)
            self.assertEqual(word(first + 8 * i + 4), gi.TOC)
        # Remaining numeric matches in other code and packed data are
        # neither routine entries nor transition vectors.
        self.assertEqual(len(refs), 9)
        self.assertFalse(set(refs.values()) & set(audit.ENTRIES))
        self.assertFalse(any(word(pc + 4) == gi.TOC for pc in refs))
        for caller in (0x103b3c0c, 0x103c5344):
            self.assertEqual(self.export.target[caller], 0x10002070)
        for caller in (0x1006d9d4, 0x102a8aac):
            self.assertEqual(self.export.target[caller], 0x10000070)


if __name__ == "__main__":
    unittest.main()
