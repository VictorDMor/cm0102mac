"""A negative control needs two completed replays before it can prove a difference."""
import contextlib
import io
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import whole_game_equivalence as whole

FINAL = '{"run":0,"instructions":4,"nativeCalls":7}\n'


class WholeGameControls(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.capture = Path(directory.name)
        (self.capture / "capture.txt").touch()

    def verdict(self, mode, control):
        screen = "CM_NEWS_SCREENS_ORIGINAL"
        normal = FINAL + "relaxed import digest: abcd\nstate digest outside the stacks: 1234\n"

        if (self.capture / "imports.gz").exists():
            normal += "written digest: ef over 42 bytes\n"

        def replay(command, *, env, **kwargs):
            if screen in env:
                if isinstance(control, Exception):
                    raise control
                return subprocess.CompletedProcess(command, control[0], control[1], "")
            return subprocess.CompletedProcess(command, 0, normal, "")

        with patch.object(whole, "switches", return_value=[screen, "CM_TEST_ORIGINAL"]), \
             patch.object(subprocess, "run", side_effect=replay), contextlib.redirect_stdout(io.StringIO()):
            return whole.main([mode, str(self.capture)])

    def test_incomplete_control(self):
        for mode in ("check", "scan"):
            for control in (subprocess.TimeoutExpired("replay", 1), (-11, ""), (0, ""),
                            (0, FINAL + "relaxed import digest: 3333\n"),
                            (0, "relaxed import digest: 3333\nstate digest outside the stacks: 1234\n"),
                            (0, FINAL + "relaxed import digest: invalid\nstate digest outside the stacks: 1234\n"),
                            (1, FINAL + "relaxed import digest: 3333\nstate digest outside the stacks: 1234\n")):
                with self.subTest(mode=mode, control=control):
                    self.assertEqual(self.verdict(mode, control), 1)

    def test_screen_exception_cannot_hide_changed_or_missing_writes(self):
        (self.capture / "imports.gz").touch()
        changed = FINAL + "relaxed import digest: abcd\nstate digest outside the stacks: 4321\n"
        for mode in ("check", "scan"):
            self.assertEqual(self.verdict(mode, (0, changed)), 1)
            self.assertEqual(self.verdict(mode, (0, changed + "written digest: ff over 42 bytes\n")), 1)
            self.assertEqual(self.verdict(mode, (0, changed + "written digest: ef over 42 bytes\n")), 0)

    def test_complete_control(self):
        for mode in ("check", "scan"):
            with self.subTest(mode=mode):
                different = (0, FINAL + "relaxed import digest: abcd\nstate digest outside the stacks: 4321\n")
                identical = (0, FINAL + "relaxed import digest: abcd\nstate digest outside the stacks: 1234\n")
                self.assertEqual(self.verdict(mode, different), 0)
                # scan can inspect a capture which never opens the news screen.
                self.assertEqual(self.verdict(mode, identical), int(mode == "check"))


if __name__ == "__main__":
    unittest.main()
