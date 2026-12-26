"""Independent inventory and descriptor checks for match officials."""
import unittest

from adapter_inventory_checks import ProductionChecks
import game_inventory as gi
import officials_manager_audit as audit
import player_regen_audit


class OfficialsManagerInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "officials_manager"
    verify = staticmethod(audit.require_officials_manager_index)
    instruction_count = 5145
    gaps = 24, 7
    root_types = {pc: {"pointer"} for pc in (0x102d58f0, 0x102d5970, 0x102d59e0)}
    call_counts = 118, 20, 193
    incoming_digest = "fd8f6f1286bbfc675d563e3cef4cb7187c8f17c85ba236694c642e6a7e9d2c6c"
    outgoing_digest = "383498cb20b4b5fec634f6d4b18bb8d22004d43e39b24fc50ea9fe84a6b56182"

    def test_source_and_neighbours(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.export.assembly[0x102d0a4c], "blr")
        self.assertEqual(self.export.assembly[0x102d5b20], "blr")
        self.assertEqual(gi.source_pools(self.export)[-0x50cc], ["OFFICIALS_MANAGER.CPP"])
        self.assertEqual(self.loads(-0x50cc),
                         {0x102d0a6c, 0x102d0e70, 0x102d11f0, 0x102d1638, 0x102d1e5c, 0x102d5a6c})
        # The source file of the adjacent loader remains unknown. Its
        # separate literal block and private callees do not enter this unit.
        loader = [row for row in player_regen_audit.AMBIGUOUS_NEIGHBOURS if row[0] < 0x102d8230]
        self.assertEqual((loader[0][0], loader[-1][1], len(loader)), (audit.MODULE[1], 0x102d8224, 7))
        private = range(loader[0][0], loader[-1][1])
        loads = self.loads(-0x50c0)
        self.assertEqual(len(loads), 4)
        self.assertTrue(all(pc in private for pc in loads))
        self.assertFalse(any((pc in self.owners and target in private) or
                             (target in self.owners and pc in private)
                             for pc, target in self.export.target.items()))

    def test_sort_descriptors(self):
        descriptors = {
            -0x50dc: (0x108b8d9c, 0x102d5970, 0x102d2390),
            -0x50d8: (0x108b8da4, 0x102d58f0, 0x102d1608),
            -0x50d4: (0x108b8dac, 0x102d59e0, 0x102d1654),
        }
        self.assertEqual(self.data_references(), {at: entry for at, entry, _ in descriptors.values()})
        self.assertEqual(self.vectors & self.owners.keys(), set(self.root_types))
        for slot, (at, entry, pc) in descriptors.items():
            self.assertEqual(self.loads(slot), {pc})
            self.assertEqual(self.export.word(gi.TOC + slot), at)
            self.assertEqual(self.export.word(at), entry)
            self.assertEqual(self.export.word(at + 4), gi.TOC)
        self.assertEqual({pc for pc, target in self.export.target.items()
                          if pc in self.owners and target == 0x10768300},
                         {0x102d1658, 0x102d1d1c, 0x102d2398})


if __name__ == "__main__":
    unittest.main()
