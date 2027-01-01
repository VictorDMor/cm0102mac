"""Team awards between the Swedish and US national calendars."""
import unittest

import game_inventory as gi
import team_award_audit as audit
from adapter_inventory_checks import ProductionChecks


class TeamAward(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "team_award"
    verify = staticmethod(audit.require_team_award_index)
    instruction_count = 1686
    gaps = 29, 5
    root_types = {pc: {"pointer"} for pc in (0x1044a6d0, 0x1044aa30, 0x1044b910)}
    call_counts = 138, 6, 162
    incoming_digest = "f9d62695994e52b5c7603ab85fe82c25f366b2a7739053f398e4145da40c6a12"
    outgoing_digest = "9da377530f85529b6dca55e45b6f7b357d6e3d53267a229694e1bc9a8f92868c"

    def test_team_methods_and_formation(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.export.assembly[0x1044a5c4], "blr")
        self.assertEqual(self.starts[0x1044c0b0], {"call"})
        self.assertEqual(gi.source_pools(self.export)[-0x49fc], ["TEAM_AWARD.CPP"])
        self.assertEqual(self.loads(-0x49fc), {0x1044a758, 0x1044aa50, 0x1044b930})
        self.assertEqual(self.loads(-0x61b4), {0x1044a60c, 0x1044a6f0})
        vtable = self.export.word(gi.TOC - 0x61b4)
        self.assertEqual(vtable, 0x108cf5a0)
        self.assertEqual([self.export.word(self.export.word(vtable + i)) for i in range(8, 24, 4)],
                         [0x1044a6d0, 0x1044aa30, 0x10436060, 0x1044b910])
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        self.assertEqual(self.data_references(), {0x108b9854: 0x1044b910, 0x108b985c: 0x1044aa30,
                                                  0x108b9864: 0x1044a6d0})
        for site, target in (
            (0x1044a608, 0x10435ba0), (0x1044a67c, 0x1044b160), (0x1044a684, 0x1044b220),
            (0x1044a698, 0x1044a730), (0x1044a6fc, 0x10435c00), (0x1044ada4, 0x1044b0e0),
            (0x1044af44, 0x1044b0e0), (0x1044b4e8, 0x10437160), (0x1044b58c, 0x1044b6f0),
            (0x1044b678, 0x104371a0), (0x10446228, 0x1044aca0), (0x10446488, 0x1044aca0),
            (0x10446aa4, 0x1044aca0), (0x10001d70, 0x1044bce0),
        ):
            self.assertEqual(self.export.target[site], target)
        # The formation shown by the screen dispatches eleven placements
        # for each of the same four variations stored at team + 0x2a4.
        self.assertEqual({pc for pc in self.bodies[0x1044bce0][0] if self.export.target.get(pc) == 0x10111310},
                         {first + 20 * i for first in (0x1044bd10, 0x1044bdfc, 0x1044bee4, 0x1044bfc4)
                          for i in range(11)})
        for pc in (0x1044a664, 0x1044b220, 0x1044bcf4):
            self.assertIn("0x2a4(r3)", self.export.assembly[pc])


if __name__ == "__main__":
    unittest.main()
