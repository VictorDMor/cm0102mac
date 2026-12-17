"""Independent boundaries, table ownership, call sites and production routes."""
import hashlib
import struct
import unittest

import game_inventory as gi
import transfer_screens_audit
import virtual_staff_audit as audit
import weather_audit
from adapter_inventory_checks import ProductionChecks


class VirtualStaffInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "virtual_staff"
    verify = staticmethod(audit.require_virtual_staff_index)
    instruction_count = 2473
    gaps = 25, 10
    unreachable_branches = {0x10430ed8: 0x10431244}
    padding_after_returns = {0x104308d4}
    call_counts = 46, 28, 97
    incoming_digest = "23ca1537d7022b417f71e3002e41b1684a79e737d077fa7bed0f9a1eb28f465d"
    outgoing_digest = "adf7ddc1c7a0ef65a187136e40d839c76600e407b144f97222fdbb3d5146303c"

    def test_unit_and_its_neighbors(self):
        self.assertEqual(audit.MODULE, (transfer_screens_audit.MODULE[1], weather_audit.MODULE[0]))
        self.assertEqual(self.export.assembly[0x1042fe04], "blr")
        self.assertFalse(self.vectors & set(self.owners))
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x4ab0], ["VIRTUAL_STAFF.CPP"])
        self.assertEqual(pools[-0x4a98], ["WEATHER.CPP"])
        self.assertEqual(self.export.word(gi.TOC - 0x4ab0), 0x1082ac98)
        self.assertEqual(self.loads(-0x4ab0), {0x1042fe18, 0x104300a8, 0x10431e54})
        self.assertEqual(self.loads(-0x4aa8), {0x1042fe20})
        self.assertEqual(self.loads(-0x4aac), {0x1042fe1c})
        self.assertEqual(self.loads(-0x4ab4), {0x10431390})
        self.assertEqual(self.loads(-0x4ab8), {0x10431894})

    def test_assignment_cases_and_aliases(self):
        site, table = 0x104318a4, 0x108cf314
        words = [self.export.word(table + i * 4) for i in range(8)]
        self.assertEqual(self.export.word(gi.TOC - 0x4ab8), table)
        self.assertEqual(self.tables, {site: words})
        self.assertEqual(hashlib.sha256(struct.pack(">8I", *words)).hexdigest(),
                         "5f5fe4d3cabab76c7c908fc5cb30966ea160e07a4eb6efc441dda876be20a41f")
        self.assertEqual({self.owners[label] for label in words}, {0x10431370})
        refs = self.data_references()
        for i, label in enumerate(words):
            self.assertEqual(refs.pop(table + 4 * i), label)
        # An unaligned value repeated in Pascal strings, never a code address.
        self.assertEqual(len(refs), 33)
        self.assertEqual(set(refs.values()), {0x10432031})
        for pc in refs:
            self.assertEqual(self.export.word(pc + 4), 0x303a7872)


if __name__ == "__main__":
    unittest.main()
