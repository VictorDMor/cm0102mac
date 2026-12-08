"""Pins COMP_STATS.CPP's inventory (tools/comp_stats_audit.py) to the private export: the 68 entries, their ends, digests and
sizes, the alignment words, the unit's TOC slots (every load inside the unit), its pool and constants, the two statistic
jump tables, the routed set and the generator's hooks. The export is required evidence: without it the suite fails ("cannot
be certified")."""
from contextlib import closing
from pathlib import Path
import json
import re
import sqlite3
import struct
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import comp_stats_audit as audit
from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parent.parent
EXPORT = ROOT / '.local/current/export'
# Digests and sizes of the routed routines (blocks 1, 2a and 3a); the others are pinned by count and total.
ROUTED = {
    0x10457d00: ("2b2d3c34b1dee530", 47), 0x10457dc0: ("d098a7f5634b8b1b", 301), 0x10458280: ("e5bcaa8a2be77340", 47),
    0x10458340: ("2591ac93846608f1", 561), 0x10459b50: ("bd8ab613601cb41c", 85), 0x10459cb0: ("9db1967a86f428d9", 64),
    0x10460e70: ("83e7e32e436310e1", 56), 0x10460f50: ("cc6aeb160bc19213", 269), 0x10461530: ("b8434a2a32da3c16", 42),
    0x104615e0: ("0556ee57d2d7288b", 66),
    0x1045a7f0: ("d31f575a32d78714", 44),
    0x10457490: ("4fe22b1685157ee2", 44),
    0x104571f0: ("b87304a92a964fba", 114),
    0x10460b60: ("a9b58b1fb8ba1ec8", 96),
    0x10460ce0: ("7f264b8eb471c0c2", 97),
    0x10457540: ("7608adcbf16db948", 174),
    0x10461390: ("b039a534f83b1386", 101),
    0x10456290: ("f8b5b7155a26c664", 131),
    0x104573c0: ("87b31cc8ae6fa553", 52),
    0x10461800: ("25c009173320eb23", 518),
    0x10462020: ("605449f0dc1c6f59", 531),
    0x104533a0: ("735e62bb5101b6cc", 199),
    0x104536c0: ("8fc17e1fc8aab110", 58),
    0x104564a0: ("8345ea31545e32a0", 171),
    0x10456f10: ("3d99058e30be9f16", 5),
    0x10456ef0: ("3bf95da7c8208f72", 7),
    0x10456ed0: ("da57aaecf2f9c254", 7),
    0x10456eb0: ("f2e550c7830eb6ef", 7),
    0x10456e80: ("a72155a897b65fa8", 9),
    0x10456e10: ("4860785736e8d40a", 27),
    0x10456da0: ("09c95d73805d27e7", 27),
    0x10456d80: ("a2445d122d2731dd", 7),
    0x10456d10: ("2c4dcf1eb9079633", 25),
    0x10456ca0: ("cce584091ddbb40a", 25),
    0x10456c50: ("31f4b73e1e16ea5c", 17),
    0x10456c00: ("8245ef971a3698d2", 17),
    0x10456bb0: ("b121803a705bd4dd", 17),
    0x10456b60: ("af70e7ebff7c620f", 17),
    0x10456b00: ("90da6593e81f4ed4", 21),
    0x10456a50: ("db4341c7b9485e86", 41),
    0x104569f0: ("343c3bebc50b5c15", 21),
    0x10456990: ("4f7d90c5a63d021f", 23),
    0x10456930: ("517620c5f1591f6d", 21),
    0x104568d0: ("dca5f8e41bdde25e", 23),
    0x10456810: ("44c5640d578b5608", 45),
    0x10456750: ("811c45e75f3e9e0e", 45),
    0x10456f30: ("303770b378afbee9", 176),
    0x104616f0: ("b3c5679ee4154fc0", 65),
    0x10462a30: ("18546723c157d74c", 4),
    0x1045ec10: ("3ee7e0ddfe19d3a7", 239), 0x1045efd0: ("bb77caf1ef08c9b6", 433), 0x1045f6a0: ("17f8bf228af0aefb", 740),
    0x10460230: ("c936859bfceb4234", 586), 0x104537b0: ("07079e62dc7ebacd", 2742),
    0x10459db0: ("270a1dcf7fc0179d", 171), 0x1045a060: ("d32ac0fd75d504ea", 15), 0x1045a0a0: ("da571f92c8d43a9e", 198),
    0x10462a40: ("a393fc6cb1ff03d5", 78), 0x10462870: ("794e83cc91b1bb66", 109), 0x1045c9e0: ("9d5b7f0a1e191869", 2187),
    0x10457800: ("ad348a3253bf96a7", 158), 0x10457a80: ("f8766f3d803d05d2", 158), 0x10458c10: ("5c6bc5435440f3e2", 372),
    0x104591e0: ("6dcc082706ee85c6", 604), 0x1045a3c0: ("47acc2bba8b6f74b", 82), 0x1045a510: ("fb7c06de2517e20a", 183),
    0x1045a8a0: ("6cf740f41f8ef92a", 73), 0x1045a9d0: ("a44492a55b64cbec", 2049),
}
# The jump tables of the club statistic (TOC -0x499c, 20 kinds) and the player statistic (TOC -0x49a0, 19 kinds).
CLUB_KINDS = (0x10458200, 0x10457e6c, 0x10457e90, 0x10457ee4, 0x10457f40, 0x10457f9c, 0x10457ff8, 0x10458020, 0x10458048,
              0x10458070, 0x10458098, 0x104580bc, 0x104580e0, 0x10458104, 0x10458128, 0x1045814c, 0x10458170, 0x10458194,
              0x104581b8, 0x104581dc)
PLAYER_KINDS = (0x10458b98, 0x104583ec, 0x10458410, 0x10458434, 0x10458458, 0x1045847c, 0x104584a0, 0x104584c4, 0x104584e8,
                0x1045850c, 0x10458530, 0x10458554, 0x10458578, 0x104586a4, 0x104587e0, 0x104588f0, 0x10458a00, 0x1045859c,
                0x10458b4c)
TOC_LOAD = re.compile(r",(-0x[0-9a-f]+)\(r2\)")


def export_db():
    path = EXPORT / 'instructions.sqlite'
    if not path.is_file():
        raise AssertionError("Private export unavailable: COMP_STATS's inventory cannot be certified")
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
        with closing(export_db()) as db:
            total = 0
            for (entry, end), (next_entry, _) in zip(audit.ROUTINES, audit.ROUTINES[1:] + ((audit.MODULE[1] + 8, 0),)):
                records = routine_records(db, entry, end)
                total += len(records)
                self.assertEqual([r["address"] for r in records], [a for a in range(entry, end, 4) if a not in audit.UNREACHABLE])
                self.assertTrue(records[-1]["assembly"].startswith("blr"), hex(entry))
                self.assertLessEqual(end, next_entry)
                if entry in ROUTED:
                    self.assertEqual((digest(records), len(records)), ROUTED[entry], hex(entry))
            self.assertEqual((len(audit.ROUTINES), total), (68, 15744))
            for word in audit.UNREACHABLE:
                body = json.loads(db.execute("SELECT body FROM instructions WHERE address = ?", (word,)).fetchone()[0]) \
                    if db.execute("SELECT 1 FROM instructions WHERE address = ?", (word,)).fetchone() else None
                self.assertIsNone(body, hex(word))

    def test_toc_slots_are_the_units(self):
        with closing(export_db()) as db:
            inside, outside = set(), set()
            for address, assembly in db.execute("SELECT address, json_extract(body, '$.assembly') FROM instructions"):
                match = TOC_LOAD.search(assembly or "")
                if match:
                    (inside if audit.MODULE[0] <= address < audit.MODULE[1] else outside).add(int(match.group(1), 16))
            private = {slot for slot in inside if slot not in outside}
            self.assertEqual(private, set(audit.SLOTS))

    def test_pool_constants_and_tables(self):
        read = memory()
        word = lambda address: struct.unpack(">I", read(address, 4))[0]
        toc = lambda slot: word(audit.TOC + slot)
        self.assertEqual(read(toc(-0x4984) + 0x22, 15), b"COMP_STATS.CPP\0")
        singles = struct.unpack(">4f", read(toc(-0x4988), 16))
        self.assertEqual(singles, (-1.0, 0.0, 35.0, 100.0))
        self.assertEqual(struct.unpack(">d", read(toc(-0x498c) + 0x20, 8))[0], 0.5)
        self.assertEqual(tuple(word(toc(-0x499c) + 4 * n) for n in range(20)), CLUB_KINDS)
        self.assertEqual(tuple(word(toc(-0x49a0) + 4 * n) for n in range(19)), PLAYER_KINDS)
        # The comparators' descriptors name the two comparators.
        self.assertEqual(word(toc(-0x6194)), 0x10460e70)
        self.assertEqual(word(toc(-0x6198)), 0x10460f50)
        self.assertEqual(word(toc(-0x4990)), 0x10462a30)

    def test_routed_and_hooks(self):
        self.assertEqual(set(audit.COMP_STATS_HOOKED), set(ROUTED))
        self.assertEqual({entry for entry, _, _ in audit.rewritten()}, set(ROUTED))
        with closing(export_db()) as db:
            audit.require_comp_stats_index(db)
        hook = audit.comp_stats_hook(0x10459b50)
        audit.require_comp_stats_hooks(0x10459, [{"address": 0x10459b50}], f"i_10459b50: {hook} s.step(0x10459b50); i_10459b54:")
        with self.assertRaises(ValueError):
            audit.require_comp_stats_hooks(0x10459, [{"address": 0x10459b50}], "i_10459b50: s.step(0x10459b50); i_10459b54:")
        with self.assertRaises(ValueError):
            audit.require_comp_stats_hooks(0x10459, [{"address": 0x10459db0}], "i_10459db0: s.step(0x10459db0); "
                                           + audit.comp_stats_hook(0x10459db0) + " i_10459db4:")


if __name__ == "__main__":
    unittest.main()
