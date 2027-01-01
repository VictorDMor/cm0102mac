#!/usr/bin/env python3
"""Exercise season conversion and persistence only in a disposable runtime."""
from pathlib import Path
import subprocess
import sys
import tempfile

from language_compat import install_index_compatibility
from season_databases import install_database_packs


def exercise(runtime, binary, program, game, *options):
    install_database_packs(game, runtime)
    install_index_compatibility(game, runtime)
    # The C++ fixture configures the original folder cache for this explicit
    # destination; history checks retain the current-directory fallback.
    if "--history-2002" not in options:
        (runtime / "Files/Temp").mkdir()
    subprocess.run([str(binary), str(program), str(game), str(runtime), *options], check=True)


def compare_creations(root):
    reference, native = (root / route / "comparison" for route in ("reference", "native"))
    expected = {"clubs", "staff", "players", "nations", "index", "table", "links",
                "today", "start", "rules", "rng", "services"}
    for directory in (reference, native):
        if {path.name for path in directory.iterdir()} != expected:
            raise RuntimeError(f"Incomplete creation output in {directory.parent.name}")
    for name in sorted(expected):
        original, actual = (directory.joinpath(name).read_bytes() for directory in (reference, native))
        if not original or original != actual:
            offset = next((i for i, (a, b) in enumerate(zip(original, actual)) if a != b),
                          min(len(original), len(actual)))
            raise RuntimeError(f"Career creation mismatch in {name} at byte {offset}")
    print("Both routes agree on all world tables, dates, services and the complete random state.")


def main():
    inputs = tuple(map(Path, sys.argv[1:4]))
    with tempfile.TemporaryDirectory(prefix="cm-seasons-") as temporary:
        root = Path(temporary)
        if sys.argv[4:5] == ["--create-world"]:
            for route in ("reference", "native"):
                runtime = root / route
                runtime.mkdir()
                exercise(runtime, *inputs, *sys.argv[4:], route)
            compare_creations(root)
        else:
            exercise(root, *inputs, *sys.argv[4:])

if __name__ == "__main__":
    main()
