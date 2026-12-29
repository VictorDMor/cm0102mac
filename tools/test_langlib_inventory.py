"""Verify the langlib boundaries and original callers."""
import unittest

import game_inventory as gi
import langlib_audit as audit
import langlib_forms as forms
import replay_sweep
from adapter_inventory_checks import ProductionChecks


class Langlib(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "langlib"
    verify = staticmethod(audit.require_langlib_index)
    instruction_count = 16456
    gaps = 8, 0
    call_counts = 32, 17, 2619
    incoming_digest = "0f44685f54f7f59dc534cdc1214e296a619e97614784e9a8b0eee86a09faaf64"
    outgoing_digest = "ef48643adcdc90eb28dc3e71db1d6e2bb26ba4b6d1cae4a6890220071b32306b"

    root_types = {0x10738840: {"pointer"}}

    def test_form_data_rejects_missing_markers_and_copies(self):
        for lo, hi, rows, copies in forms.GROUPS:
            ops = {pc: self.export.assembly[pc] for pc in range(lo, hi, 4)}
            self.assertEqual(len(forms.dictionary(ops, lo, hi, rows, copies)), rows)
            for pc in (lo + 4, lo + 8, next(pc for pc in ops if ops[pc] == "bl 0x1077dbf0")):
                with self.subTest(site=hex(pc)), self.assertRaises(ValueError):
                    forms.dictionary({**ops, pc: "nop"}, lo, hi, rows, copies)

    def test_catalogue_and_boundaries(self):
        self.assertEqual(len(self.tables), 47)
        self.assertEqual(self.vectors & self.addresses, {0x10738840})
        self.assertEqual(self.export.word(gi.TOC - 0x3ea4), 0x108bd5d4)
        self.assertEqual(self.export.word(0x108bd5d4), 0x10738840)
        self.assertEqual(self.export.word(0x108bd5d8), gi.TOC)
        self.assertEqual(self.export.assembly[0x10726bdc], "blr")
        self.assertIn(0x10738b20, self.starts)
        self.assertEqual(gi.source_pools(self.export)[-0x3e98], ["LANGLIB.CPP"])
        other = {0x10726cc0, 0x10726d10, 0x10726da0, 0x10726e90,
                 0x10727860, 0x10727880, 0x10727890, 0x10728400}
        name, entries = replay_sweep.counted_adapter("CM_AOT_LANGLIB_ORIGINAL")
        self.assertEqual(name, "langlib")
        self.assertEqual(entries, set(audit.ENTRIES) | other)
        lo, hi = audit.MODULES["LANGLIB"]
        self.assertIn((lo, hi, "LANGLIB.CPP"), gi.audited_modules())
        self.assertEqual({pc for pc in self.starts if lo <= pc < hi}, set(audit.ENTRIES) | other)


if __name__ == "__main__":
    unittest.main()
