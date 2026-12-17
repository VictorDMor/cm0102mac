"""Independent callers, transition vectors and boundaries of the base rulebook."""
import unittest

import game_inventory as gi
import ruling_body_audit as audit
from adapter_inventory_checks import ProductionChecks


class RulebookInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "ruling_body"
    verify = staticmethod(audit.require_ruling_body_index)
    instruction_count = 2114
    gaps = 41, 5
    root_types = {
        0x105b3360: {"pointer"}, 0x105b3370: {"pointer"}, 0x105b3380: {"pointer"},
        0x105bb4c0: {"call", "pointer"}, 0x105bbb10: {"pointer"}, 0x105bbd40: {"pointer"},
        0x105bc2a0: {"pointer"}, 0x105bcee0: {"pointer"}, 0x105bcf80: {"pointer"},
    }
    call_counts = 145, 6, 157
    incoming_digest = "93c4307408c1c3a702c55b831d55cb6d5c8d651d0ee2e13a5320a371bfb6033c"
    outgoing_digest = "0f32eaf6a12eac95f6b7c64cc9020e7efc68791ec3a2f38ff16694d509992991"

    def test_pool_and_neighbors(self):
        self.assertFalse(self.tables)
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x4370], ["RB_USA.CPP"])
        self.assertEqual(pools[-0x436c], ["RULING_BODY.CPP"])
        self.assertEqual(pools[-0x4368], ["ARGENTINA_RULES.CPP"])
        self.assertEqual(self.loads(-0x436c), {0x105bb3f0, 0x105bb570, 0x105bb8c0, 0x105bc2d0,
                                               0x105bc628, 0x105bca30, 0x105bcf88, 0x105bd338})
        self.assertEqual(self.loads(-0x5ef8), {0x105bb3fc, 0x105bb4e0})
        for last in (0x105b3358, 0x105b3380, 0x105bb3d8, 0x105bd560):
            self.assertEqual(self.export.assembly[last], "blr")
        # The next constructor uses a different base (national competition rules).
        self.assertEqual(self.export.target[0x105bd584], 0x105c4120)

    def test_virtual_methods_and_destructor(self):
        self.assertEqual(self.vectors & set(self.owners), set(self.root_types))
        word = self.export.word
        base = word(gi.TOC - 0x5ef8)
        table = [word(base + offset) for offset in range(8, 0x28, 4)]
        self.assertEqual(table, [0x108bbab4, 0x108bbabc, 0x108bbaac, 0x108bb7cc,
                                 0x108bba9c, 0x108bbaa4, 0x108bb7d4, 0x108bb7dc])
        targets = [0x105bbd40, 0x105bbb10, 0x105bc2a0, 0x105b3360,
                   0x105bcf80, 0x105bcee0, 0x105b3370, 0x105b3380]
        table.append(0x108bbac4)
        targets.append(0x105bb4c0)
        self.assertEqual({p: v for p, v in self.data_references().items() if not v & 3},
                         dict(zip(table, targets, strict=True)))
        for descriptor in table:
            self.assertEqual(word(descriptor + 4), gi.TOC)


if __name__ == "__main__":
    unittest.main()
