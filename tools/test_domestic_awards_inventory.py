"""Identify the domestic prize groups by their callers, methods and source pools."""
from pathlib import Path
import re
import unittest

import domestic_awards_audit as audit
import game_inventory as gi
from adapter_inventory_checks import ProductionChecks


class DomesticAwards(ProductionChecks, unittest.TestCase):
    audit = audit
    adapter = "domestic_awards"
    verify = staticmethod(audit.require_domestic_awards_index)
    instruction_count = 12496
    gaps = 140, 0
    call_counts = 16, 0, 1103
    incoming_digest = "3b27d12e8afbf4b006e1c6d30ab1c9628e4b7c3a9b2ffd55f8e41cef54a0b718"
    outgoing_digest = "a4b6cdb4e7fb11aebcc245503832173a16c4fb96c2bdf8a977acdb908d7c199c"
    root_types = {pc: {"pointer"} for pc in audit.ENTRIES if pc not in {lo for lo, _ in audit.RANGES}}

    def test_country_groups(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        manager = Path(__file__).resolve().parents[1] / "native/award_manager_lifecycle.cpp"
        targets = [int(pc, 16) for pc in re.findall(r"NationalGroup\{[^,]+, \{(0x[0-9a-f]+),", manager.read_text())]
        self.assertEqual([pc for pc in targets if pc in self.addresses], [lo for lo, _ in audit.RANGES])

        sources = gi.source_pools(self.export)
        filename_slots = (-0x4a8c, -0x4a60, -0x4a5c, -0x4a58, -0x4a54, -0x4a50, -0x4a4c, -0x4a48,
                          -0x4a40, -0x4a3c, -0x4a14, -0x4a10, -0x4a0c, -0x4a08, -0x4a04, -0x49f8)
        table_slots = (-0x620c, -0x61fc, -0x61f8, -0x61f4, -0x61f0, -0x61ec, -0x61e8, -0x61e4,
                       -0x61dc, -0x61d8, -0x61c8, -0x61c4, -0x61c0, -0x61bc, -0x61b8, -0x61b0)
        refs = {}
        for (name, (lo, hi)), source, slot in zip(audit.MODULES.items(), filename_slots, table_slots, strict=True):
            with self.subTest(name=name):
                self.assertEqual(sources[source], [name + ".CPP"])
                self.assertEqual({self.owners[pc] for pc in self.loads(slot) if pc in self.owners}, {lo})
                table = self.export.word(gi.TOC + slot)
                descriptors = [self.export.word(table + offset) for offset in range(8, 28, 4)]
                methods = [self.export.word(p) for p in descriptors]
                own = {pc for pc in audit.ENTRIES if lo < pc < hi}
                self.assertEqual(own, {pc for pc in methods if lo < pc < hi})
                self.assertEqual(methods[0], min(own))
                self.assertIn(methods[1], own)
                self.assertLessEqual(set(methods) - own, {0x10444550, 0x10435b90, 0x10000700})
                expected = {lo, methods[0]} if methods[3] != 0x10435b90 else {methods[0]}
                self.assertEqual({self.owners[pc] for pc in self.loads(source)}, expected)
                refs.update((p, pc) for p, pc in zip(descriptors, methods) if pc in own)
        self.assertEqual(set(refs.values()), set(self.root_types))
        # This data word happens to name the last return in Italy. The
        # following word isn't the game TOC, so it isn't a transition vector.
        self.assertEqual(self.export.word(0x108ebbc0), 0x1716d9a8)
        self.assertEqual(self.data_references(), {**refs, 0x108ebbbc: 0x10442290})


if __name__ == "__main__":
    unittest.main()
