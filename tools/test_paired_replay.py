"""Paired times require complete identical evidence, including warmups."""
from argparse import Namespace
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import paired_replay as paired


def run(index, *, wall=1.0, cpu=0.9):
    return json.dumps(dict(run=index, wall=wall, cpu=cpu, instructions=300, nativeCalls=10)) + "\n"


def relaxed(index, *, imports="aa", outside="bb", writes="cc over 123 bytes", wall=1.0):
    return (f"relaxed import digest: {imports}\nwritten digest: {writes}\n" +
            run(index, wall=wall) + f"state digest outside the stacks: {outside}\n")


class BenchmarkTests(unittest.TestCase):
    def test_strict_default_and_write_comparison(self):
        self.assertEqual(paired.read_runs(run(0) + run(1), 2)[1], [{}, {}])
        _, result = paired.read_runs("written digest: aa over 2 bytes\n" + run(0), 1, transcript=True)
        self.assertEqual(result, [{"written digest": "aa over 2 bytes"}])
        with self.assertRaisesRegex(ValueError, "written digest"):
            paired.read_runs(run(0), 1, transcript=True)

    def test_missing_duplicate_out_of_order_and_invalid_times(self):
        for output in ("", run(0), run(0) * 2, run(1) + run(0), run(0) + run(1) + run(2),
                       run(0) + run(1, wall=0), run(0, cpu=float("nan")) + run(1)):
            with self.subTest(output=output), self.assertRaises(ValueError):
                paired.read_runs(output, 2)

    def test_relaxed_requires_every_digest(self):
        lines = relaxed(0).splitlines(keepends=True)
        for i, line in enumerate(lines):
            for replacement in ("", line * 2, line.replace("aa", "??").replace("bb", "??").replace("cc", "??")):
                if replacement == line:
                    continue
                output = "".join(lines[:i] + [replacement] + lines[i+1:]) + relaxed(1)
                with self.subTest(line=line, replacement=replacement), self.assertRaises(ValueError):
                    paired.read_runs(output, 2, relaxed=True, transcript=True)

    def test_reject_bad_phase_measurements(self):
        phase = "match_phase advance calls=42 ns=250000000\n"
        for prefix in ("", phase * 2, phase.replace("42", "0"), phase.replace("advance", "reports")):
            with self.assertRaises(ValueError):
                paired.read_runs(prefix + run(0), 1, phase="advance")
        self.assertEqual(paired.read_runs(phase + run(0), 1, phase="advance")[0][0]["phase"], 0.25)

    @patch.object(paired.subprocess, "run")
    def test_reference_is_shared_across_binaries_and_warmups(self, replay):
        with tempfile.TemporaryDirectory() as tmp:
            capture = Path(tmp)
            (capture / "imports.gz").touch()
            args = Namespace(relaxed=True, timing=True, phase=None, runs=2, warmups=1)
            replay.return_value.returncode = 0
            replay.return_value.stdout = relaxed(0, wall=100) + relaxed(1, wall=4)
            sample, reference = paired.measure("base", capture, args, None)
            self.assertEqual(sample["wall"], 4)
            self.assertEqual(replay.call_args.args[0][3:], ["--timing", "--relax", "--state-digest"])
            for change in (dict(imports="ab"), dict(outside="bc"), dict(writes="cc over 124 bytes"),
                           dict(writes="cd over 123 bytes")):
                replay.return_value.stdout = relaxed(0, **change) + relaxed(1)
                with self.subTest(change=change), self.assertRaisesRegex(ValueError, "Run 0 differs"):
                    paired.measure("candidate", capture, args, reference)
            replay.return_value.stdout = relaxed(0) + relaxed(1, outside="cd")
            with self.assertRaisesRegex(ValueError, "Run 1 differs"):
                paired.measure("base", capture, args, None)
            replay.return_value.returncode = 2
            with self.assertRaisesRegex(ValueError, "exited with 2"):
                paired.measure("candidate", capture, args, reference)


if __name__ == "__main__":
    unittest.main()
