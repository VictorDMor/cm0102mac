"""The live listing, fixture eligibility and each invocation's results are separate evidence."""
import contextlib
import io
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import ctest_inventory as ci


def registration(**properties):
    return {"command": ["checker"], "properties": [{"name": k, "value": v} for k, v in properties.items()]}


class InventoryControls(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.name = "sample_equivalence"
        self.members = ci.members(self.name, 2)
        self.spec = {self.name: dict(guards=[[]], shards=2)}
        self.tests = {n: registration() for n in self.members}
        self.tests[self.name] = registration(DEPENDS=self.members[1:-1])

    def rows(self):
        return ci.inventory(self.spec, self.tests, ci.unavailable(self.tests, self.root))

    def test_only_included_fragments_contribute_declarations(self):
        (self.root / "CMakeLists.txt").write_text(
            'if(EXISTS "${DATA}/index")\n    include(engine/discipline.cmake)\nendif()\n')
        for directory in ("engine", "vendor", "tests", "generated"):
            path = self.root / directory
            path.mkdir()
            (path / "discipline.cmake").write_text(f"add_test(NAME {directory}_equivalence COMMAND check)\n")
        actual = ci.declarations(ci.declaration_source(self.root), {"DATA": str(self.root)})
        self.assertEqual(set(actual), {"engine_equivalence"})
        self.assertEqual(actual["engine_equivalence"]["guards"], [["DATA/index"]])
        self.assertIn("discipline_equivalence", ci.declarations(ci.declaration_source(ci.ROOT / "native"),
                                                               {"CM_CHECK_SHARDS": "2"}))

    def test_actual_match_guards_follow_the_configured_root(self):
        source = (ci.ROOT / "native/CMakeLists.txt").read_text()
        cache = {"CM_CHECK_SHARDS": "2", "CM_BENCHMARK_DIR": str(self.root), "CM_MATCH_ENGINE_SNAPSHOT": ""}
        match = self.root / "match/2262"
        match.mkdir(parents=True)
        (match / "initial.snapshot").touch()
        declared = ci.declarations(source, cache)
        rows = ci.inventory(declared, {}, {})
        for name in ("match_man_equivalence", "match_eng_equivalence", "injury_unit_equivalence"):
            self.assertIn("match/2262/match.txt", rows[name]["reason"])
        self.assertIn("world/season-day", rows["match_man_equivalence"]["reason"])
        self.assertIn("CM_MATCH_ENGINE_SNAPSHOT", rows["match_engine_live_equivalence"]["reason"])
        registered = {"match_eng_equivalence": registration()}
        self.assertFalse(ci.inventory(declared, registered, {})["match_eng_equivalence"]["runnable"])
        (match / "match.txt").touch()
        self.assertEqual(ci.declarations(source, cache)["match_eng_equivalence"]["guards"], [[]])

    def test_alternatives_count_once_and_unexplained_absence_stays_visible(self):
        source = '''if(EXISTS "${DIR}/missing")
add_test(NAME first_equivalence COMMAND first)
else()
add_test(NAME first_equivalence COMMAND fallback)
endif()
add_test(NAME ${dynamic}_equivalence COMMAND other)
cm_add_sharded_test(NAME split_equivalence TARGET split SHARDS 3)
'''
        declared = ci.declarations(source, {"DIR": str(self.root)})
        self.assertEqual(set(declared), {"first_equivalence", "split_equivalence"})
        self.assertEqual(declared["split_equivalence"]["shards"], 3)
        self.assertEqual(ci.inventory(declared, {}, {})["first_equivalence"]["reason"], "unresolved registration")

    def test_unbuilt_disabled_missing_input_and_setup(self):
        tests = {"missing": {}, "off": registration(DISABLED=True),
                 "input": {"command": ["checker", str(self.root / "absent")]},
                 "app": {"command": ["Foo.app/Contents/MacOS/example"]},
                 "setup": registration(FIXTURES_SETUP=["files"], FIXTURES_REQUIRED=["base"]),
                 "main": registration(FIXTURES_REQUIRED=["files"]),
                 "out": {"command": ["checker", str(self.root / "shards/example/0.reached")]},
                 "coverage": {"command": ["checker", str(self.root / "sample_coverage.txt")]}}
        self.assertEqual(set(ci.unavailable(tests, self.root)), set(tests) - {"out", "coverage"})

    def test_full_registration_does_not_imply_execution(self):
        row = self.rows()[self.name]
        self.assertTrue(row["registered"] and row["enabled"] and row["runnable"])
        self.assertFalse(row["executed"] or row["passed"])
        self.tests[self.name] = registration(DEPENDS=[self.members[1]])
        self.assertFalse(self.rows()[self.name]["runnable"])
        del self.tests[self.members[1]]
        self.assertIn("unregistered", self.rows()[self.name]["reason"])

    def test_required_names_are_all_or_nothing(self):
        with patch.object(ci.subprocess, "run") as run, contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(ValueError):
                ci.run_required(self.rows(), [])
            self.assertFalse(ci.run_required(self.rows(), [self.name, "absent_equivalence"]))
            self.tests[self.members[1]] = registration(DISABLED=True)
            self.assertFalse(ci.run_required(self.rows(), [self.name]))
            run.assert_not_called()

    def test_incomplete_skipped_and_failed_results(self):
        xml = self.root / "current.xml"
        for state, executed, passed in (("missing", False, False), ("skipped", False, False),
                                        ("failure", True, False), ("error", True, False), ("ok", True, True)):
            rows = self.rows()
            records = []
            for name in self.members:
                if name == self.members[1] and state == "missing":
                    continue
                tag = f"<{state}/>" if name == self.members[1] and state != "ok" else ""
                status = {"failure": "fail", "skipped": "notrun"}.get(state, "run") if tag else "run"
                records.append(f'<testcase name="{name}" status="{status}">{tag}</testcase>')
            xml.write_text("<testsuite>" + "".join(records) + "</testsuite>")
            ci.record_results(rows, [self.name], xml)
            self.assertEqual((rows[self.name]["executed"], rows[self.name]["passed"]), (executed, passed), state)

    def test_ctest_requires_every_record_even_if_aggregate_would_succeed(self):
        # Exercise the real CMake function with a checker that deliberately omits one record.
        source = (ci.ROOT / "native/CMakeLists.txt").read_text()
        start = source.index("function(cm_add_sharded_test)")
        function = source[start:source.index("endfunction()", start) + len("endfunction()")]
        checker = self.root / "checker"
        checker.write_text("""#!/bin/sh
if [ "$1" = "--shard" ]; then
    mkdir -p "$(dirname "$4")"
    if [ "$2" = "0/2" ] || [ -e complete ]; then touch "$4"; fi
fi
exit 0
""")
        checker.chmod(0o755)
        (self.root / "CMakeLists.txt").write_text(f"""cmake_minimum_required(VERSION 3.28)
project(Inventory NONE)
enable_testing()
{function}
cm_add_sharded_test(NAME toy_equivalence TARGET "{checker}" SHARDS 2 REACHED)
""")
        subprocess.run(["cmake", "-S", ".", "-B", "."], cwd=self.root, check=True, capture_output=True)
        command = ["ctest", "--no-tests=error", "-R", "^toy_equivalence$"]
        result = subprocess.run(command, cwd=self.root, capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("1.reached", result.stdout + result.stderr)
        (self.root / "complete").touch()
        subprocess.run(command, cwd=self.root, check=True, capture_output=True)


if __name__ == "__main__":
    unittest.main()
