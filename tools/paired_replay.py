#!/usr/bin/env python3
"""Alternate two cm-world-replay builds in pairs on captured operations.

The default checks the recorded end state and discards two warmups per process.
--relaxed requires the same import, non-stack memory and file-write results
across every run of both binaries, including warmups. It permits a common
difference from the recording. --timing selects the production replay paths.
"""
import argparse
import json
import math
from pathlib import Path
import re
import statistics
import subprocess
import sys

from replay_sweep import relaxed_results


def read_runs(output, runs, *, relaxed=False, transcript=False, phase=None):
    """Read each result in order. The state digest is printed after the JSON line."""
    samples, outcomes, timings, pending = [], [], [], []
    for line in output.splitlines():
        if line.startswith('{"run"'):
            sample = json.loads(line)
            if type(sample["run"]) is not int or sample["run"] != len(samples):
                raise ValueError("Missing or out-of-order run")
            for key in ("wall", "cpu"):
                value = sample.get(key)
                if type(value) not in (float, int) or not math.isfinite(value) or value <= 0:
                    raise ValueError(f"Invalid {key} time")
            for key in ("instructions", "nativeCalls"):
                if type(sample.get(key)) is not int or sample[key] < 0:
                    raise ValueError(f"Missing or invalid {key}")
            if phase:
                if len(timings) != 1:
                    raise ValueError(f"Expected one timing for {phase} per run")
                sample["phase"] = timings.pop() / 1e9
            samples.append(sample)
        if phase and line.startswith(f"match_phase {phase} "):
            match = re.fullmatch(r"match_phase \w+ calls=([1-9]\d*) ns=([1-9]\d*)", line)
            if not match:
                raise ValueError(f"Missing calls or invalid timing for {phase}")
            timings.append(int(match[2]))
        pending.append(line)
        end = "state digest outside the stacks:" if relaxed else '{"run"'
        if not line.startswith(end):
            continue
        if len(samples) != len(outcomes) + 1:
            raise ValueError("Expected one timing per run")
        for prefix, required in (("relaxed import digest:", relaxed), ("written digest:", transcript)):
            if sum(row.startswith(prefix) for row in pending) != int(required):
                raise ValueError(f"Wrong number of {prefix} records")
        result = relaxed_results("\n".join(pending))
        if not relaxed:
            result = {"written digest": result["written digest"]}
        if not transcript:
            del result["written digest"]
        if None in result.values():
            raise ValueError("Incomplete replay digests")
        outcomes.append(result)
        pending.clear()
    if len(samples) != runs or timings or len(outcomes) != runs or pending:
        raise ValueError(f"Expected {runs} complete runs, got {len(samples)} timings and {len(outcomes)} digests")
    return samples, outcomes


def measure(binary, capture, args, reference):
    command = [binary, str(capture), str(args.runs)]
    if args.timing or args.phase:
        command.append("--timing")
    if args.relaxed:
        command.extend(["--relax", "--state-digest"])
    if args.phase:
        command.append("--match-phases")
    result = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if result.returncode:
        raise ValueError(f"Replay exited with {result.returncode}: {result.stdout[-600:]}")
    samples, outcomes = read_runs(result.stdout, args.runs, relaxed=args.relaxed,
                                  transcript=(capture / "imports.gz").exists(), phase=args.phase)
    for n, outcome in enumerate(outcomes):
        if reference is None:
            reference = outcome
        for key, value in outcome.items():
            if value != reference[key]:
                raise ValueError(f"Run {n} differs in {key}: {value} vs {reference[key]}")
    metrics = ["wall", "cpu"] + (["phase"] if args.phase else [])
    return {key: statistics.median(s[key] for s in samples[args.warmups:]) for key in metrics}, reference


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base")
    parser.add_argument("candidate")
    parser.add_argument("pairs", type=int)
    parser.add_argument("captures", nargs="+", type=Path)
    parser.add_argument("--runs", type=int, default=12)
    parser.add_argument("--warmups", type=int, default=2)
    parser.add_argument("--timing", action="store_true")
    parser.add_argument("--relaxed", action="store_true")
    parser.add_argument("--phase", help="also time this match phase on diagnostic builds (implies --timing)")
    args = parser.parse_args()
    if args.pairs < 1 or not 0 <= args.warmups < args.runs:
        parser.error("Require at least one pair and one measured run after warmups")
    for capture in args.captures:
        if not (capture / "expected.snapshot").exists():
            parser.error(f"{capture} has no expected.snapshot to check the end state against")
        if args.relaxed and not (capture / "imports.gz").is_file():
            parser.error("Relaxed comparisons require an import transcript")
        rows, reference = [], None
        for pair in range(args.pairs):
            order = [("base", args.base), ("candidate", args.candidate)]
            if pair % 2:
                order.reverse()
            row = {}
            for label, binary in order:
                try:
                    row[label], reference = measure(binary, capture, args, reference)
                except (ValueError, OSError) as exc:
                    sys.exit(f"{capture}, pair {pair + 1}, {label}: {exc}")
            rows.append(row)
            print(f"pair {pair + 1} {order[0][0]} first {json.dumps(row)}", flush=True)
        verdict = "matching relaxed results" if args.relaxed else "recorded end state verified"
        print(f"{capture}: {verdict} {json.dumps(reference)}")
        for key in rows[0]["base"]:
            base, candidate = ([row[label][key] for row in rows] for label in ("base", "candidate"))
            reductions = [100 * (1 - c / b) for b, c in zip(base, candidate)]
            print(f"{args.phase if key == 'phase' else key}: {1000 * statistics.median(base):.2f} -> "
                  f"{1000 * statistics.median(candidate):.2f} ms, median reduction {statistics.median(reductions):.2f}% "
                  f"[{min(reductions):.2f}, {max(reductions):.2f}], faster {sum(r > 0 for r in reductions)}/{len(rows)}",
                  flush=True)


if __name__ == "__main__":
    main()
