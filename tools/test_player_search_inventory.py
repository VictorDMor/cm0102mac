"""Check the search callbacks, their owners and the opposition report table."""
import unittest

import game_inventory as gi
import player_search_audit as audit
from adapter_inventory_checks import ProductionChecks


METHODS = (
    0x102fe010, 0x102fdf80, 0x102fdef0, 0x102fde60, 0x102ffcb0, 0x102fdcf0,
    0x102fdcc0, 0x102fdc90, 0x102eb930, 0x102eb8f0, 0x102eb8b0, 0x102eb700,
)


class PlayerSearch(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "player_search"
    verify = staticmethod(audit.require_player_search_index)
    instruction_count = 22318
    gaps = 89, 9
    call_counts = 175, 82, 1762
    incoming_digest = "6ac522946c7023d1379bcb1e2a542d7faab7fed77c841f886ae6d1bd32e1b78b"
    outgoing_digest = "e72a9e0b78fd1562d63bc728577f202b542cfe241adb894faa8f220ae79ec390"
    root_types = {pc: {"pointer"} for pc in METHODS}
    root_types[0x102eb8f0] = {"call", "pointer"}

    def test_source_bounds(self):
        self.assertEqual(gi.source_pools(self.export)[-0x5078], ["PLAYER_SEARCH.CPP"])
        owners = {self.owners[pc] for pc in self.loads(-0x5078) if pc in self.owners}
        self.assertEqual(len(owners), 35)
        self.assertLessEqual(owners, set(audit.ENTRIES[4:]))
        self.assertEqual(set(audit.ENTRIES[:4]), set(METHODS[-4:]))
        self.assertEqual(audit.MODULES, {"PLAYER_SEARCH": (audit.ENTRIES[4], 0x10301540)})

    def test_descriptors_and_report_table(self):
        word = self.export.word
        self.assertEqual(self.vectors & self.addresses, set(METHODS))
        refs = self.data_references()
        for i, target in enumerate(METHODS):
            slot = 0x108b8dc4 + 8 * i
            self.assertEqual(refs.pop(slot), target)
            self.assertEqual(word(slot + 4), gi.TOC)
        cases = [0x1030037c, 0x103002ec, 0x103003dc, 0x1030029c, 0x1030020c, 0x1030017c, 0x10300128]
        self.assertEqual({k: list(v) for k, v in self.tables.items()}, {0x10300124: cases})
        self.assertEqual(self.owners[0x10300124], 0x102ffd00)
        self.assertIn(0x10300114, self.loads(-0x5094))
        base = word(gi.TOC - 0x5094)
        self.assertEqual(refs, {base + 4 * i: target for i, target in enumerate(cases)})


if __name__ == "__main__":
    unittest.main()
