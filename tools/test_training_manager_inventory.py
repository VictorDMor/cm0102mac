"""Independent source, entry and call checks for TRAINING_MANAGER.CPP."""
import unittest

import game_inventory as gi
import training_manager_audit as audit
from adapter_inventory_checks import ProductionChecks


class TrainingManagerInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "training_manager"
    verify = staticmethod(audit.require_training_manager_index)
    root_types = {0x103d5f00: {"call", "pointer"}}
    instruction_count = 6129
    gaps = 50, 13
    call_counts = 97, 57, 344
    incoming_digest = "deba0df1d4ff9137f27b4741db49414f214e7928c7db9fc8f6087ceceae1b0f2"
    outgoing_digest = "cc2f6a66ab792cbd3838bc62b06a5ee6beb347d643c2f69ccf41a681cf666b79"

    def test_comparator_and_source_boundaries(self):
        pools = gi.source_pools(self.export)
        self.assertEqual((pools[-0x4c8c], pools[-0x4c78], pools[-0x4c6c]),
                         (["TRAINING_EDIT_SESSION.CPP"], ["TRAINING_MANAGER.CPP"], ["TRAINING_SCHEDULE.CPP"]))
        # The last editor method writes the selected schedule. The callback
        # following the manager's comparator constructs a schedule.
        self.assertEqual(self.export.target[0x103cfe0c], 0x103d66a0)
        self.assertEqual(self.export.target[0x103d5f28], 0x103df0a0)
        self.assertEqual(self.starts[audit.MODULE[1]], {"call", "pointer"})
        self.assertEqual(self.vectors & set(self.owners), {0x103d5f00})
        self.assertEqual(self.data_references(), {0x108b9314: 0x103d5f00})
        self.assertEqual(self.export.word(gi.TOC - 0x4c88), 0x108b9314)
        self.assertEqual(self.export.word(0x108b9318), gi.TOC)
        # Search and sorting share the transition vector. The bounds
        # checks also invoke its target directly.
        self.assertEqual(self.loads(-0x4c88), {0x103d59a4, 0x103d5ba0, 0x103d5cf0})
        self.assertEqual({pc for pc, target in self.export.target.items() if target == 0x103d5f00},
                         {0x103d5bd8, 0x103d5c0c})


if __name__ == "__main__":
    unittest.main()
