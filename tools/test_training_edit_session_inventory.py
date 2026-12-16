"""Independent source and dispatch checks for TRAINING_EDIT_SESSION.CPP."""
import unittest

import game_inventory as gi
import training_edit_session_audit as audit
from adapter_inventory_checks import ProductionChecks


class TrainingEditSessionInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "training_edit_session"
    verify = staticmethod(audit.require_training_edit_session_index)
    root_types = {0x103cf7f0: {"pointer"}, 0x103cf850: {"pointer"}}
    instruction_count = 517
    gaps = 15, 4
    call_counts = 23, 0, 33
    incoming_digest = "fdd9625721891637254a919db7ef9f4330283df3eafe50606dc4a1e7d4b19ab8"
    outgoing_digest = "9aa30278d54c30278cc1562c0bf6efefb2e023a859b6aa35359acf46f4873b19"

    def test_lifetime_vectors(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & set(self.owners), set(self.root_types))
        vectors = {0x108b9304: 0x103cf7f0, 0x108b930c: 0x103cf850}
        self.assertEqual(self.data_references(), vectors)
        for address in vectors:
            self.assertEqual(self.export.word(address + 4), gi.TOC)
        # The cleanup records include an unaligned descriptor reference.
        self.assertEqual(self.export.word(0x108c12ac), 0x108b9304)
        self.assertEqual(self.export.word(0x108c12ca), 0x108b930c)
        self.assertEqual(self.export.word(gi.TOC - 0x6220), 0x108b930c)
        self.assertEqual(self.loads(-0x6220),
                         {0x103cf608, 0x103cf810, 0x103cfe74, 0x103d0050, 0x103db0e0, 0x103dc70c})
        self.assertEqual(self.loads(-0x621c), {0x103cf600, 0x103cfe70})

    def test_session_and_neighbors(self):
        pools = gi.source_pools(self.export)
        self.assertEqual(pools[-0x4c8c], ["TRAINING_EDIT_SESSION.CPP"])
        self.assertEqual(self.loads(-0x4c8c), {0x103cf9f8})
        self.assertEqual(pools[-0x4c78], ["TRAINING_MANAGER.CPP"])
        self.assertEqual(self.starts[audit.MODULE[1]], {"call"})
        self.assertEqual(self.starts[0x103cf110], {"call"})
        # The screen opens and applies the session. Both its editing copy
        # and the manager's schedule array use the same construction helper.
        for site, target in ((0x103d6d18, 0x103cf5f0), (0x103dc634, 0x103cf890),
                             (0x103dc6ec, 0x103cf890), (0x103cf624, 0x10773320),
                             (0x103cfe88, 0x10773320), (0x103cf9a0, 0x103d2690),
                             (0x103cfd80, 0x103d64b0), (0x103cfe0c, 0x103d66a0)):
            self.assertEqual(self.export.target[site], target)


if __name__ == "__main__":
    unittest.main()
