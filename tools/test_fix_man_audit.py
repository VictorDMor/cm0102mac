"""Pins FIX_MAN.CPP's inventory (tools/fix_man_audit.py) to the private export: the 35 entries, their ends, digests and sizes,
the unreachable words, the unit's TOC slots (every load inside the unit), its pool, the two jump tables, the routed set and the
generator's hooks. The export is required evidence: without it the suite fails ("cannot be certified")."""
from contextlib import closing
from pathlib import Path
import json
import re
import sqlite3
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fix_man_audit as audit
from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / '.local/current/export'
# Digest and size of every routine.
DIGESTS = {
    0x10487ff0: ("19d884b1bc89a78e", 236), 0x104883b0: ("0d3b1f4eec3cd750", 119), 0x10488590: ("1d7f2f17e4bfb8e5", 213),
    0x104888f0: ("d9bed6c59744155e", 447), 0x10488ff0: ("653f61b4ace32ff2", 160), 0x10489280: ("d216f677e58a82af", 219),
    0x10489600: ("d309ad9d7969717d", 102), 0x104897a0: ("9c43ef57397b6e6c", 86), 0x10489900: ("5fa06fb9def09ba8", 452),
    0x1048a020: ("e3b8ee98631e2e56", 70), 0x1048a140: ("843c05b05028ea32", 85), 0x1048a2a0: ("f409f6c6ab8c0535", 99),
    0x1048a430: ("3e91f555125c0a2a", 81), 0x1048a580: ("df9eb7baac79eb04", 233), 0x1048a930: ("09f356f921600a77", 244),
    0x1048ad10: ("8fa4631034800a14", 98), 0x1048aea0: ("d6ba8ffb527eb980", 179), 0x1048b180: ("24b0529c44693520", 213),
    0x1048b4e0: ("0aec56aa7749b69f", 616), 0x1048bea0: ("cb794770f97f20ed", 302), 0x1048c360: ("8be0f8b89d1faa2d", 712),
    0x1048ce90: ("f13b0fbc61338e9d", 356), 0x1048d420: ("0bf6d930ea07da33", 15), 0x1048d460: ("1c381745d731f515", 118),
    0x1048d650: ("198afeeec74bbe0e", 147), 0x1048d8b0: ("6c60c2dd07555cf8", 612), 0x1048e250: ("f2397859ebfacb3d", 9),
    0x1048e280: ("a811285e637a329a", 10), 0x1048e2b0: ("22a39e991ad3cd5d", 108), 0x1048e460: ("41ceed12c52c9914", 75),
    0x1048e590: ("451d57649ccc61d5", 116), 0x1048e760: ("3954fe9bcd214d60", 77), 0x1048e8a0: ("d699abbc9865c6ed", 67),
    0x1048e9b0: ("0ad95b6be587d6cf", 64), 0x1048eab0: ("ae1c68b933d2d75d", 50),
}
# The jump tables of 0x10489900 (TOC -0x47a0, 11 cases) and 0x1048ce90 (TOC -0x47a4, 7 cases).
TABLE_9900 = (0x10489ce4, 0x10489ce4, 0x10489a88, 0x10489ce4, 0x10489c40, 0x10489bfc, 0x10489c40, 0x10489c94, 0x10489c94,
              0x10489ce4, 0x10489c94)
TABLE_CE90 = (0x1048d240, 0x1048d248, 0x1048d250, 0x1048d258, 0x1048d260, 0x1048d230, 0x1048d238)
TOC_LOAD = re.compile(r",(-0x[0-9a-f]+)\(r2\)")


def export_db():
    path = EXPORT / 'instructions.sqlite'
    if not path.is_file():
        raise AssertionError("Private export unavailable: FIX_MAN's inventory cannot be certified")
    return sqlite3.connect(path.resolve().as_uri() + "?mode=ro", uri=True)


def memory():
    metadata = json.loads((EXPORT / "program.json").read_text())
    segments = [(s["address"], (EXPORT / s["file"]).read_bytes()) for s in metadata["segments"]
                if s.get("initialized") and "file" in s and (EXPORT / s["file"]).exists()]

    def read(address, size):
        for start, data in segments:
            if start <= address and address + size <= start + len(data):
                return data[address - start:address - start + size]
        raise AssertionError(f"unmapped {address:x}")
    return read


class Inventory(unittest.TestCase):
    def test_routines(self):
        self.assertEqual(set(DIGESTS), set(audit.ENTRIES))
        with closing(export_db()) as db:
            total = 0
            for (entry, end), (next_entry, _) in zip(audit.ROUTINES, audit.ROUTINES[1:] + ((0x1048eb80, 0),)):
                records = routine_records(db, entry, end)
                total += len(records)
                self.assertEqual([r["address"] for r in records], [a for a in range(entry, end, 4) if a not in audit.UNREACHABLE])
                self.assertTrue(records[-1]["assembly"].startswith("blr"), hex(entry))
                self.assertLessEqual(end, next_entry)
                # Nothing of the export lies between this routine's end and the next entry.
                self.assertIsNone(db.execute("SELECT 1 FROM instructions WHERE address >= ? AND address < ?",
                                             (end, next_entry)).fetchone(), hex(entry))
                self.assertEqual((digest(records), len(records)), DIGESTS[entry], hex(entry))
            self.assertEqual((len(audit.ROUTINES), total), (35, 6790))
            for word in audit.UNREACHABLE:
                self.assertIsNone(db.execute("SELECT 1 FROM instructions WHERE address = ?", (word,)).fetchone(), hex(word))
            # The neighbours: FIFA_RANKINGS' last routine ends at our first entry; the static initialiser follows our last.
            self.assertIsNotNone(db.execute("SELECT 1 FROM instructions WHERE address = ?", (0x10487fe0,)).fetchone())
            self.assertIsNotNone(db.execute("SELECT 1 FROM instructions WHERE address = ?", (0x1048eb80,)).fetchone())

    def test_toc_slots_are_the_units(self):
        with closing(export_db()) as db:
            inside, outside = set(), set()
            for address, assembly in db.execute("SELECT address, json_extract(body, '$.assembly') FROM instructions"):
                match = TOC_LOAD.search(assembly or "")
                if match:
                    (inside if audit.MODULE[0] <= address < audit.MODULE[1] else outside).add(int(match.group(1), 16))
            private = {slot for slot in inside if slot not in outside}
            self.assertEqual(private, set(audit.SLOTS))

    def test_pool_and_tables(self):
        read = memory()
        word = lambda address: struct.unpack(">I", read(address, 4))[0]
        toc = lambda slot: word(audit.TOC + slot)
        self.assertEqual(read(toc(-0x4798) + 0x37, 12), b"FIX_MAN.CPP\0")
        self.assertEqual(read(toc(-0x4798) + 0x56, 16), b"fixtures_%d.tmp\0")
        self.assertEqual(tuple(word(toc(-0x47a0) + 4 * n) for n in range(11)), TABLE_9900)
        self.assertEqual(tuple(word(toc(-0x47a4) + 4 * n) for n in range(7)), TABLE_CE90)

    def test_routed_and_hooks(self):
        self.assertEqual({entry for entry, _, _ in audit.rewritten(drafts=True)}, set(audit.FIX_MAN_HOOKED))
        self.assertLessEqual(audit.REQUIRED, {entry for entry, _, _ in audit.rewritten()})
        with closing(export_db()) as db:
            audit.require_fix_man_index(db)
        for entry, _, expected in audit.rewritten(drafts=True):
            self.assertEqual(expected, DIGESTS[entry][0], hex(entry))
        if audit.FIX_MAN_HOOKED:
            entry = audit.FIX_MAN_HOOKED[0]
            page, hook = entry >> 12, audit.fix_man_hook(entry)
            audit.require_fix_man_hooks(page, [{"address": entry}], f"i_{entry:x}: {hook} s.step(0x{entry:x}); i_{entry + 4:x}:")
            with self.assertRaises(ValueError):
                audit.require_fix_man_hooks(page, [{"address": entry}], f"i_{entry:x}: s.step(0x{entry:x}); i_{entry + 4:x}:")
        unhooked = next(entry for entry in audit.ENTRIES if entry not in audit.FIX_MAN_HOOKED) \
            if len(audit.FIX_MAN_HOOKED) < len(audit.ENTRIES) else None
        if unhooked:
            with self.assertRaises(ValueError):
                audit.require_fix_man_hooks(unhooked >> 12, [{"address": unhooked}],
                                            f"i_{unhooked:x}: s.step(0x{unhooked:x}); " + audit.fix_man_hook(unhooked)
                                            + f" i_{unhooked + 4:x}:")


if __name__ == "__main__":
    unittest.main()
