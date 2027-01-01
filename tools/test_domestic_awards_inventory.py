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
    instruction_count = 19899
    gaps = 261, 0
    call_counts = 29, 0, 1755
    incoming_digest = "33f9f11ce6c01b294286491355eeb7e8d7cd9d8e4126f941b7ef768c4caea6e4"
    outgoing_digest = "0f4ebcf14cf3e7b6382395c92f8449bb579b7d4aaf1c4862e92b5d56c83cd559"
    root_types = {pc: {"pointer"} for pc in audit.ENTRIES if pc not in {lo for lo, _ in audit.RANGES}}

    def test_country_groups(self):
        self.assertFalse(self.tables)
        self.assertEqual(self.vectors & self.addresses, set(self.root_types))
        manager = Path(__file__).resolve().parents[1] / "native/award_manager_lifecycle.cpp"
        national = manager.read_text().split("array national_groups{")[1].split("};")[0]
        targets = re.findall(r"\{(0x[0-9a-f]+), 0x10436[0-9a-f]+, 0x10436[0-9a-f]+\}", national)
        self.assertCountEqual([int(pc, 16) for pc in targets], [lo for lo, _ in audit.RANGES])

        sources = gi.source_pools(self.export)
        filename_slots = (-0x4a8c, -0x4a60, -0x4a5c, -0x4a58, -0x4a54, -0x4a50, -0x4a4c, -0x4a48,
                          -0x4a40, -0x4a3c, -0x4a14, -0x4a10, -0x4a0c, -0x4a08, -0x4a04, -0x49f8,
                          -0x41b0, -0x41ac, -0x41a8, -0x41a4, -0x41a0, -0x419c, -0x4198, -0x4194,
                          -0x418c, -0x4188, -0x4184, -0x4180, -0x417c)
        table_slots = (-0x620c, -0x61fc, -0x61f8, -0x61f4, -0x61f0, -0x61ec, -0x61e8, -0x61e4,
                       -0x61dc, -0x61d8, -0x61c8, -0x61c4, -0x61c0, -0x61bc, -0x61b8, -0x61b0,
                       -0x5dbc, -0x5db8, -0x5db4, -0x5db0, -0x5dac, -0x5da8, -0x5da4, -0x5da0,
                       -0x5d98, -0x5d94, -0x5d90, -0x5d8c, -0x5d88)
        refs = {}
        for (name, (lo, hi)), source, slot in zip(audit.MODULES.items(), filename_slots, table_slots, strict=True):
            with self.subTest(name=name):
                self.assertEqual(sources[source], [name + (".CPP" if name.isupper() else ".cpp")])
                self.assertEqual({self.owners[pc] for pc in self.loads(slot) if pc in self.owners}, {lo})
                table = self.export.word(gi.TOC + slot)
                descriptors = [self.export.word(table + offset) for offset in range(8, 28, 4)]
                methods = [self.export.word(p) for p in descriptors]
                own = {pc for pc in audit.ENTRIES if lo < pc < hi}
                self.assertEqual(own, {pc for pc in methods if lo < pc < hi})
                self.assertEqual(methods[0], min(own))
                self.assertIn(methods[1], own)
                self.assertLessEqual(set(methods) - own, {0x10444550, 0x10435b90, 0x10000700})
                # Only constructors that allocate their own ratings need the
                # original diagnostic string for an allocation failure.
                allocates = any(self.export.target.get(pc) == 0x10773520 for pc in self.bodies[lo][0])
                expected = {lo, methods[0]} if allocates else {methods[0]}
                self.assertEqual({self.owners[pc] for pc in self.loads(source)}, expected)
                refs.update((p, pc) for p, pc in zip(descriptors, methods) if pc in own)
        self.assertEqual(set(refs.values()), set(self.root_types))
        # This data word happens to name the last return in Italy. The
        # following word isn't the game TOC, so it isn't a transition vector.
        self.assertEqual(self.export.word(0x108ebbc0), 0x1716d9a8)
        self.assertEqual(self.data_references(), {**refs, 0x108ebbbc: 0x10442290})


if __name__ == "__main__":
    unittest.main()
