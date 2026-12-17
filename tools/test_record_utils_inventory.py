"""Check record utility callers, original boundaries and production routes."""
import unittest

import game_inventory as gi
import record_utils_audit as audit
from adapter_inventory_checks import ProductionChecks


class RecordUtilsInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "record_utils"
    verify = staticmethod(audit.require_record_utils_index)
    instruction_count = 1444
    gaps = 20, 0
    call_counts = 260, 0, 166
    incoming_digest = "c6fbaad44860225c29bec279e44310eecb12c3e11605457c7efa5681b2f6461a"
    outgoing_digest = "6e68b214c50486155c52bbbe79acacb3e51c25e9f1c85d3cf130fd8685c82ab5"

    def test_source_and_neighbors(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.data_references())
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x5034], ["PRINTOUTS.CPP"])
        self.assertEqual(pools[-0x5030], ["RECORD_UTILS.CPP"])
        self.assertEqual(pools[-0x5020], ["SCOUT_MANAGER.CPP"])
        self.assertEqual({self.owners[pc] for pc in self.loads(-0x5030)}, set(audit.ENTRIES))
        # The adjacent initializer and the print routines are the only
        # users of the two date cells. Neither belongs to record utilities.
        self.assertEqual(self.loads(-0x5038), {0x10309f08, 0x1030a95c, 0x1030ae90, 0x1030b420,
                                               0x1030bfe0, 0x1030c558, 0x1030ceb8, 0x1030d474})
        self.assertEqual(self.loads(-0x503c), {0x10309f00, 0x1030ae8c, 0x1030b418, 0x1030bfd8, 0x1030d484})
        self.assertEqual(self.export.assembly[0x1030d498], "blr")
        self.assertEqual(self.export.assembly[0x1030eb70], "blr")
        self.assertIn(0x1030eba8, self.loads(-0x5020))


if __name__ == "__main__":
    unittest.main()
