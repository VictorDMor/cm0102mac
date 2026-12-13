"""Production discovery must survive moving adapters, rules and UI to subdirectories."""
from pathlib import Path
import tempfile
import unittest

import generation_freshness as fresh
import host_observed
import native_sources
import replay_sweep
import whole_game_equivalence


class NativeSourceTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.native = Path(directory.name)

    def write(self, name, text):
        path = self.native / name
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_text(text)
        return path

    def test_nested_host_and_binding_watch_the_same_points_after_a_move(self):
        self.write("engine/fixtures/dates.hpp", "if (s.pc == 0x10000004) return;")
        self.write("platform/macos/window.cc", "if (0x10000008 != s->pc) return;")
        self.write("ui/news/checksum.cpp", "if (pc == 0x1000000c) return;")
        self.write("compat/host/platform_helper.inc", "if (0x10000010 == pc) return;")
        self.write("bridge/window.mm", "if (s.pc == 0x10000014) return;")
        self.write("league_base_fixtures.hpp", "if (pc != 0x10000018) return;")
        self.write("compat/replay/trace_checks.cpp", "if (pc == 0x10000020) return;")
        self.write("platform/macos/tests/window.mm", "if (pc == 0x10000024) return;")
        self.write("platform/macos/probe_test.cpp", "if (pc == 0x10000028) return;")
        self.write("host/record_history_fixtures.hpp", "if (pc == 0x1000002c) return;")
        host = {0x10000008, 0x1000000c, 0x10000010, 0x10000014}
        production = host | {0x10000004, 0x10000018}
        diagnostics = {0x10000020, 0x10000024, 0x10000028, 0x1000002c}
        self.assertEqual(host_observed.watched_by_host(self.native), host)
        self.assertEqual(fresh.watched_pcs(self.native, False), production)
        self.assertEqual(fresh.watched_pcs(self.native, True), production | diagnostics)

    def test_exclusions_and_symlinks_do_not_expand_the_search(self):
        for directory in ("vendor", "engine/third_party", "generated", "build", ".private", "cmake-build-debug"):
            self.write(directory + "/platform.cpp", 'pc == 0x10000004; std::getenv("CM_OUTSIDE_ORIGINAL");')
        (self.native / "cycle").symlink_to(self.native, target_is_directory=True)
        (self.native / "copy.cpp").symlink_to(self.native / "vendor/platform.cpp")
        self.assertFalse(list(native_sources.source_files(self.native, checks=True)))
        self.assertFalse(native_sources.original_switches(self.native))

    def test_only_literal_route_reads_in_production_are_valid_switches(self):
        binding = self.write("adapter.cpp", '''
            const char* example = "CM_QUOTED_ORIGINAL";
            // std::getenv("CM_COMMENT_ORIGINAL");
            /* getenv("CM_OLD_ORIGINAL"); */
            setenv("CM_WRITE_ORIGINAL", "1", 1);
            std::getenv (
                "CM_MODULE_ORIGINAL" );
            getenv("CM_MODULE_ORIGINAL");
            bool try_modern_owner(State& state, std::uint32_t entry) {
                ++calls; return false;
}
        ''')
        self.write("compat/replay/routes.cpp", 'original_requested("CM_AOT_ONE_ORIGINAL")')
        for name in ("engine/tests/case.cpp", "compat/checks/example.hpp", "module_checks.cpp",
                     "engine/benchmark.cc", "diagnostic_characterization.cpp", "test_routes.cpp"):
            self.write(name, 'std::getenv("CM_TEST_ORIGINAL")')
        destination = self.native / "compat/match/fixtures.cpp"
        destination.parent.mkdir(parents=True)
        for moved in (False, True):
            if moved:
                binding.rename(destination)
            with self.subTest(moved=moved):
                self.assertEqual(fresh.counting_declines(self.native), {"owner"})
                self.assertEqual(whole_game_equivalence.switches(self.native), ["CM_AOT_ONE_ORIGINAL", "CM_MODULE_ORIGINAL"])
                replay_sweep.require_original_variable("CM_MODULE_ORIGINAL", self.native)
                for name in ("TEST", "OLD", "WRITE", "COMMENT", "QUOTED", "TYPO"):
                    with self.assertRaises(SystemExit):
                        replay_sweep.require_original_variable(f"CM_{name}_ORIGINAL", self.native)


if __name__ == "__main__":
    unittest.main()
