#!/usr/bin/env python3
"""The whole game, original against C++, over a capture replayed with relaxed inputs.

  whole_game_equivalence.py check [CAPTURE]   every *_ORIGINAL switch on against none
  whole_game_equivalence.py scan [CAPTURE]    each switch alone against none

A --relax run (cm-world-replay) compares nothing at the imports but their order, so
ref-week replays its whole week (7 day changes, background matches, the save at the
end) instead of stopping at the screen where strict inputs stop it. Each run prints
what every import observed (an import digest) and a digest of guest memory and
registers outside the stacks: two runs are equal when both digests are.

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
    names = set()
    for path in native.glob("*.[ch]pp"):
        names.update(re.findall(r'"(CM_[A-Z0-9_]*_ORIGINAL)"', path.read_text(errors="replace")))
    return sorted(names)


def run(binary, capture, on, timeout):
    """(status, import digest, outside digest, note) of one relaxed run with the switches `on`."""
    environment = {name: value for name, value in os.environ.items() if not name.endswith("_ORIGINAL")}
    environment.update({name: "1" for name in on})
    command = [str(binary), str(capture), "1", "--relax", "--state-digest"]
    try:
        result = subprocess.run(command, env=environment, capture_output=True, text=True, errors="replace", timeout=timeout)
    except subprocess.TimeoutExpired:
        return "TIMEOUT", None, None, ""
    output = result.stdout + result.stderr
    found = lambda pattern: (lambda match: match[1] if match else None)(re.search(pattern, output, re.M))
    imports, outside = found(r"^relaxed import digest: (\w+)$"), found(r"^state digest outside the stacks: (\w+)$")
    note = found(r"^(First divergence: .{0,100})") or found(r"^relaxed end state differs from the capture: (.{0,100})") or ""
    status = "ok" if result.returncode == 0 and imports and outside else f"rc={result.returncode}"
    return status, imports, outside, note


def same(a, b):
    return a[0] == b[0] == "ok" and a[1:3] == b[1:3]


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
    print(f"C++: {base[0]}; import digest {base[1]}, outside the stacks {base[2]}; {base[3]}")
    if base[0] != "ok":
        print("FAIL: the all-C++ run did not complete")
        return 1
    if args.mode == "scan":
        differing = [name for name in names if not same(results[name], base)]
        for name in differing:
            status, imports, outside, note = results[name]
            print(f"DIFFERS {name}: {status}; import digest {imports}, outside {outside}; {note}"
                  + (f" (screen only: {SCREEN_ONLY[name]})" if name in SCREEN_ONLY else ""))
        print(f"{len(names)} switches, {len(differing)} change the result on their own")
        return 1 if set(differing) - set(SCREEN_ONLY) else 0
    failed = False
    original = results["original"]
    print(f"original ({len(runs['original'])} switches): {original[0]}; import digest {original[1]}, "
          f"outside the stacks {original[2]}")
    if not same(original, base):
        print("FAIL: the original differs from the C++ (run `scan` to name the switch)")
        failed = True
    for name in SCREEN_ONLY:
        control = results[f"control {name}"]
        if same(control, base):
            print(f"FAIL: control {name} gives the C++ result, so the comparison would miss a difference")
            failed = True
        else:
            print(f"control {name}: differs, as it must ({control[0]}; import digest {control[1]})")
    print("FAIL" if failed else "PASS")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
