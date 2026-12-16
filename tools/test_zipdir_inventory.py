"""Independent source, file layout and dispatch checks for ZIPDIR.CPP."""
import unittest

import game_inventory as gi
import zipdir_audit as audit
from adapter_inventory_checks import ProductionChecks


class ZipdirInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "zipdir"
    verify = staticmethod(audit.require_zipdir_index)
    instruction_count = 1385
    gaps = 17, 6
    # An earlier unconditional exit skips this branch and the following nop.
    unreachable_branches = {0x10748774: 0x10748790}
    call_counts = 1634, 18, 110
    incoming_digest = "1a4541a1fed622566a21299c33cc0a1634ddba345f979d742b99f0a94e24de4b"
    outgoing_digest = "f554f895b952ecd376f0c01f29dababb190df1de35c15d82ef526d7da8bc2276"

    def test_archive_boundaries(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.vectors & set(self.owners))
        # Three incidental byte sequences spell unaligned addresses. Only
        # the last occurs at an aligned data word. None is executable.
        incidental = {0x100ef8a6: 0x10747fe3, 0x102e6092: 0x1074809e, 0x108eaf80: 0x107479db}
        self.assertEqual(self.data_references(), {0x108eaf80: incidental[0x108eaf80]})
        for source, value in incidental.items():
            self.assertEqual(self.export.word(source), value)
            self.assertNotEqual(value & 3, 0)
        self.assertEqual(self.export.assembly[0x107475a8], "blr")
        self.assertEqual(self.starts[audit.MODULE[1]], {"call"})
        self.assertEqual(self.export.target[0x10748770], 0x107487f0)
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x3e30], ["ZIPDIR.CPP"])
        self.assertEqual(pools[-0x3e2c], ["FILE_LLIST.CPP"])
        self.assertEqual(self.loads(-0x3e30), {0x107475c8, 0x107481dc, 0x10748314, 0x10748468,
                                               0x10748610, 0x10748824, 0x10748968})
        self.assertIn(0x10748bb8, self.loads(-0x3e2c))

    def test_member_io_and_directory_edges(self):
        for site, target in ((0x107476e8, 0x10748b80), (0x10747730, 0x10748ab0),
                             (0x10747a40, 0x10748b80), (0x10748110, 0x10747a80),
                             (0x107484ac, 0x10748300), (0x1074878c, 0x10747cc0),
                             (0x10748b40, 0x10775fe0), (0x10748b9c, 0x10776360)):
            self.assertEqual(self.export.target[site], target)


if __name__ == "__main__":
    unittest.main()
