"""The award manager owns two year histories with the same lifetime."""
import unittest

import game_inventory as gi
import year_ratings_audit as audit
from adapter_inventory_checks import ProductionChecks


class YearRatings(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "year_ratings"
    verify = staticmethod(audit.require_year_ratings_index)
    instruction_count = 1817
    gaps = 14, 5
    callbacks = (0x1044f2b0, 0x1044f4d0, 0x1044f6f0, 0x1044f970, 0x1044fba0, 0x1044fc80)
    root_types = {entry: {"pointer"} for entry in callbacks}
    call_counts = 17, 3, 49
    incoming_digest = "fe958b96c2e5c4e64171fce02770e2bd8283152789bb3e4d3feee5a074c97566"
    outgoing_digest = "dde314dd0908d311713273dd48af5c2577f5a9f5fe9a1d9c649b2ad8c63dc812"

    def test_history_lifetime_and_boundaries(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, set(self.callbacks))
        self.assertEqual(self.data_references(), {0x108b98e4 - 8*i: pc for i, pc in enumerate(self.callbacks)})
        self.assertEqual(self.export.word(0x108b98b4), 0x1044cbe0)
        self.assertEqual(self.export.word(0x108b98ec), 0x10453370)
        for i, entry in enumerate(self.callbacks):
            offset = -0x49c8 - 4*i
            self.assertEqual(self.export.word(self.export.word(gi.TOC + offset)), entry)
            sites = (0x1044ed0c, 0x1044f008) if i == 0 else (0x1044ed10 + 32*i, 0x1044f00c + 32*i)
            self.assertEqual(self.loads(offset), set(sites))
            for site in sites:
                self.assertEqual(self.export.target[site + 4], 0x10768300)
        self.assertEqual(gi.source_pools(self.export)[-0x49c4], ["YEAR_RATINGS.CPP"])
        self.assertEqual(self.loads(-0x49c4), {0x1044e2f0, 0x1044e4a0, 0x1044e6d0})
        self.assertEqual(self.export.assembly[0x1044e210], "blr")
        self.assertEqual(self.starts[0x1044e210], {"pointer"})
        self.assertEqual(self.starts[0x1044fed0], {"call"})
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
            (0x1044ec90, (0x104446cc,)),
            (0x1044efb0, (0x10444ad8,)),
        ):
            self.assertEqual({self.export.target[site] for site in callers}, {entry})
        self.assertEqual(self.export.target[0x1044e65c], 0x10781320)
        self.assertEqual({self.export.target[pc] for pc in self.owners if pc in self.export.target
                          and self.export.target[pc] not in self.owners},
                         {0x100db1b0, 0x10738e00, 0x10739890, 0x10747a80, 0x10747cc0, 0x10768300,
                          0x10768810, 0x10769b60, 0x107735a0, 0x10775130, 0x10775170, 0x107751b0,
                          0x1077b720, 0x10781320})


if __name__ == "__main__":
    unittest.main()
