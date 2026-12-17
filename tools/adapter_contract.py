"""Check complete, aligned routine families and the fragments emitted per page."""
import argparse
from contextlib import closing
from pathlib import Path
import sqlite3

from tactics_audit import digest, routine_records

ROOT = Path(__file__).resolve().parents[1]


def ranges(audit):
    """An adapter may own disjoint intervals without owning their neighbors."""
    return audit.RANGES if hasattr(audit, "RANGES") else (audit.MODULE,)


def require_index(db, name, bounds, routines, entries, fragments):
    """Reject gaps in the index, missing starts and stale original or per-page pins."""
    lo, hi = bounds
    following = lo
    observed = {}
    size = 0
    for entry, end, count, pinned in routines:
        if entry != following or not lo <= entry < end <= hi or entry & 15 or end & 3:
            raise ValueError(f"Invalid {name} interval at {entry:#x}")
        records = routine_records(db, entry, end)
        if (not records or records[0]["address"] != entry or records[-1]["address"] != end - 4 or
                len(records) != count or digest(records) != pinned):
            raise ValueError(f"{name} original changed at {entry:#x}")
        size += count
        if entry >> 12 != (end - 1) >> 12:
            for page in range(entry >> 12, ((end - 1) >> 12) + 1):
                part = [r for r in records if r["address"] >> 12 == page]
                observed[entry, page] = (len(part), digest(part))
        following = (end + 15) & ~15
    if observed != fragments:
        raise ValueError(f"Inconsistent {name} page contracts")
    total, = db.execute("SELECT count(*) FROM instructions WHERE address >= ? AND address < ?", (lo, hi)).fetchone()
    if not entries or entries != tuple(row[0] for row in routines) or following != hi or size != total:
        raise ValueError(f"Incomplete {name} inventory")


def inspect_index(description, verify, routines):
    parser = argparse.ArgumentParser(description=description)
    parser.add_argument("--entries", action="store_true", help="print entries for cm-world-replay --census")
    parser.add_argument("--export", type=Path, default=ROOT / ".local/current/export")
    args = parser.parse_args()
    path = (args.export / "instructions.sqlite").resolve()
    with closing(sqlite3.connect(path.as_uri() + "?mode=ro", uri=True)) as db:
        verify(db)
    for entry, end, count, pinned in routines:
        print(f"{entry:#x}" if args.entries else f"{entry:#x} {end:#x} {count:5} {pinned}")
