"""The award manager owns two year histories with the same lifetime."""
import unittest

import game_inventory as gi
import year_ratings_audit as audit
from adapter_inventory_checks import ProductionChecks


class YearRatings(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "year_ratings"
    verify = staticmethod(audit.require_year_ratings_index)
    instruction_count = 660
    gaps = 6, 2
    call_counts = 15, 3, 35
    incoming_digest = "b05d0369065ed0ae03eed39811258f36a5125d457683ce0d5d5a4e2364b17fe2"
    outgoing_digest = "12d773e2a7c5159b6a1c100a9597e7659ab875fdf59bb0e539b84be23b9785d7"

    def test_history_lifetime_and_boundaries(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.data_references())
        self.assertFalse(self.vectors & self.addresses)
        self.assertEqual(gi.source_pools(self.export)[-0x49c4], ["YEAR_RATINGS.CPP"])
        self.assertEqual(self.loads(-0x49c4), {0x1044e2f0, 0x1044e4a0, 0x1044e6d0})
        self.assertEqual(self.export.assembly[0x1044e210], "blr")
        self.assertEqual(self.starts[0x1044e210], {"pointer"})
        self.assertEqual(self.starts[0x1044ec90], {"call"})
        # One pair in the manager constructor, a second pair at load.
        for entry, callers in (
            (0x1044e220, (0x1043628c, 0x104362ac, 0x10436f08, 0x10436f28)),
            (0x1044e270, (0x10436378, 0x1043638c)),
            (0x1044e2d0, (0x1044e254,)),
            (0x1044e480, (0x104370a4, 0x104370b8)),
            (0x1044e5a0, (0x104364a0, 0x104364bc)),
            (0x1044e6c0, (0x1044e67c,)),
            (0x1044ec10, (0x10436578, 0x1043658c)),
            (0x1044ec40, (0x1044ec2c,)),
        ):
            self.assertEqual({self.export.target[site] for site in callers}, {entry})
        self.assertEqual(self.export.target[0x1044e65c], 0x10781320)
        self.assertEqual({self.export.target[pc] for pc in self.owners if pc in self.export.target
                          and self.export.target[pc] not in self.owners},
                         {0x10739890, 0x10747a80, 0x10747cc0, 0x10768810, 0x10769b60, 0x107735a0,
                          0x10775130, 0x10775170, 0x107751b0, 0x1077b720, 0x10781320})


if __name__ == "__main__":
    unittest.main()
