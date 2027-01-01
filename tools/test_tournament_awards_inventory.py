"""Identify the tournament prize groups by their callers, methods and source pools."""
from pathlib import Path
import re
import unittest

import tournament_awards_audit as audit
import game_inventory as gi
from adapter_inventory_checks import ProductionChecks


class TournamentAwards(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "tournament_awards"
    verify = staticmethod(audit.require_tournament_awards_index)
    instruction_count = 815
    gaps = 13, 0
    call_counts = 3, 0, 65
    incoming_digest = "49d282bcc78fb218cdd48470a1ec0c557b464fec4e5f3727abf9f1e357d99102"
    outgoing_digest = "b72d8e7dbc9f23ad6ebebae6a70d72d564cc4721626e62dc7cd98a27a768a443"
    root_types = {pc: {"pointer"} for pc in audit.ENTRIES if pc not in {lo for lo, _ in audit.RANGES}}

    def test_group_sources(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        sources = gi.source_pools(self.export)
        refs = {}
        for (name, (lo, hi)), source, slot in zip(audit.MODULES.items(), (-0x49f4, -0x42d4, -0x4190),
                                                 (-0x61ac, -0x5e4c, -0x5d9c), strict=True):
            with self.subTest(name=name):
                self.assertEqual(sources[source], [name + (".CPP" if name.isupper() else ".cpp")])
                self.assertEqual({self.owners[pc] for pc in self.loads(slot) if pc in self.owners}, {lo})
                table = self.export.word(gi.TOC + slot)
                descriptors = [self.export.word(table + offset) for offset in (8, 12)]
                methods = [self.export.word(p) for p in descriptors]
                self.assertEqual(methods, [pc for pc in audit.ENTRIES if lo < pc < hi])
                self.assertEqual({self.owners[pc] for pc in self.loads(source)}, {methods[0]})
                refs.update(zip(descriptors, methods))
        self.assertEqual(self.data_references(), refs)

    def test_initialization(self):
        manager = Path(__file__).resolve().parents[1] / "native/award_manager_lifecycle.cpp"
        setup = manager.read_text().split("void initialize(")[1].split("for (")[0]
        targets = re.findall(r"\{(0x[0-9a-f]+), 0x10436[0-9a-f]+, 0x10436[0-9a-f]+\}", setup)
        # Group 1 also has a current implementation, owned separately.
        self.assertCountEqual([int(pc, 16) for pc in targets], [0x10440620] + [lo for lo, _ in audit.RANGES])


if __name__ == "__main__":
    unittest.main()
