"""Feed a route checker all original calls targeting its audited entries."""
import argparse
from contextlib import closing
from pathlib import Path
import sqlite3
import subprocess

from adapter_contract import ranges
from production_routes import ADAPTERS


def calls(db, audit):
    bounds = ranges(audit)
    sites = db.execute("""
        SELECT address, json_extract(body, '$.flows[0]') AS target FROM instructions
        WHERE body LIKE '%UNCONDITIONAL_CALL%' AND json_extract(body, '$.flow')='UNCONDITIONAL_CALL'
        AND target >= ? AND target < ? ORDER BY address""", (bounds[0][0], bounds[-1][1]))
    for site, target in sites:
        if not any(lo <= target < hi for lo, hi in bounds) or target in getattr(audit, "SHARED", {}):
            continue
        if target not in audit.ENTRIES:
            raise ValueError(f"Call from {site:#x} to interior {target:#x}")
        yield site, target


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("export", type=Path)
    parser.add_argument("adapter", choices=ADAPTERS)
    parser.add_argument("checker", type=Path)
    parser.add_argument("--profile", action="store_true")
    args = parser.parse_args()
    audit = ADAPTERS[args.adapter]
    index = (args.export / "instructions.sqlite").resolve().as_uri() + "?mode=ro"
    with closing(sqlite3.connect(index, uri=True)) as db:
        sites = "".join(f"{a:x} {b:x}\n" for a, b in calls(db, audit))
    command = [args.checker] + (["--profile"] if args.profile else [])
    subprocess.run(command, input=sites, text=True, check=True)


if __name__ == "__main__":
    main()
