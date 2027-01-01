"""A sweep must not report a stale capture, a timeout or a differing C++ run as a pass."""
import contextlib
import io
import os
from pathlib import Path
import stat
import tempfile
import unittest
from unittest import mock

import replay_sweep

# Stands in for cm-world-replay: each capture's files say what each mode does.
# The original charges 5 instructions and the C++ 4, unless a behaviour says otherwise.
FAKE = """#!/bin/sh
capture=$1
if [ -n "$CM_FAKE_ORIGINAL" ]; then behaviour=$(cat "$capture/original"); instructions=5
else
  behaviour=$(cat "$capture/rewrite"); instructions=4
  case " $* " in *" --timing "*) [ -f "$capture/production" ] && behaviour=$(cat "$capture/production");; esac
fi
case "$behaviour" in
  pass) echo 'census 0x100 3'; echo 'census 0x200 0'; echo "{\\"run\\":0,\\"instructions\\":$instructions,\\"nativeCalls\\":7}";;
  same) echo '{"run":0,"instructions":5,"nativeCalls":7}';;
  calls) echo '{"run":0,"instructions":4,"nativeCalls":8}';;
  silent) ;;
  diverge) echo 'First divergence: native import order' >&2; exit 1;;
  hang) sleep 30;;
esac
"""


class ReplaySweepTests(unittest.TestCase):
    def setUp(self):
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        self.binary = self.root / "replay"
        self.binary.write_text(FAKE)
        self.binary.chmod(self.binary.stat().st_mode | stat.S_IXUSR)
        (self.root / "adapter.cpp").write_text('std::getenv("CM_FAKE_ORIGINAL")')
        patcher = mock.patch.object(replay_sweep, "NATIVE", self.root)
        patcher.start()
        self.addCleanup(patcher.stop)

    def capture(self, name, original, rewrite, production=None):
        path = self.root / name
        path.mkdir()
        (path / "capture.txt").write_text("")
        (path / "original").write_text(original)
        (path / "rewrite").write_text(rewrite)
        if production: (path / "production").write_text(production)
        return path

    def sweep(self, *arguments):
        output = io.StringIO()
        with contextlib.redirect_stdout(output):
            status = replay_sweep.main([*arguments, "--binary", str(self.binary), "--timeout", "2"])
        return status, output.getvalue()

    def pair(self, original, rewrite, production=None):
        return self.sweep("pair", "CM_FAKE_ORIGINAL", "--captures", str(self.capture("c", original, rewrite, production)))

    def test_legacy_ui_is_explicit_and_independent_of_register_checks(self):
        flag = "--legacy-session-ui"
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            self.sweep("pair", "CM_FAKE_ORIGINAL", flag)
        capture = str(self.capture("legacy", "pass", "pass"))
        with mock.patch.object(replay_sweep, "replay", wraps=replay_sweep.replay) as runs:
            self.assertEqual(self.sweep("pair", "CM_FAKE_ORIGINAL", flag, "--captures", capture)[0], 0)
            self.assertEqual([call.args[2] for call in runs.call_args_list], [(flag,), (flag,), ("--timing", flag)])
            runs.reset_mock()
            self.assertEqual(self.sweep("census", "entries", "--relaxed", flag, "--captures", capture)[0], 0)
            self.assertEqual(runs.call_args.args[2], ("--census", "entries", "--relax", flag))
            runs.reset_mock()
            self.assertEqual(self.sweep("pair", "CM_FAKE_ORIGINAL", "--captures", capture)[0], 0)
            self.assertTrue(all(flag not in call.args[2] for call in runs.call_args_list))

    def test_all_runs_passing_with_different_instructions_match(self):
        status, output = self.pair("pass", "pass")
        self.assertEqual(status, 0)
        self.assertIn("MATCH=1 STALE=0 SAME=0 DIFFERS=0 TIMEOUT=0", output)

    def test_a_failing_rewrite_differs_and_fails_the_sweep(self):
        status, output = self.pair("pass", "diverge")
        self.assertEqual(status, 1)
        self.assertIn("DIFFERS", output)
        self.assertIn("native import order", output)

    def test_a_production_run_failing_alone_differs(self):
        status, output = self.pair("pass", "pass", "diverge")
        self.assertEqual(status, 1)
        self.assertIn("production: native import order", output)

    def test_different_native_calls_are_a_note_because_they_are_diagnostics(self):
        status, output = self.pair("pass", "calls")
        self.assertEqual(status, 0)
        self.assertIn("native calls 7 and 8", output)

    def test_an_equal_instruction_count_is_not_a_match(self):
        status, output = self.pair("same", "same")
        self.assertEqual(status, 1)
        self.assertIn("MATCH=0 STALE=0 SAME=1", output)

    def test_a_capture_failing_on_the_original_is_stale_and_gives_no_match(self):
        status, output = self.pair("diverge", "pass")
        self.assertEqual(status, 1)
        self.assertIn("MATCH=0 STALE=1", output)

    def test_a_stale_capture_beside_a_match_does_not_fail_the_sweep(self):
        status, output = self.sweep("pair", "CM_FAKE_ORIGINAL", "--captures", str(self.capture("good", "pass", "pass")),
                                    str(self.capture("old", "diverge", "pass")))
        self.assertEqual(status, 0)
        self.assertIn("MATCH=1 STALE=1", output)

    def test_a_timeout_on_any_side_is_never_a_pass(self):
        for name, sides in (("a", ("hang", "pass")), ("b", ("pass", "hang")), ("c", ("pass", "pass", "hang"))):
            status, output = self.sweep("pair", "CM_FAKE_ORIGINAL", "--captures", str(self.capture(name, *sides)))
            self.assertEqual(status, 1)
            self.assertIn("TIMEOUT=1", output)
            self.assertIn("MATCH=0", output)

    def test_a_missing_final_line_is_not_a_match(self):
        status, output = self.pair("silent", "silent")
        self.assertEqual(status, 1)
        self.assertIn("no final line", output)

    def test_a_missing_production_final_line_is_not_a_match(self):
        status, output = self.pair("pass", "pass", "silent")
        self.assertEqual(status, 1)
        self.assertIn("no final line", output)

    def test_a_path_that_is_not_a_capture_is_refused_rather_than_stale(self):
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()) as error:
            self.sweep("pair", "CM_FAKE_ORIGINAL", "--captures", str(self.root / "missing"))
        self.assertIn("is not a capture", error.getvalue())

    def test_a_printed_name_can_be_passed_back_from_the_project_root(self):
        self.assertEqual(replay_sweep.label(replay_sweep.ROOT / ".local/benchmarks/ui/x"), ".local/benchmarks/ui/x")

    def test_a_variable_nothing_reads_is_refused(self):
        with self.assertRaisesRegex(SystemExit, "CM_TYPO_ORIGINAL is not read"):
            self.sweep("pair", "CM_TYPO_ORIGINAL", "--captures", str(self.capture("c", "pass", "pass")))

    def test_an_exported_variable_does_not_reach_the_cpp_side(self):
        with mock.patch.dict(os.environ, {"CM_FAKE_ORIGINAL": "1"}):
            status, output = self.pair("pass", "pass")
        self.assertEqual(status, 0)
        self.assertIn("5 and 4 instructions", output)

    def test_a_state_switch_must_be_reported_once_on_the_original_only(self):
        switch = "CM_AOT_RNG_ORIGINAL"
        selected = f"original state route: {switch}\n"
        other = "original state route: CM_AOT_DATE_ORIGINAL\n"
        capture = self.capture("c", "pass", "pass")
        for reports, expected in (((selected, "", ""), "MATCH"), (("", "", ""), "DIFFERS"),
                                  ((other, "", ""), "DIFFERS"), ((selected * 2, "", ""), "DIFFERS"),
                                  ((selected, other, ""), "DIFFERS"), ((selected, "", selected), "DIFFERS")):
            runs = [(0, report + f'{{"run":0,"instructions":{count},"nativeCalls":7}}')
                    for report, count in zip(reports, (5, 4, 4))]
            with self.subTest(reports=reports), mock.patch.object(replay_sweep, "replay", side_effect=runs) as replay, \
                 mock.patch.dict(os.environ, {"CM_FAKE_ORIGINAL": "1", switch: "1"}):
                verdict, note = replay_sweep.pair(self.binary, capture, switch, 10)
                self.assertEqual(verdict, expected, note)
                for i, call in enumerate(replay.call_args_list):
                    env = call.kwargs["environment"] if "environment" in call.kwargs else call.args[3]
                    self.assertNotIn("CM_FAKE_ORIGINAL", env)
                    self.assertEqual(switch in env, i == 0)

    def test_strict_pair_also_requires_complete_matching_writes_with_a_transcript(self):
        capture = self.capture("c", "pass", "pass")
        (capture / "imports.gz").touch()
        good = "written digest: ab over 42 bytes\n"
        wrong = "written digest: ab over 43 bytes\n"
        for writes, expected in (((good, good, good), "MATCH"), (("", good, good), "STALE"),
                                 ((good, wrong, good), "DIFFERS"), ((good, good, ""), "DIFFERS"),
                                 ((good, good, good + wrong), "DIFFERS")):
            runs = [(0, report + f'{{"run":0,"instructions":{count},"nativeCalls":7}}')
                    for report, count in zip(writes, (5, 4, 4))]
            with self.subTest(writes=writes), mock.patch.object(replay_sweep, "replay", side_effect=runs):
                verdict, note = replay_sweep.pair(self.binary, capture, "CM_FAKE_ORIGINAL", 10)
                self.assertEqual(verdict, expected, note)

    def test_census_lists_only_entries_reached_and_says_when_it_cannot_tell(self):
        entries = self.root / "entries"
        entries.write_text("0x100\n0x200\n")
        reached = self.capture("reached", "pass", "pass")
        broken = self.capture("broken", "pass", "diverge")
        status, output = self.sweep("census", str(entries), "--captures", str(reached), str(broken))
        self.assertEqual(status, 0)
        self.assertIn("complete; 0x100=3", output)
        self.assertNotIn("0x200=", output)
        self.assertIn("failed: native import order; entries unknown", output)
        self.assertIn("2 captures: 1 complete, 1 reach an entry", output)

    def test_census_fails_on_a_timeout_or_when_nothing_completes(self):
        entries = self.root / "entries"
        entries.write_text("0x100\n")
        self.assertEqual(self.sweep("census", str(entries), "--captures", str(self.capture("h", "pass", "hang")))[0], 1)
        self.assertEqual(self.sweep("census", str(entries), "--captures", str(self.capture("d", "pass", "diverge")))[0], 1)
        status, output = self.sweep("census", str(entries), "--captures", str(self.capture("s", "pass", "silent")))
        self.assertEqual(status, 1)
        self.assertIn("missing or invalid final line; entries unknown", output)

    def test_captures_finds_nested_ones_and_needs_a_capture_file(self):
        root = self.root / "project"
        for path in (".local/benchmarks/ui/kept", ".local/benchmarks/world/group/0", ".local/performance/x/captures/y"):
            (root / path).mkdir(parents=True)
            (root / path / "capture.txt").write_text("")
        (root / ".local/benchmarks/ui/skipped").mkdir()
        self.assertEqual([path.name for path in replay_sweep.captures(root)], ["kept", "0", "y"])



class CountedRouteTests(unittest.TestCase):
    variable = "CM_AOT_RECORD_LIST_ORIGINAL"
    entries = (0x10738d10, 0x10738e00, 0x10738e30, 0x10738e60, 0x10738f50, 0x10738ff0, 0x10739010)

    def output(self, original=False, count=9, instructions=77):
        output = f"original state route: {self.variable}\n" if original else ""
        for i, entry in enumerate(self.entries):
            n = count if i == 1 else 0
            cpp = 0 if original else n
            output += (f"route count: record_list {entry:#x} cpp={cpp} returned={cpp} "
                       f"original={n-cpp} profile=0 exits=0\n")
        return output + RelaxedVerdictTests.run_output(instructions)[1]

    def compare(self, old=None, cpp=None, production=None, *, relaxed=True):
        outputs = (old or self.output(True), cpp or self.output(), production or self.output())
        with mock.patch.object(replay_sweep, "replay", side_effect=[(0, s) for s in outputs]) as runs:
            result = replay_sweep.pair(None, Path("unused"), self.variable, 10, relaxed, verify_routes=True)
            for call in runs.call_args_list:
                self.assertEqual(call.args[2][-2:], ("--route-counts", "record_list"))
            return result

    def test_observed_calls_prove_execution_with_equal_instruction_counts(self):
        for relaxed in (False, True):
            verdict, note = self.compare(relaxed=relaxed)
            self.assertEqual(verdict, "MATCH")
            self.assertIn("9 calls across 1/7 entries", note)

    def test_empty_family_is_never_evidence(self):
        empty = self.output(count=0)
        self.assertEqual(self.compare(self.output(True, 0), empty, empty)[0], "SAME")

    def test_untrusted_reports_cannot_upgrade_a_pair(self):
        good = self.output()
        for bad in (good.replace("cpp=9", "cpp=0"), good.replace("returned=9", "returned=8"),
                    good.replace("original=0", "original=1"), good.replace("profile=0", "profile=1"),
                    good.replace("exits=0", "exits=1"), good.replace("record_list", "zipdir"),
                    good.replace("0x10738e00", "0x10738d10"), good.replace("0x10738e00", "0x10738e04"),
                    good.replace("cpp=9", "cpp=-9"), good.split("\n", 1)[1], self.output(count=8),
                    good.replace("outside the stacks: bb", "outside the stacks: cc")):
            for side in ("cpp", "production"):
                with self.subTest(side=side, bad=bad[:100]):
                    self.assertEqual(self.compare(**{side: bad})[0], "DIFFERS")
        self.assertEqual(self.compare(old=self.output(True).replace("original=9", "original=8"))[0], "DIFFERS")
        self.assertEqual(self.compare(old=self.output(True).replace("cpp=0 returned=0", "cpp=1 returned=1"))[0],
                         "DIFFERS")

    def test_different_instruction_counts_still_require_the_counters(self):
        bad = self.output(instructions=78).replace("route count:", "ignored:")
        self.assertEqual(self.compare(cpp=bad)[0], "DIFFERS")

    def test_screen_object_reports(self):
        import area_audit
        import guio_audit
        for family, audit in (("area", area_audit), ("guio", guio_audit)):
            self.assertEqual(replay_sweep.counted_adapter(f"CM_AOT_{family.upper()}_ORIGINAL"),
                             (family, set(audit.ENTRIES)))

    def test_gui_utils_report_includes_all_six_entries(self):
        import gui_utils_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_GUI_UTILS_ORIGINAL"),
                         ("gui_utils", set(gui_utils_audit.ENTRIES)))

    def test_team_award_report_includes_all_fifteen_entries(self):
        import team_award_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_TEAM_AWARD_ORIGINAL"),
                         ("team_award", set(team_award_audit.ENTRIES)))

    def test_award_base_report_includes_all_six_entries(self):
        import award_base_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_AWARD_BASE_ORIGINAL"),
                         ("award_base", set(award_base_audit.ENTRIES)))

    def test_award_screens_report_includes_all_seventeen_entries(self):
        import award_screens_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_AWARD_SCREENS_ORIGINAL"),
                         ("award_screens", set(award_screens_audit.ENTRIES)))

    def test_transfer_rule_base_report_includes_all_entries(self):
        import transfer_rule_base_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_TRANSFER_RULE_BASE_ORIGINAL"),
                         ("transfer_rule_base", set(transfer_rule_base_audit.ENTRIES)))

    def test_national_transfer_rules_report_includes_all_entries(self):
        import national_transfer_rules_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_NATIONAL_TRANSFER_RULES_ORIGINAL"),
                         ("national_transfer_rules", set(national_transfer_rules_audit.ENTRIES)))

    def test_player_search_report_includes_all_entries(self):
        import player_search_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_PLAYER_SEARCH_ORIGINAL"),
                         ("player_search", set(player_search_audit.ENTRIES)))

    def test_menubar_report_includes_all_entries(self):
        import menubar_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_MENUBAR_ORIGINAL"),
                         ("menubar", set(menubar_audit.ENTRIES)))

    def test_menu_quit_requires_the_same_nonlocal_exit(self):
        adapter = ("menubar", {0x102a54b0})
        jump = "route transfer: menubar 0x102a54b0 call=9 cause=longjmp pc=0x1076f374 lr=0x1076f374 sp=0x700ffe10\n"
        base = "route count: menubar 0x102a54b0 "
        old = base + "cpp=0 returned=0 original=9 profile=0 exits=0\n"
        new = base + "cpp=9 returned=8 original=0 profile=0 exits=1\n"

        def verify(a, b, c):
            return replay_sweep.verify_counts(adapter, (0, a), (0, b), (0, c), "")[0]

        self.assertEqual(verify(jump + old, jump + new, jump + new), "MATCH")
        end = jump.replace("longjmp", "end").replace("1076f374", "10bf7b70").replace("lr=0x10bf7b70", "lr=0x10770150")
        self.assertEqual(verify(end + old, end + new, end + new), "MATCH")
        self.assertEqual(verify(end + old, end + new, jump + new), "DIFFERS")
        self.assertEqual(verify(end + old, end.replace("10770150", "10770154") + new, end + new), "DIFFERS")
        normal = new.replace("returned=8", "returned=9").replace("exits=1", "exits=0")
        self.assertEqual(verify(old, normal, normal), "MATCH")
        self.assertEqual(verify(old, new, new), "DIFFERS")
        self.assertEqual(verify(jump + old, jump + normal, jump + new), "DIFFERS")
        self.assertEqual(verify(jump + old, jump + new, jump + new.replace("exits=1", "exits=2")), "DIFFERS")
        for bad in ("", jump + jump, jump.replace("700ffe10", "700ffd10"), jump.replace("call=9", "call=8"),
                    jump.replace("1076f374", "1076f378"), jump.replace("102a54b0", "102a83a0")):
            with self.subTest(report=bad):
                self.assertEqual(verify(bad + old, jump + new, jump + new), "DIFFERS")
                self.assertEqual(verify(jump + old, bad + new, jump + new), "DIFFERS")
                self.assertEqual(verify(jump + old, jump + new, bad + new), "DIFFERS")
        for bad in (jump + jump, jump.replace("call=9", "call=8"), jump.replace("1076f374", "1076f378"),
                    jump.replace("700ffe10", "00000000"), jump.replace("menubar", "other")):
            self.assertEqual(verify(bad + old, bad + new, bad + new), "DIFFERS")

    def test_tournament_awards_report_includes_all_nine_entries(self):
        import tournament_awards_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_TOURNAMENT_AWARDS_ORIGINAL"),
                         ("tournament_awards", set(tournament_awards_audit.ENTRIES)))

    def test_domestic_awards_report_includes_all_national_entries(self):
        import domestic_awards_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_DOMESTIC_AWARDS_ORIGINAL"),
                         ("domestic_awards", set(domestic_awards_audit.ENTRIES)))

    def test_press_news_report_includes_all_press_entries(self):
        import press_news_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_PRESS_NEWS_ORIGINAL"),
                         ("press_news", set(press_news_audit.ENTRIES)))

    def test_staff_records_report_includes_all_staff_entries(self):
        import staff_records_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_STAFF_RECORDS_ORIGINAL"),
                         ("staff_records", set(staff_records_audit.ENTRIES)))

    def test_year_award_report_includes_all_nine_entries(self):
        import year_award_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_YEAR_AWARD_ORIGINAL"),
                         ("year_award", set(year_award_audit.ENTRIES)))

    def test_month_award_report_includes_all_nine_entries(self):
        import month_award_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_MONTH_AWARD_ORIGINAL"),
                         ("month_award", set(month_award_audit.ENTRIES)))

    def test_month_ratings_report_includes_all_nine_entries(self):
        import month_ratings_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_MONTH_RATINGS_ORIGINAL"),
                         ("month_ratings", set(month_ratings_audit.ENTRIES)))

    def test_year_ratings_report_includes_all_sixteen_entries(self):
        import year_ratings_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_YEAR_RATINGS_ORIGINAL"),
                         ("year_ratings", set(year_ratings_audit.ENTRIES)))

    def test_file_llist_report_includes_all_six_entries(self):
        import file_llist_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_FILE_LLIST_ORIGINAL"),
                         ("file_llist", set(file_llist_audit.ENTRIES)))

    def test_file_open_report_includes_both_helpers(self):
        import file_open_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_FILE_OPEN_ORIGINAL"),
                         ("file_open", set(file_open_audit.ENTRIES)))

    def test_setup_report_requires_every_competition_callback_and_both_index_entries(self):
        import setup_audit
        adapter = replay_sweep.counted_adapter("CM_AOT_SETUP_ORIGINAL")
        self.assertEqual(adapter, ("setup", set(setup_audit.Production.ENTRIES)))
        lines = [f"route count: setup {pc:#x} cpp=0 returned=0 original=0 profile=0 exits=0"
                 for pc in sorted(adapter[1])]
        full = (0, "\n".join(lines))
        partial = (0, "\n".join(lines[:-1]))
        self.assertEqual(replay_sweep.verify_counts(adapter, full, full, full, "")[0], "SAME")
        self.assertEqual(replay_sweep.verify_counts(adapter, full, full, partial, "")[0], "DIFFERS")

    def test_calendar_report_includes_the_shared_startup(self):
        import host_country_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_HOST_COUNTRY_ORIGINAL"),
                         ("host_country", set(host_country_audit.ENTRIES)))
        import stadium_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_STADIUM_ORIGINAL"),
                         ("stadium", set(stadium_audit.ENTRIES)))
        import match_attendance_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_MATCH_ATTENDANCE_ORIGINAL"),
                         ("match_attendance", set(match_attendance_audit.ENTRIES)))
        import fixture_filter_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_FIXTURE_FILTER_ORIGINAL"),
                         ("fixture_filter", set(fixture_filter_audit.ENTRIES)))
        import ruling_body_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_RULING_BODY_ORIGINAL"),
                         ("ruling_body", set(ruling_body_audit.ENTRIES)))
        import record_utils_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_RECORD_UTILS_ORIGINAL"),
                         ("record_utils", set(record_utils_audit.ENTRIES)))
        import linked_text_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_LINKED_TEXT_ORIGINAL"),
                         ("linked_text", set(linked_text_audit.ENTRIES)))
        import officials_manager_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_OFFICIALS_MANAGER_ORIGINAL"),
                         ("officials_manager", set(officials_manager_audit.ENTRIES)))
        import key_nation_audit
        self.assertEqual(replay_sweep.counted_adapter("CM_AOT_KEY_NATION_ORIGINAL"),
                         ("key_nation", set(key_nation_audit.ENTRIES)))

    def test_unregistered_counter_is_rejected(self):
        with self.assertRaisesRegex(SystemExit, "No entry counters"):
            replay_sweep.counted_adapter("CM_AOT_RNG_ORIGINAL")


class RelaxedVerdictTests(unittest.TestCase):
    @staticmethod
    def run_output(instructions, imports="aa", outside="bb", end=None):
        lines = [f"relaxed import digest: {imports}", f"state digest: 11 over 9 bytes", f"state digest outside the stacks: {outside}"]
        if end:
            lines.append(f"relaxed end state differs from the capture: {end}")
        lines.append(f'{{"run":0,"instructions":{instructions},"nativeCalls":7}}')
        return 0, "\n".join(lines)

    def verdict(self, **rewrite):
        original = self.run_output(5, end="memory at 0x10")
        changed = self.run_output(4, **{"end": "memory at 0x10", **rewrite})
        return replay_sweep.relaxed_verdict(original, changed, changed)

    def test_equal_digests_and_end_state_match(self):
        verdict, note = self.verdict()
        self.assertEqual(verdict, "MATCH")
        self.assertIn("memory at 0x10", note)

    def test_each_differing_result_differs(self):
        for rewrite in ({"imports": "ab"}, {"outside": "bc"}, {"end": "memory at 0x20"}, {"end": None}):
            with self.subTest(rewrite=rewrite):
                self.assertEqual(self.verdict(**rewrite)[0], "DIFFERS")

    def test_recorded_writes_are_required_even_when_memory_matches(self):
        def run(count, digest):
            status, output = self.run_output(count)
            return status, output + (f"\nwritten digest: {digest}" if digest else "")

        original = run(5, "ff over 42 bytes")
        good = run(4, "ff over 42 bytes")
        missing = run(5, None)
        self.assertEqual(replay_sweep.relaxed_verdict(missing, missing, missing, transcript=True)[0], "STALE")
        self.assertEqual(replay_sweep.relaxed_verdict(original, good, good, transcript=True)[0], "MATCH")
        for value in ("fe over 42 bytes", "ff over 43 bytes", None):
            bad = run(4, value)
            for pair in ((bad, good), (good, bad)):
                self.assertEqual(replay_sweep.relaxed_verdict(original, *pair, transcript=True)[0], "DIFFERS")

    def test_an_original_without_digests_is_stale(self):
        original = (0, '{"run":0,"instructions":5,"nativeCalls":7}')
        self.assertEqual(replay_sweep.relaxed_verdict(original, self.run_output(4), self.run_output(4))[0], "STALE")

    def test_a_failing_rewrite_still_differs(self):
        failing = (1, "First divergence: native import PC at 0x1")
        self.assertEqual(replay_sweep.relaxed_verdict(self.run_output(5), failing, self.run_output(4))[0], "DIFFERS")


if __name__ == "__main__":
    unittest.main()
