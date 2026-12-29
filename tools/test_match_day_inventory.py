"""Check the match-day boundary, callbacks, callers and full original bodies."""
import unittest

import game_inventory as gi
import match_day_audit as audit
from adapter_inventory_checks import ProductionChecks


class MatchDay(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "match_day"
    verify = staticmethod(audit.require_match_day_index)
    instruction_count = 6496
    gaps = 32, 16
    call_counts = 52, 27, 394
    incoming_digest = "43805746a3b8229e3f432da992a7ec4ef6e887dc153b3c625a23ad66a3f376fa"
    outgoing_digest = "a560eecc9de2e5052bc2e0d97d8a2717edd1939e844229a542175c2f71da876b"
    root_types = {0x101ce280: {"pointer"}}

    def test_boundary_and_descriptor(self):
        self.assertEqual(gi.source_pools(self.export)[-0x52f0], ["MATCH_DAY.CPP"])
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, {0x101ce280})
        for slot, entry, user in ((-0x5358, 0x101ca6e0, 0x101c9e90),
                                  (-0x5314, 0x101caac0, 0x101c5fdc),
                                  (-0x5328, 0x101cb020, 0x101c7ce8),
                                  (-0x52f4, 0x101ce280, 0x101cb080)):
            vector = self.export.word(gi.TOC + slot)
            self.assertEqual(self.export.word(vector), entry)
            self.assertEqual(self.export.word(vector+4), gi.TOC)
            self.assertEqual(self.loads(slot), {user})
        self.assertEqual(self.export.assembly[0x101cb050], "blr")
        self.assertIn(0x101d16a0, self.starts)
        self.assertEqual(set(audit.Production.ENTRIES) | set(audit.Production.SHARED), set(audit.ENTRIES))


if __name__ == "__main__":
    unittest.main()
