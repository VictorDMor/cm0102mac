#!/usr/bin/env python3
"""Run cm-world-replay over every existing capture, in parallel.

  replay_sweep.py census ENTRIES_FILE   which captures reach these entries
  replay_sweep.py pair CM_X_ORIGINAL    original/C++ pair per capture

A pair runs the original and the C++ with the replay's RNG and heap checks, then
the C++ on its production path (--timing skips those checks and their observer).
With a transcript every mode compares file writes, including the strict replay.
  MATCH     every run reaches the capture's recorded end state
  STALE     the original itself fails, so the capture proves nothing
  DIFFERS   the original passes and a C++ run does not
  SAME      no evidence of C++ execution from instruction counts or requested entry counters
With --verify-routes a pair compares per-entry calls across all three runs.
This covers adapters that preserve the original instruction count. It requires
a positive call count on the requested family and rejects mixed routes.
A menu can quit via longjmp or reach the end of a recording within its last
command. The observed cause, call number and guest context must all agree.
With --relaxed every run takes --relax --state-digest: imports compare only their
order, so a capture runs past where strict inputs stop it, and MATCH needs the
original and every C++ run to print the same import digest, state digest outside
the stacks, file write digest and byte count (with a transcript), and end-state
difference from the capture. DIFFERS names the first mismatch. Exit status 1 on any DIFFERS or TIMEOUT, or
when no capture gives a MATCH. A census counts dispatches and only completed runs
print them: it misses same-page and in-place calls, so zero proves nothing, and a
capture that fails or times out says nothing about its entries.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import subprocess
import sys

from native_sources import original_switches

ROOT = Path(__file__).resolve().parent.parent
REPLAY = ROOT / ".local/current/build/cm-world-replay"
NATIVE = ROOT / "native"
CAPTURE_ROOTS = (".local/benchmarks", ".local/performance")


def captures(root=ROOT):
    return sorted(path.parent for directory in CAPTURE_ROOTS for path in (root / directory).rglob("capture.txt"))


def require_original_variable(variable, native=None):
    """A misspelled variable would compare the C++ with itself."""
    native = native or NATIVE
    if variable not in original_switches(native):
        raise SystemExit(f"{variable} is not read anywhere in {native}")


def replay_environment(on=()):
    """A shell override must not silently change both sides of a comparison."""
    environment = {name: value for name, value in os.environ.items()
                   if not (name.startswith("CM_") and name.endswith("_ORIGINAL"))}
    environment.update(dict.fromkeys(on, "1"))
    return environment


def selection_error(output, on):
    """CM_AOT_* selections live on each State. A stale binary silently ignores them."""
    expected = sorted(name for name in on if name.startswith("CM_AOT_"))
    reported = sorted(re.findall(r"^original state route: (.*)$", output, re.M))
    if expected != reported:
        return f"wrong state routes: requested {expected}, reported {reported}"
    return None


def replay(binary, capture, arguments=(), environment=None, timeout=900):
    """(status, output): status is the exit code, or None after the timeout."""
    command = [str(binary), str(capture), "1", *arguments]
    try:
        run = subprocess.run(command, capture_output=True, text=True, errors="replace", timeout=timeout,
                             env=environment)
    except subprocess.TimeoutExpired:
        return None, ""
    return run.returncode, run.stdout + run.stderr


def divergence(output):
    found = re.search(r"First divergence: (.{0,80})", output)
    return found[1] if found else None


def counts(output):
    """(instructions, native calls) from the replay's final line; diagnostics only."""
    lines = [line for line in output.splitlines() if line.startswith('{"run"')]
    if len(lines) != 1:
        return None, None
    try:
        run = json.loads(lines[0])
    except json.JSONDecodeError:
        return None, None
    if run.get("run") == 0 and all(type(run.get(key)) is int and run[key] >= 0
                                   for key in ("run", "instructions", "nativeCalls")):
        return run["instructions"], run["nativeCalls"]
    return None, None


def census(binary, capture, entries, timeout, relaxed=False, *, legacy_session_ui=False):
    extra = ("--relax",) if relaxed else ()
    if legacy_session_ui:
        extra += ("--legacy-session-ui",)
    status, output = replay(binary, capture, ("--census", str(entries), *extra), timeout=timeout)
    if status is None:
        return "TIMEOUT", {}
    if status != 0:
        return f"failed: {divergence(output) or f'rc={status}'}", {}
    if counts(output)[0] is None:
        return "failed: missing or invalid final line", {}
    return "complete", {entry: int(calls) for entry, calls in re.findall(r"^census (0x[0-9a-f]+) (\d+)$", output, re.M)
                        if int(calls)}


def pair_verdict(original, rewrite, production=None, *, transcript=False):
    """The verdict and a note, from (status, output) results. Without a
    production result the original had failed or timed out."""
    (original_status, original_output), (rewrite_status, rewrite_output) = original, rewrite
    results = {"original": original_status, "C++": rewrite_status, "C++ production": (production or (0,))[0]}
    timed_out = [name for name, status in results.items() if status is None]
    if timed_out:
        return "TIMEOUT", ", ".join(timed_out)
    if original_status != 0:
        return "STALE", divergence(original_output) or f"original rc={original_status}"
    if rewrite_status != 0:
        return "DIFFERS", divergence(rewrite_output) or f"C++ rc={rewrite_status}"
    if production[0] != 0:
        return "DIFFERS", f"production: {divergence(production[1]) or f'rc={production[0]}'}"
    (instructions, calls), (rewrite_instructions, rewrite_calls) = counts(original_output), counts(rewrite_output)
    if instructions is None or rewrite_instructions is None or counts(production[1])[0] is None:
        return "DIFFERS", "a run printed no final line"
    if transcript:
        expected = relaxed_results(original_output)["written digest"]
        if expected is None:
            return "STALE", "the original printed no valid file write digest"
        for name, run in (("C++", rewrite), ("C++ production", production)):
            written = relaxed_results(run[1])["written digest"]
            if written != expected:
                return "DIFFERS", f"{name}: written digest {written}, original {expected}"
    if instructions == rewrite_instructions:
        return "SAME", f"{instructions} instructions on both sides"
    note = f"{instructions} and {rewrite_instructions} instructions"
    return "MATCH", note if calls == rewrite_calls else f"{note}; native calls {calls} and {rewrite_calls}"


RELAXED = ("--relax", "--state-digest")


def relaxed_results(output):
    """What a --relax --state-digest run printed about its end, by name; absent lines are None."""
    def found(pattern):
        matches = re.findall(pattern, output, re.M)
        return matches[0] if len(matches) == 1 else None

    return {"import digest": found(r"^relaxed import digest: ([0-9a-fA-F]+)$"),
            "state digest outside the stacks": found(r"^state digest outside the stacks: ([0-9a-fA-F]+)$"),
            "written digest": found(r"^written digest: ([0-9a-fA-F]+ over [0-9]+ bytes)$"),
            "end state": found(r"^relaxed end state differs from the capture: (.*)$") or "as captured"}


def relaxed_verdict(original, rewrite, production=None, *, transcript=False):
    """pair_verdict, then the relaxed runs' end results must agree with the original's."""
    verdict, note = pair_verdict(original, rewrite, production)
    if verdict not in ("MATCH", "SAME"):
        return verdict, note
    expected = relaxed_results(original[1])
    if expected["import digest"] is None or expected["state digest outside the stacks"] is None:
        return "STALE", "the original printed no relaxed digests"
    if transcript and expected["written digest"] is None:
        return "STALE", "the original printed no file write digest"
    for name, run in (("C++", rewrite), ("C++ production", production)):
        for key, value in relaxed_results(run[1]).items():
            if value != expected[key]:
                return "DIFFERS", f"{name}: {key} {value}, original {expected[key]}"
    return verdict, f"{note}; end state {expected['end state'][:60]}"


def counted_adapter(variable):
    from production_routes import ADAPTERS, LANGUAGE_SERVICES

    for name, audit in ADAPTERS.items():
        if variable == f"CM_AOT_{name.upper()}_ORIGINAL":
            entries = set(audit.ENTRIES)
            # SETUP routes only competition creation. Preferences and startup
            # have independent selectors and do not publish counters here.
            if name != "setup":
                entries.update(getattr(audit, "SHARED", ()))
            if name == "langlib":
                entries.update(*LANGUAGE_SERVICES.values())
            return name, entries
    raise SystemExit(f"No entry counters for {variable}")


def verify_counts(adapter, original, rewrite, production, note):
    """Require unambiguous selection and the same calls at each audited entry."""
    family, entries = adapter
    expected = None
    expected_jump = None
    for mode, result in (("original", original), ("C++", rewrite), ("production", production)):
        calls = {}
        lines = result[1].splitlines()
        jumps = [line for line in lines if line.startswith("route transfer:")]
        final_call = None
        if jumps:
            jump = re.fullmatch(r"route transfer: menubar 0x102a54b0 call=([1-9]\d*) cause=(longjmp|end) "
                                r"pc=(0x[0-9a-f]{8}) lr=(0x[0-9a-f]{8}) sp=(0x[0-9a-f]{8})", jumps[0])
            if family != "menubar" or len(jumps) != 1 or not jump or not all(int(v, 16) for v in jump.groups()[2:]):
                return "DIFFERS", f"{mode}: invalid menu transfer"
            if jump[2] == "longjmp" and (jump[3] != "0x1076f374" or jump[4] != jump[3]):
                return "DIFFERS", f"{mode}: wrong menu longjmp target"
            final_call = int(jump[1])
        if expected_jump is None:
            expected_jump = jumps
        if jumps != expected_jump:
            return "DIFFERS", f"{mode}: different menu transfer"
        for line in lines:
            if not line.startswith("route count:"):
                continue
            match = re.fullmatch(r"route count: (\w+) (0x[0-9a-f]{8}) cpp=(\d+) returned=(\d+) "
                                 r"original=(\d+) profile=(\d+) exits=(\d+)", line)
            if not match or match[1] != family:
                return "DIFFERS", f"{mode}: invalid route report for {family}"
            pc = int(match[2], 16)
            if pc not in entries or pc in calls:
                return "DIFFERS", f"{mode}: unexpected or duplicate entry {pc:#x}"
            cpp, returned, old, profile, exits = map(int, match.groups()[2:])
            # Only native activations have return and exit counters.
            transferred = final_call is not None and pc == 0x102a54b0 and mode != "original"
            if profile or exits != int(transferred) or cpp != returned + exits or (cpp if mode == "original" else old):
                return "DIFFERS", f"{mode}: wrong route or incomplete return at {pc:#x}"
            calls[pc] = old + cpp
        if final_call is not None and final_call != calls.get(0x102a54b0):
            return "DIFFERS", f"{mode}: menu transfer outside the final command"
        if entries != calls.keys():
            return "DIFFERS", f"{mode}: missing route counters for {family}"
        if expected is None:
            expected = calls
        for pc, count in calls.items():
            if expected[pc] != count:
                return "DIFFERS", f"{mode}: {pc:#x} ran {count} times, original {expected[pc]}"
    reached = sum(n > 0 for n in expected.values())
    if not reached:
        return "SAME", f"no calls to {family} recorded"
    if expected_jump:
        note = f"{expected_jump[0]}; {note}"
    return "MATCH", f"{family}: {sum(expected.values())} calls across {reached}/{len(entries)} entries; {note}"


def pair(binary, capture, variable, timeout, relaxed=False, *, verify_routes=False, legacy_session_ui=False):
    rewrite_environment = replay_environment()
    extra = RELAXED if relaxed else ()
    if legacy_session_ui:
        extra += ("--legacy-session-ui",)
    if verify_routes:
        adapter = counted_adapter(variable)
        extra = (*extra, "--route-counts", adapter[0])
    original = replay(binary, capture, extra, environment={**rewrite_environment, variable: "1"}, timeout=timeout)
    rewrite = replay(binary, capture, extra, environment=rewrite_environment, timeout=timeout)
    # A failed original settles the verdict, whatever the production run would do.
    if original[0] != 0 or rewrite[0] != 0:
        return pair_verdict(original, rewrite)
    production = replay(binary, capture, ("--timing", *extra), rewrite_environment, timeout)
    if production[0] == 0:
        for name, run, on in (("original", original, [variable]), ("C++", rewrite, ()), ("production", production, ())):
            if error := selection_error(run[1], on):
                return "DIFFERS", f"{name}: {error}"
    compare = relaxed_verdict if relaxed else pair_verdict
    verdict, note = compare(original, rewrite, production, transcript=(capture / "imports.gz").exists())
    if verify_routes and verdict in ("MATCH", "SAME"):
        return verify_counts(adapter, original, rewrite, production, note)
    return verdict, note


def label(capture, root=ROOT):
    return str(capture.relative_to(root)) if capture.is_relative_to(root) else str(capture)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("mode", choices=("census", "pair"))
    parser.add_argument("argument", help="census: file of entries, one per line; pair: the module's CM_X_ORIGINAL")
    parser.add_argument("--captures", nargs="*", type=Path, help="these captures rather than every existing one")
    parser.add_argument("--binary", type=Path, default=REPLAY)
    parser.add_argument("--jobs", type=int, default=os.cpu_count())
    parser.add_argument("--timeout", type=int, default=900, help="seconds per replay")
    parser.add_argument("--relaxed", action="store_true", help="--relax runs: a pair compares their digests; a census counts past strict inputs")
    parser.add_argument("--legacy-session-ui", action="store_true",
                        help="use the Nov 24 sidebar, holiday delay and news controls for the specified sessions")
    parser.add_argument("--verify-routes", action="store_true",
                        help="pair: require matching per-entry original and C++ execution counts")
    args = parser.parse_args(argv)
    if args.verify_routes and args.mode != "pair":
        parser.error("--verify-routes requires a pair")
    if args.legacy_session_ui and not args.captures:
        parser.error("--legacy-session-ui requires explicit --captures")
    selected = [path.resolve() for path in args.captures] if args.captures else captures()
    if not selected:
        parser.error("no captures found")
    for capture in selected:
        if not (capture / "capture.txt").exists():
            parser.error(f"{capture} is not a capture")
    if args.mode == "census":
        work = lambda capture: census(args.binary, capture, args.argument, args.timeout, args.relaxed,
                                      legacy_session_ui=args.legacy_session_ui)
    else:
        require_original_variable(args.argument)
        work = lambda capture: pair(args.binary, capture, args.argument, args.timeout, args.relaxed,
                                    verify_routes=args.verify_routes, legacy_session_ui=args.legacy_session_ui)
    with ThreadPoolExecutor(args.jobs) as pool:
        results = list(pool.map(work, selected))
    if args.mode == "census":
        for capture, (status, hits) in zip(selected, results):
            if hits or status != "complete":
                print(f"{label(capture)}: {status}; " + (" ".join(f"{e}={n}" for e, n in hits.items())
                                                        if status == "complete" else "entries unknown"))
        completed = sum(status == "complete" for status, _ in results)
        print(f"{len(selected)} captures: {completed} complete, {sum(bool(hits) for _, hits in results)} reach an entry. "
              "Zero calls don't prove a routine unreachable: same-page and in-place calls aren't counted.")
        return 1 if not completed or any(status == "TIMEOUT" for status, _ in results) else 0
    for capture, (verdict, note) in zip(selected, results):
        print(f"{verdict:8}{label(capture)}: {note}")
    tally = {verdict: sum(first == verdict for first, _ in results) for verdict in ("MATCH", "STALE", "SAME", "DIFFERS", "TIMEOUT")}
    print(" ".join(f"{verdict}={count}" for verdict, count in tally.items()))
    return 1 if tally["DIFFERS"] or tally["TIMEOUT"] or not tally["MATCH"] else 0


if __name__ == "__main__":
    sys.exit(main())
