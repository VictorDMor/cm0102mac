"""Separate the calendar callbacks from screen descriptors and jump targets."""
import unittest

import game_inventory as gi
import setup_audit as audit
from adapter_inventory_checks import InventoryChecks, ProductionChecks, edges_digest


class Setup(InventoryChecks, unittest.TestCase):
    audit = audit
    verify = staticmethod(audit.require_setup_index)
    instruction_count = 34631
    gaps = 209, 64
    unreachable_branches = {0x103420a0: 0x10342870}
    padding_after_returns = {0x1034178c}
    call_counts = 281, 179, 3728
    incoming_digest = "978d9bc1bdaa26ec617b89a017573c192e20ff404c988abda7d78b9fea6b3895"
    outgoing_digest = "f62644975014b60d21a362ca01f2c98967cad4af6ee4ec2bbb7e1eb8e54c11f3"
    root_types = {pc: {"pointer"} for pc in (
        0x10334550, 0x10334940, 0x10335500, 0x103366f0, 0x103373a0, 0x10337620, 0x10337890, 0x103379f0,
        0x10337ca0, 0x10337e20, 0x10338370, 0x10338750, 0x10338b40, 0x10339690, 0x10339b80, 0x1033a2d0,
        0x1033a780, 0x1033b0a0, 0x1033b370, 0x1033bb70, 0x1033bdc0, 0x1033bfd0, 0x1033c330, 0x1033c5b0,
        0x1033c970, 0x1033cc20, 0x1033cf20, 0x1033d030, 0x1033f840, 0x1033fcf0, 0x103408d0, 0x10340db0,
        0x10340f90, 0x10341120, 0x10341340, 0x103551f0, 0x10355450, 0x10355820, 0x103558e0, 0x10355c90,
        *audit.Production.ENTRIES[:34],
    )}

    def test_source_and_callback_order(self):
        self.assertEqual(len(audit.ENTRIES), 120)
        self.assertEqual(len(audit.Production.ENTRIES), 36)
        self.assertEqual(gi.source_pools(self.export)[-0x4e18], ["SETUP.CPP"])
        loads = self.loads(-0x4e18)
        self.assertEqual((min(loads), max(loads)), (0x103342b8, 0x10356250))
        self.assertEqual(self.export.target[0x102eb764], 0x10334270)
        self.assertEqual(self.export.target[0x101195a0], audit.ENTRIES[0])
        self.assertEqual(self.export.target[0x103563f0], 0x10715880)
        self.assertEqual(self.export.target[0x103563f8], 0x10715880)
        self.assertIn(0x10356410, self.starts)
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        refs = self.data_references()
        self.assertEqual(edges_digest(refs.items()), "bce282cb12588117714e26eb233f4ba0cff4a4434453713d032e1f25d37f2ce4")
        cases = {target for targets in self.tables.values() for target in targets}
        # One data word looks like a code pointer but is unaligned.
        self.assertEqual(refs.pop(0x108e4050), 0x103498c1)
        self.assertEqual(set(refs.values()), cases | set(self.root_types))
        for i, pc in enumerate(audit.Production.ENTRIES[:34]):
            descriptor = self.export.word(gi.TOC - 0x643c - 4 * i)
            self.assertEqual(refs[descriptor], pc)
            self.assertEqual(self.export.word(descriptor + 4), gi.TOC)


class CompetitionSetup(ProductionChecks, unittest.TestCase):
    adapter = "setup"
    verify = staticmethod(audit.require_competitions_index)
    audit = audit.Production
    instruction_count = 6345
    gaps = 75, 0
    call_counts = 3, 0, 759
    incoming_digest = "449c774427166276f7e22ae8286644e19fc325ec92ce8e56b9ca6544578ec767"
    outgoing_digest = "c6a515ec1aa95d2ffa95bb2d53eb12323d59e18f083626c8d857c88f1c83bc79"
    root_types = dict.fromkeys(audit.ENTRIES[:34], {"pointer"})


if __name__ == "__main__":
    unittest.main()
