"""Check the original training schedule boundaries and dispatch table."""
import unittest

import game_inventory as gi
import training_schedule_audit as audit
from adapter_inventory_checks import ProductionChecks


class TrainingScheduleInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "training_schedule"
    verify = staticmethod(audit.require_training_schedule_index)
    root_types = {0x103d5f10: {"call", "pointer"}, 0x103d6b40: {"pointer"}}
    instruction_count = 866
    gaps = 9, 1
    call_counts = 44, 1, 84
    incoming_digest = "47094df4d1d0fde7ba9e4bd737d167d1aa302dc8a04a439316e120f1cb069703"
    outgoing_digest = "a875bbc1c91b562c46dddd7d74360c062f7dce3c02244421e79866fc01022d4d"

    def test_vectors_and_preset_labels(self):
        preset = [0x103d5f9c, 0x103d5fb8, 0x103d5fd8, 0x103d6020,
                  0x103d6044, 0x103d5ffc, 0x103d6068, 0x103d608c]
        self.assertEqual(self.tables, {0x103d5f98: preset})
        self.assertTrue(all(self.owners[pc] == 0x103d5f70 for pc in preset))
        self.assertEqual(self.vectors & set(self.owners), set(self.root_types))
        address = self.export.word(gi.TOC - 0x4c64)
        self.assertEqual(address, 0x108cf214)
        pointers = {address + 4 * i: pc for i, pc in enumerate(preset)}
        for slot, vector, entry, callers in ((-0x621c, 0x108b9324, 0x103d5f10, {0x103cf600, 0x103cfe70}),
                                             (-0x6218, 0x108b931c, 0x103d6b40, {0x103db0e8})):
            self.assertEqual(self.export.word(gi.TOC + slot), vector)
            self.assertEqual(self.export.word(vector + 4), gi.TOC)
            self.assertEqual(self.loads(slot), callers)
            pointers[vector] = entry
        self.assertEqual(self.data_references(), pointers)

    def test_schedule_record_and_neighbors(self):
        pools = gi.source_pools(self.export)
        self.assertEqual([pools[k] for k in (-0x4c78, -0x4c6c, -0x4c1c)],
                         [["TRAINING_MANAGER.CPP"], ["TRAINING_SCHEDULE.CPP"], ["TRAINING_SCREENS.CPP"]])
        self.assertEqual(self.loads(-0x4c6c), {0x103d635c, 0x103d64dc, 0x103d66cc, 0x103d684c, 0x103d69dc, 0x103d6b88})
        self.assertEqual(self.starts[0x103d5f00], {"call", "pointer"})
        self.assertEqual(self.starts[audit.MODULE[1]], {"call"})
        # Same record initialized for 167 manager slots and used by the
        # editor. The next function constructs the screen's edit session.
        for site, target in ((0x103cfe88, 0x10773320), (0x103d5f28, 0x103df0a0),
                             (0x103d0fc8, 0x103d60d0), (0x103d0d50, 0x103d60e0),
                             (0x103d6b58, 0x103d6b80), (0x103d6d18, 0x103cf5f0)):
            self.assertEqual(self.export.target[site], target)


if __name__ == "__main__":
    unittest.main()
