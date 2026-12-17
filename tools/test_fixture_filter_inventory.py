"""Independent bounds and callers for the three competition tests."""
import unittest

import fixture_filter_audit as audit
from adapter_inventory_checks import ProductionChecks
from check_adapter_calls import calls


class FixtureFilterInventory(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "fixture_filter"
    verify = staticmethod(audit.require_fixture_filter_index)
    instruction_count = 66
    gaps = 6, 0
    call_counts = 123, 0, 0
    incoming_digest = "27f9e56a540af95a2336c7ab8734a8e6bdf4b95ce8d71380f016d5315e82d2c6"
    outgoing_digest = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"

    def test_only_direct_callers(self):
        self.assertFalse(self.tables)
        self.assertFalse(self.vectors & self.addresses)
        self.assertFalse({pc for pc, word in self.data_references().items() if not word & 3})
        self.assertEqual([sum(t == entry for t in self.export.target.values()) for entry in audit.ENTRIES],
                         [93, 1, 29])
        self.assertEqual(self.export.target[0x104ab988], 0x104aba30)

    def test_do_not_route_the_gaps(self):
        class Sites:
            def execute(self, query, parameters):
                return [(1, 0x10494d20), (2, 0x104ab920), (3, 0x104aba90), (4, 0x104abf40),
                        (5, 0x104abf44)]

        sites = calls(Sites(), audit)
        self.assertEqual(next(sites), (1, 0x10494d20))
        self.assertEqual(next(sites), (4, 0x104abf40))
        with self.assertRaisesRegex(ValueError, "interior 0x104abf44"):
            next(sites)


if __name__ == "__main__":
    unittest.main()
