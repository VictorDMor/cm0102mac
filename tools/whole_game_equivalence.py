#!/usr/bin/env python3
"""The whole game, original against C++, over a capture replayed with relaxed inputs.

  whole_game_equivalence.py check [CAPTURE]   every *_ORIGINAL switch on against none
  whole_game_equivalence.py scan [CAPTURE]    each switch alone against none

A --relax run (cm-world-replay) compares nothing at the imports but their order, so
ref-week replays its whole week (7 day changes, background matches, the save at the
end) instead of stopping at the screen where strict inputs stop it. Each run prints
what every import observed (an import digest) and a digest of guest memory and
registers outside the stacks. With a transcript the file write digest and byte count
must match too, even for a screen-only control.

`check` turns on every CM_*_ORIGINAL switch the native sources read, so the
generated original runs wherever a switch can put it, and requires the result of
the all-C++ run. Switches in SCREEN_ONLY change only what a screen draws (each entry
says why) and stay off; the check also runs each of them alone and requires a
difference, which is its negative control. `scan` names the switches that change
the result on their own (a new one is a rewrite that no longer matches the original
on this capture, or a screen change to add to SCREEN_ONLY with its evidence).
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import os
from pathlib import Path
import re
import subprocess
import sys
from typing import NamedTuple

from native_sources import original_switches
from replay_sweep import counts, relaxed_results, replay_environment, selection_error

ROOT = Path(__file__).resolve().parent.parent
REPLAY = ROOT / ".local/current/build/cm-world-replay"
CAPTURE = ROOT / ".local/benchmarks/world/ref-week"
NATIVE = ROOT / "native"

# Switches whose C++ draws a screen differently by design, with what differs on ref-week.
SCREEN_ONLY = {
    # The news screen's adaptive layout and its Read All button (1a2a4677, 8bde820c): of 52,881 imports one
    # SetRect gets other coordinates; the end state differs in widget tables, button labels and pixmaps only
    # (TASKS.md, "Whole-game equivalence").
    "CM_NEWS_SCREENS_ORIGINAL": "news screen layout and Read All button",
}


def switches(native=NATIVE):
    return original_switches(native)


class Result(NamedTuple):
    status: str
    imports: str | None = None
    outside: str | None = None
    written: str | None = None
    note: str = ""
    instructions: int | None = None


def run(binary, capture, on, timeout):
    environment = replay_environment(on)
    command = [str(binary), str(capture), "1", "--relax", "--state-digest"]
    try:
        result = subprocess.run(command, env=environment, capture_output=True, text=True, errors="replace", timeout=timeout)
    except subprocess.TimeoutExpired:
        return Result("TIMEOUT")
    output = result.stdout + result.stderr
    digests = relaxed_results(output)
    imports, outside, written = (digests[key] for key in ("import digest", "state digest outside the stacks", "written digest"))
    note = re.search(r"^First divergence: .{0,100}", output, re.M)
    instructions, _ = counts(output)
    if result.returncode:
        status = f"rc={result.returncode}"
    elif instructions is None:
        status = "missing or invalid final line"
    elif not imports or not outside or ((capture / "imports.gz").exists() and not written):
        status = "missing digest"
    else:
        status = selection_error(output, on) or "ok"
    return Result(status, imports, outside, written, note[0] if note else digests["end state"], instructions)


def same(a, b):
    return a.status == b.status == "ok" and (a.imports, a.outside, a.written) == (b.imports, b.outside, b.written)


def describe(result):
    return (f"{result.status}; import digest {result.imports}, outside the stacks {result.outside}, "
            f"writes {result.written}; {result.note}")


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("mode", choices=("check", "scan"))
    parser.add_argument("capture", nargs="?", type=Path, default=CAPTURE)
    parser.add_argument("--binary", type=Path, default=REPLAY)
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) - 2))
    parser.add_argument("--timeout", type=int, default=1800, help="seconds per replay")
    args = parser.parse_args(argv)
    if not (args.capture / "capture.txt").exists():
        parser.error(f"{args.capture} is not a capture")
    names = switches()
    unknown = set(SCREEN_ONLY) - set(names)
    if unknown:
        parser.error(f"SCREEN_ONLY names switches nothing reads: {sorted(unknown)}")
    if args.mode == "check":
        runs = {"C++": [], "original": [name for name in names if name not in SCREEN_ONLY],
                **{f"control {name}": [name] for name in SCREEN_ONLY}}
    else:
        runs = {"C++": [], **{name: [name] for name in names}}
    with ThreadPoolExecutor(args.jobs) as pool:
        results = dict(zip(runs, pool.map(lambda on: run(args.binary, args.capture, on, args.timeout), runs.values())))
    base = results["C++"]
    print(f"C++: {describe(base)}")
    if base.status != "ok":
        print("FAIL: the all-C++ run did not complete")
        return 1
    if args.mode == "scan":
        differing = [name for name in names if not same(results[name], base)]
        failed = False
        for name in differing:
            result = results[name]
            screen_only = name in SCREEN_ONLY and result.status == "ok" and result.written == base.written
            failed |= not screen_only
            label = "DIFFERS" if result.status == "ok" else "FAILED"
            print(f"{label} {name}: {describe(result)}"
                  + (f" (screen only: {SCREEN_ONLY[name]})" if screen_only else ""))
        print(f"{len(names)} switches, {len(differing)} change the result on their own")
        unchanged = [name for name in names if same(results[name], base) and results[name].instructions == base.instructions]
        if unchanged:
            print(f"Execution unproven for {len(unchanged)} switches (unchanged instruction count): {', '.join(unchanged)}")
        return int(failed)
    failed = False
    original = results["original"]
    print(f"original ({len(runs['original'])} switches): {describe(original)}")
    if original.status != "ok":
        print("FAIL: the selected original run did not complete with the requested routes and digests")
        failed = True
    elif not same(original, base):
        print("FAIL: the original differs from the C++ (run `scan` to name the switch)")
        failed = True
    for name in SCREEN_ONLY:
        control = results[f"control {name}"]
        if control.status != "ok":
            print(f"FAIL: control {name} did not complete ({control.status})")
            failed = True
        elif control.written != base.written:
            print(f"FAIL: screen control {name} changed file writes ({control.written})")
            failed = True
        elif same(control, base):
            print(f"FAIL: control {name} gives the C++ result, so the comparison would miss a difference")
            failed = True
        else:
            print(f"control {name}: differs, as it must ({control.status}; import digest {control.imports})")
    print("FAIL" if failed else "PASS")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
