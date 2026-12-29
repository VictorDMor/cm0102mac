"""Bound the host calendar between the FRIENDLY virtuals and LEAGUE."""
import unittest

import game_inventory as gi
import host_country_audit as audit
from adapter_inventory_checks import ProductionChecks


class HostCountryInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "host_country"
    verify = staticmethod(audit.require_host_country_index)
    instruction_count = 2709
    gaps = 17, 10
    call_counts = 48, 13, 98
    root_types = {0x1049e4c0: {"pointer", "call"}}
    padding_after_returns = {0x1049d2b4, 0x1049d304, 0x1049d404}
    incoming_digest = "8b6ead02e0f1fe8ff61f987e26c466df94b8f7ac5f37587d76eff7bae794c044"
    outgoing_digest = "2dcf5a84d5efa228c4a5dbc722e7be630f4f62bed05985d1fd558ab47007e283"

    def test_boundary(self):
        word = self.export.word
        # Three neighboring null returns belong to the preceding vtable.
        self.assertEqual(word(gi.TOC - 0x6168), 0x108d78d4)
        for slot, entry in ((0x108d78ec, 0x1049ba00), (0x108d7960, 0x1049ba10),
                            (0x108d795c, 0x1049ba20)):
            self.assertEqual(word(word(slot)), entry)
            self.assertEqual(self.export.assembly[entry + 4], "blr")
        self.assertIn(0x1049e4f0, self.starts)
        self.assertEqual(gi.source_pools(self.export)[-0x4738], ["HOST_COUNTRY.CPP"])
        self.assertEqual(self.loads(-0x4738), {0x1049ba40, 0x1049bcb0, 0x1049d85c, 0x1049dbe4,
                                              0x1049e1f8, 0x1049e3d8})
        self.assertEqual(self.loads(-0x473c), {0x1049cc4c, 0x1049d824, 0x1049dbb8})
        self.assertFalse(self.tables)

    def test_sort_and_search(self):
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        self.assertEqual(self.data_references(), {0x108b9b8c: 0x1049e4c0})
        self.assertEqual(self.export.word(gi.TOC - 0x6164), 0x108b9b8c)
        self.assertEqual(self.export.word(0x108b9b90), gi.TOC)
        self.assertEqual(self.loads(-0x6164), {0x1049d43c, 0x1049d7d0})


if __name__ == "__main__":
    unittest.main()
