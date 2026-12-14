"""Shared controls for the isolated runtime-library instruction references."""
from contextlib import closing
import json
import re
import sqlite3

from make_fault_reference import FAMILIES, render


def check_fault_reference(test, index, family):
    userops = json.loads((index.parent / "program.json").read_text())["userops"]
    audit = FAMILIES[family]
    with closing(sqlite3.connect(index.resolve().as_uri() + "?mode=ro", uri=True)) as db:
        code = render(db, userops, family)
        expected = [row[0] for start, end, _ in audit.CONTRACTS for row in db.execute(
            "SELECT address FROM instructions WHERE address>=? AND address<? ORDER BY address", (start, end))]
    test.assertNotIn("try_modern_", code)
    test.assertNotIn("s.charge(", code)
    steps = [int(pc, 16) for pc in re.findall(r"s\.step\((0x[0-9a-f]+)\);", code)]
    test.assertEqual(len(steps), sum(audit.INSTRUCTION_COUNTS))
    test.assertEqual(steps, expected)
