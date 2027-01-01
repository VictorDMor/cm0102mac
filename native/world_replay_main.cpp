// Replays a captured world operation (a recruitment pass, a daily transition)
// from its initial snapshot to its captured end, checks the end state against
// the capture, and prints one JSON line per run. Used for world-processing
// benchmarks and for checking rewrites against the generated reference.
//
// cm-world-replay <capture> [runs] [--write-expected <path>] [--flip <address>]
//                 [--profile <samples>] [--timing] [--match-phases]
//   <capture>         directory with initial.snapshot, expected.snapshot and,
//                     when the operation calls the OS, imports.gz; a season
//                     capture (capture.txt "days=N", recorded by the app with
//                     CM_AOT_SEASON_REFERENCE) runs to its final day boundary
//   --write-expected  save the first run's end state instead of checking it,
//                     to re-reference a capture after a deliberate change to
//                     the reference
//   --flip            invert one byte of guest memory before the run and put
//                     it back afterwards, so only its effect on the run can
//                     fail the end-state check (shows the check fails when it
//                     should)
//   --timing          skip the recorded RNG state writes instead of checking
//                     each (checking needs a memory observer, which switches
//                     C++ owners to their observed paths), and use hardware
//                     bounds as the game does (CM_AOT_EXACT_BOUNDS=1 keeps the
//                     exact check); the end state is still checked
//   --profile         sample the guest PC and its return addresses every
//                     millisecond of CPU time, over all runs, into one file;
//                     tools/guest_profile.py charges them to original routines
//   --match-phases    in cm-world-replay-phases, with --timing: aggregate phases without
//                     activating the guest sampler or changing native routing;
//                     advance includes the other phases (do not sum all rows)
//   --check-club-control
//                     compare club_control::human_controlled with the original
//                     0x1014c2e0 for every club of the initial snapshot and
//                     several arguments, then exit; --check-club-control-shifted
//                     asks the C++ version about the next club instead, which
//                     must fail (shows the comparison can fail)
//   --scramble-stack <seed>
//                     with --stack-audit: overwrite every freed frame with
//                     pseudo-random bytes, and list every end-state byte that
//                     differs instead of stopping at the first (CM_STACK_SCRAMBLE_*
//                     in stack_audit.hpp choose the reads; --write-expected also
//                     saves the scrambled end state)
//   --check-routines <first> [<every>]
//                     run the C++ tactics, MAIN.CPP, PLAYER_STATS.CPP and
//                     SHORTLIST_MANAGER.CPP routines (tactics_routines.inc,
//                     main_program_routines.inc, player_stats_routines.inc,
//                     shortlist_manager_routines.inc),
//                     also those the generator has not hooked yet, and compare
//                     each with its generated original at its first <first>
//                     calls and then one in <every> (routine_check.hpp); stops
//                     at the first difference; 0 runs them unchecked
//   --only <entry>[,<entry>...]
//                     with --check-routines: run and check only these C++
//                     routines (others the generator has not hooked keep
//                     their generated originals)
//   --check-routines-corrupted <first> [<every>]
//                     as above, but spoils one byte of the first checked
//                     call's rewrite result, which must fail
//   --strict-volatile with --check-routines: also compare r0, r3, r11, r12,
//                     XER and CTR at return (r4-r10 and CR always are), to
//                     locate a leftover that later reaches memory
//   --compare-f1      with --check-routines: also compare f1 for routines
//                     that do not return it (an operation capture ending at
//                     their return compares it)
//   --synthetic <file>
//                     with --check-routines: synthetic calls of tactics
//                     routines no capture reaches, compared like checked calls
//                     (routine_check.hpp SyntheticCall gives the file's format)
//   --census <file>   count the calls of each entry listed in <file> (one
//                     hex address per line) that pass through the dispatcher
//                     (tools/tactics_audit.py --entries lists the tactics system)
//   --stack-audit     list the original's reads of stack it left uninitialised
//                     (values earlier calls left behind; see stack_audit.hpp);
//                     owners take their observed paths, so the run is slower
//   --match-sharing   list what each background match reads and writes outside
//                     itself and what other matches wrote of it (match_sharing.hpp);
//                     reported even when the replay stops early
//   --advance-on-worker
//                     run every call of the match engine's advance (0x101d3f60) on a second execution
//                     context and host thread over the same guest memory (guest_worker.hpp), the caller
//                     waiting; with --state-digest the result must equal a run without it
//   --club-sharing    what the daily shortlist calls of two clubs share (club_sharing.hpp); the report is
//                     printed on the way out, and the register comparison at imports is relaxed
//   --worker-stack    as --advance-on-worker, on the worker's own guest stack: what the engine leaves below
//                     the stack pointer stays there, so compare the digest outside the stacks
//   --worker-heap     as --worker-stack, with the worker's scratch heap too: blocks have other addresses, so
//                     the register comparison at imports is relaxed and the evidence is the replay's RNG check
//   --route-counts <family>  print per-entry original, C++ and profile counts after the replay
//   --state-digest    print a digest of the mapped guest memory and the registers when the run ends,
//                     also when it ends early
//   --stack-audit-all as --stack-audit, listing every site, offset and writer
//                     (the per-reader leftover contract needs all of them)
//   --legacy-session-ui  rebuild the Nov 24 sidebar, holiday delay and news controls for old sessions.
//                     Independent of --relax. Never turns on debugging features.
//   --relax           compare nothing at imports but their order: what each import observed goes into an
//                     import digest printed at the end, and a difference from the capture's end state is printed,
//                     not fatal. A season capture then runs past the point where strict inputs stop it (ref-week
//                     replays its whole week), and an original/C++ pair compares the digests of both runs
//                     (tools/replay_sweep.py pair --relaxed). Nothing is compared with the recording but the order.
//   --expected <snapshot>
//                     compare the end state with this snapshot (another run's --write-expected) rather than
//                     the capture's
//   --live-diff       list every live byte that differs from the expected end state, by allocation (at most 40
//                     shown), rather than stopping at the first
//   --relax-trace <file>
//                     as --relax, writing one line per import (index, PC, name, its inputs' hash, digest after it, instructions).
//                     Each run starts its own digest and restarts the index at zero.
#include "list_search.hpp"
#include "main_thread.hpp"
#include "match_replay.hpp"
#include "match_phase_timing.hpp"
#include "match_speed.hpp"
#include "match_turbo.hpp"
#include "guest_profiler.hpp"
#include "compat/replay/original_routes.hpp"
#include "compat/replay/session_ui.hpp"
#include "compat/replay/checks/route_counts.hpp"
#include "compat/replay/checks/menu_exit.hpp"
#include "season_reference.hpp"
#include "semantic_io_checks.hpp"
#include "stack_audit.hpp"
#include "match_sharing.hpp"
#include "guest_worker.hpp"
#include "club_sharing.hpp"
#include "routine_check.hpp"
#include "tactics_adapter.hpp"
#include "main_program_adapter.hpp"
#include "player_stats_adapter.hpp"
#include "club_history_adapter.hpp"
#include "club_records_adapter.hpp"
#include "match_pl_adapter.hpp"
#include "match_eng_adapter.hpp"
#include "league_engine_adapter.hpp"
#include "cup_engine_adapter.hpp"
#include "match_official_adapter.hpp"
#include "match_stats_adapter.hpp"
#include "weather_adapter.hpp"
#include "comp_stats_adapter.hpp"
#include "fix_man_adapter.hpp"
#include "qsort4x_adapter.hpp"
#include "date_adapter.hpp"
#include "game_config_adapter.hpp"
#include "bra_reg_central_adapter.hpp"
#include "bra_reg_parana_adapter.hpp"
#include "bra_reg_gaucho_adapter.hpp"
#include "european_cup_adapter.hpp"
#include "media_adapter.hpp"
#include "utils_adapter.hpp"
#include "file_screens_adapter.hpp"
#include "inter_amer_cup_adapter.hpp"
#include "pol_cup_adapter.hpp"
#include "euro_champ_qual_adapter.hpp"
#include "oceania_nations_adapter.hpp"
#include "news_adapter.hpp"
#include "news_screens_adapter.hpp"
#include "contract_screens_adapter.hpp"
#include "dispute_adapter.hpp"
#include "award_manager_adapter.hpp"
#include "award_shortlist_adapter.hpp"
#include "siprint_adapter.hpp"
#include "database_adapter.hpp"
#include "match_man_adapter.hpp"
#include "manager_manager_adapter.hpp"
#include "transfer_offer_unit_adapter.hpp"
#include "transfer_manager_native_adapter.hpp"
#include "injury_unit_adapter.hpp"
#include "finance_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "fog_of_war_adapter.hpp"
#include "comp_adapter.hpp"
#include "league_base_adapter.hpp"
#include "cup_base_adapter.hpp"
#include "comp_util_adapter.hpp"
#include "player_regen_adapter.hpp"
#include "game_unit_adapter.hpp"
#include "font_engine_adapter.hpp"
#include "font_cpp_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "assertion_adapter.hpp"
#include "display_adapter.hpp"
#include "discipline_adapter.hpp"
#include "cup_stage_adapter.hpp"
#include "db_files_adapter.hpp"
#include "international_awards_adapter.hpp"
#include "nation_awards_adapter.hpp"
#include "fifa_rankings_adapter.hpp"
#include "cash_adapter.hpp"
#include "awol_adapter.hpp"
#include "transfer_screens_adapter.hpp"
#include "screen_manager_adapter.hpp"
#include "contract_manager_adapter.hpp"
#include "shortlist_manager_adapter.hpp"
#include "club_control.hpp"
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <optional>
#include <sys/time.h>
#include <csignal>

using namespace cm::aot;

namespace {
// Every club of the snapshot against the original, with and without the
// option checks, with r6 null, the club's own manager and the managers of
// the clubs humans control (which differ from most clubs' own).
int check_club_control(const State& initial, bool shifted) {
    const auto r2 = std::uint32_t(initial.r<4>(8));
    const auto word = [&](std::uint32_t address) { return std::uint32_t(initial.memory.read<4>(address)); };
    const auto clubs = word(word(r2 - 0x7be8)), count = word(word(r2 - 0x7b50));
    unsigned compared = 0, controlled = 0, errors = 0, mismatches = 0;
    // The original only reads (its writes are in the error reports, which are
    // left to it), so one copy of the state serves every call.
    auto s = cm::semantic_io_checks::clone(initial);
    s->budget = UINT64_MAX;
    const auto sp = std::uint32_t(s->r<4>(4)) - 0x400;
    std::vector<std::uint32_t> human_managers;
    for (std::uint32_t index = 0; index < count && human_managers.size() < 3; ++index)
        if (const auto club = clubs + index * 0x248, manager = word(club + 0x90);
            manager && club_control::human_controlled(initial, club, 1, 1, 0, 0).value_or(false))
            human_managers.push_back(manager);
    for (std::uint32_t index = 0; index + (shifted ? 1 : 0) < count; ++index) {
        const auto club = clubs + index * 0x248;
        for (std::uint32_t r4 : {0u, 1u}) for (std::uint32_t r5 : {0u, 1u}) for (std::uint32_t r7 : {0u, 1u})
            for (std::uint32_t r6 : [&] { auto values = human_managers; values.push_back(0); values.push_back(word(club + 0x90)); return values; }()) {
                const auto native = club_control::human_controlled(initial, club + (shifted ? 0x248 : 0), r4, r5, r6, r7);
                if (!native) { ++errors; continue; }
                s->wr<4>(12, club); s->wr<4>(16, r4); s->wr<4>(20, r5); s->wr<4>(24, r6); s->wr<4>(28, r7);
                s->wr<4>(4, sp);
                s->wr<4>(4128, return_sentinel); s->pc = 0x1014c2e0;
                run_until(*s, return_sentinel);
                const bool original = std::int8_t(s->r<4>(12)) != 0;
                ++compared; controlled += original;
                if (original != *native && ++mismatches <= 10)
                    std::cerr << "club " << hex_address(club) << " r4=" << r4 << " r5=" << r5 << " r6=" << hex_address(r6)
                              << " r7=" << r7 << " original=" << original << " native=" << *native << '\n';
            }
    }
    std::cout << "club control: " << compared << " compared, " << controlled << " controlled, " << errors
              << " left to the original, " << mismatches << " mismatches\n";
    return mismatches || !compared || !controlled ? 1 : 0;
}
std::optional<std::string> capture_field(const std::filesystem::path& capture, std::string_view name) {
    std::ifstream report(capture / "capture.txt");
    for (std::string line; std::getline(report, line);)
        if (line.starts_with(name) && line.size() > name.size() && line[name.size()] == '=') return line.substr(name.size() + 1);
    return std::nullopt;
}
}

int replay_main(int argc, char** argv) {
    // Outside the try: a replay that stops early (the reference week's last screen does not replay) still reports what it checked.
    std::optional<RoutineChecker> checker;
    try {
        if (argc < 2) throw std::runtime_error("Usage: cm-world-replay <capture> [runs] [--write-expected <path>] [--flip <address>]");
        const std::filesystem::path capture = argv[1];
        unsigned runs = 1;
        std::optional<std::filesystem::path> write_expected, expected_file;
        bool live_diff = false;
        bool legacy_ui = false;
        std::optional<std::uint32_t> flip;
        std::optional<std::filesystem::path> profile;
        std::unique_ptr<std::FILE, decltype(&std::fclose)> relaxed_trace(nullptr, &std::fclose);
        bool timing = false, relaxed = false, match_sharing = false, club_sharing = false, advance_on_worker = false, worker_stack = false, worker_heap = false, state_digest = false, match_phases = false, stack_audit = false, stack_audit_all = false, club_control_check = false, club_control_shifted = false;
        std::optional<std::uint64_t> scramble;
        const replay::RouteCounts* counts = nullptr;
        bool checker_corrupted = false;
        std::optional<std::set<std::uint32_t>> only;
        bool strict_volatile = false, compare_f1 = false;
        static std::vector<SyntheticCall> synthetic;
        static unsigned synthetic_differences = 0;
        static std::map<std::uint32_t, std::uint64_t> census;
        // --snapshot-at 0xENTRY#N FILE: writes the state at the Nth dispatch of ENTRY (a saved runtime snapshot, the format
        // cm-match-replay and the checkers' --world load) and exits; a check harness starts there.
        static std::uint32_t snapshot_entry = 0;
        static unsigned snapshot_nth = 1, snapshot_seen = 0;
        static std::optional<std::filesystem::path> snapshot_file;
        for (int i = 2; i < argc; ++i) {
            const std::string_view option(argv[i]);
            if (option == "--write-expected" && i + 1 < argc) write_expected = argv[++i];
            else if (option == "--expected" && i + 1 < argc) expected_file = argv[++i];
            else if (option == "--live-diff") live_diff = true;
            else if (option == "--flip" && i + 1 < argc) flip = std::uint32_t(std::stoul(argv[++i], nullptr, 0));
            else if (option == "--profile" && i + 1 < argc) profile = argv[++i];
            else if (option == "--timing") timing = true;
            else if (option == "--legacy-session-ui") legacy_ui = true;
            else if (option == "--match-phases") match_phases = true;
            else if (option == "--stack-audit") stack_audit = true;
            else if (option == "--match-sharing") match_sharing = true;
            else if (option == "--club-sharing") club_sharing = true;
            else if (option == "--advance-on-worker") advance_on_worker = true;
            else if (option == "--worker-stack") advance_on_worker = worker_stack = true;
            else if (option == "--worker-heap") advance_on_worker = worker_stack = worker_heap = true;
            else if (option == "--state-digest") state_digest = true;
            else if (option == "--route-counts" && i + 1 < argc) counts = &replay::route_counts(argv[++i]);
            else if (option == "--relax") relaxed = true;
            else if (option == "--relax-trace" && i + 1 < argc) {
                relaxed = true;
                if (relaxed_trace) throw std::runtime_error("Only one --relax-trace file is supported");
                relaxed_trace.reset(std::fopen(argv[++i], "w"));
                if (!relaxed_trace) throw std::runtime_error("cannot write the relaxed import trace");
            }
            else if (option == "--stack-audit-all") stack_audit = stack_audit_all = true;
            else if (option == "--scramble-stack" && i + 1 < argc) { scramble = std::stoull(argv[++i], nullptr, 0); stack_audit = true; }
            else if (option == "--check-club-control") club_control_check = true;
            else if (option == "--check-club-control-shifted") club_control_check = club_control_shifted = true;
            else if ((option == "--check-routines" || option == "--check-routines-corrupted") && i + 1 < argc) {
                const auto first = std::stoull(argv[++i]);
                std::uint64_t every = 0;
                if (i + 1 < argc && std::string_view(argv[i + 1]).find_first_not_of("0123456789") == std::string_view::npos)
                    every = std::stoull(argv[++i]);
                checker.emplace([&only](std::uint32_t entry) { return !only || only->contains(entry); }, first, every);
                checker_corrupted = option == "--check-routines-corrupted";
            }
            else if (option == "--only" && i + 1 < argc) {
                only.emplace();
                std::istringstream list(argv[++i]);
                for (std::string item; std::getline(list, item, ',');) only->insert(std::uint32_t(std::stoul(item, nullptr, 16)));
            }
            else if (option == "--strict-volatile") strict_volatile = true;
            else if (option == "--compare-f1") compare_f1 = true;
            else if (option == "--synthetic" && i + 1 < argc) synthetic = read_synthetic_calls(argv[++i]);
            else if (option == "--snapshot-at" && i + 2 < argc) {
                const std::string spec = argv[++i];
                snapshot_file = argv[++i];
                const auto mark = spec.find('#');
                snapshot_entry = std::uint32_t(std::stoul(spec.substr(0, mark), nullptr, 0));
                snapshot_nth = mark == std::string::npos ? 1 : unsigned(std::stoul(spec.substr(mark + 1)));
                if (!snapshot_nth) throw std::runtime_error("--snapshot-at counts dispatches from 1");
                std::filesystem::remove(*snapshot_file);  // a missing file afterwards means the dispatch was not reached
            }
            else if (option == "--census" && i + 1 < argc) {
                std::ifstream list(argv[++i]);
                for (std::string line; std::getline(list, line);)
                    if (!line.empty()) census[std::uint32_t(std::stoul(line, nullptr, 16))] = 0;
                if (census.empty()) throw std::runtime_error("The census list is empty");
            }
            else if (!option.starts_with("--")) runs = unsigned(std::stoul(argv[i]));
            else throw std::runtime_error("Unknown option " + std::string(option));
        }
        if (!runs) throw std::runtime_error("At least one run is needed");
        if (match_phases && !CM_MATCH_PHASE_TIMING)
            throw std::runtime_error("--match-phases needs the cm-world-replay-phases diagnostic target");
        if (match_phases && (!timing || profile || checker || stack_audit || flip || !census.empty()))
            throw std::runtime_error("--match-phases requires --timing without sampler/checker/audit/census/flip options");
        if (checker) {
            checker->corrupt_first = checker_corrupted;
            checker->strict_volatile = strict_volatile;
            checker->compare_f1 = compare_f1;
            routine_checker = &*checker;
            dispatch_probe = [](State& s) {
                return awol_dispatch_probe(s) || database_dispatch_probe(s) || match_man_dispatch_probe(s) || manager_manager_dispatch_probe(s) || transfer_offer_unit_dispatch_probe(s) || transfer_manager_native_dispatch_probe(s) || injury_unit_dispatch_probe(s) || finance_dispatch_probe(s) || human_manager_dispatch_probe(s) || fog_of_war_dispatch_probe(s) || comp_dispatch_probe(s) || league_base_dispatch_probe(s) || cup_base_dispatch_probe(s) || comp_util_dispatch_probe(s) || player_regen_dispatch_probe(s) || game_unit_dispatch_probe(s) || font_engine_dispatch_probe(s) || font_cpp_dispatch_probe(s) || graph_carbon_dispatch_probe(s) || assertion_dispatch_probe(s) || display_dispatch_probe(s) || discipline_dispatch_probe(s) || bra_reg_central_dispatch_probe(s) || bra_reg_parana_dispatch_probe(s) || bra_reg_gaucho_dispatch_probe(s) || european_cup_dispatch_probe(s) || media_dispatch_probe(s) || utils_dispatch_probe(s) || file_screens_dispatch_probe(s) || siprint_dispatch_probe(s) || cup_stage_dispatch_probe(s) || db_files_dispatch_probe(s) || match_pl_dispatch_probe(s) || match_eng_dispatch_probe(s) || tactics_dispatch_probe(s) || main_program_dispatch_probe(s) || player_stats_dispatch_probe(s) || club_history_dispatch_probe(s) || club_records_dispatch_probe(s) || league_engine_dispatch_probe(s) || cup_engine_dispatch_probe(s) || match_official_dispatch_probe(s) || match_stats_dispatch_probe(s) || weather_dispatch_probe(s) || comp_stats_dispatch_probe(s) || fix_man_dispatch_probe(s) || qsort4x_dispatch_probe(s) || date_dispatch_probe(s) || game_config_dispatch_probe(s) || transfer_screens_dispatch_probe(s) || dispute_dispatch_probe(s) || award_manager_dispatch_probe(s) || award_shortlist_dispatch_probe(s) || international_awards_dispatch_probe(s) || nation_awards_dispatch_probe(s) || cash_dispatch_probe(s) || fifa_rankings_dispatch_probe(s) || news_dispatch_probe(s) || news_screens_dispatch_probe(s) || inter_amer_cup_dispatch_probe(s) || euro_champ_qual_dispatch_probe(s) || pol_cup_dispatch_probe(s) || oceania_nations_dispatch_probe(s) || screen_manager_dispatch_probe(s) || contract_manager_dispatch_probe(s) ||
                       shortlist_manager_dispatch_probe(s);
            };
            if (!synthetic.empty())
                dispatch_probe = [](State& s) {
                    // Each synthetic call runs in the family that lists its target.
                    synthetic_differences += run_synthetic_calls(s, synthetic,
                        [](State& t, std::uint32_t entry) {
                            (main_program_lists(entry)        ? main_program_run_original
                             : screen_manager_lists(entry)    ? screen_manager_run_original
                             : transfer_screens_lists(entry)  ? transfer_screens_run_original
                             : cash_lists(entry)              ? cash_run_original
                             : awol_lists(entry)              ? awol_run_original
                             : fifa_rankings_lists(entry)     ? fifa_rankings_run_original
                             : database_lists(entry) ? database_run_original
                             : match_man_lists(entry) ? match_man_run_original
                             : manager_manager_lists(entry) ? manager_manager_run_original
                             : transfer_offer_unit_lists(entry) ? transfer_offer_unit_run_original
                             : transfer_manager_native_lists(entry) ? transfer_manager_native_run_original
                             : injury_unit_lists(entry) ? injury_unit_run_original
                             : finance_lists(entry) ? finance_run_original
                             : human_manager_lists(entry) ? human_manager_run_original
                             : fog_of_war_lists(entry) ? fog_of_war_run_original
                             : comp_lists(entry) ? comp_run_original
                             : league_base_lists(entry) ? league_base_run_original
                             : cup_base_lists(entry) ? cup_base_run_original
                             : comp_util_lists(entry) ? comp_util_run_original
                             : player_regen_lists(entry) ? player_regen_run_original
                             : game_unit_lists(entry) ? game_unit_run_original
                             : font_engine_lists(entry) ? font_engine_run_original
                             : font_cpp_lists(entry) ? font_cpp_run_original
                             : graph_carbon_lists(entry) ? graph_carbon_run_original
                             : assertion_lists(entry) ? assertion_run_original
                             : display_lists(entry) ? display_run_original
                             : discipline_lists(entry) ? discipline_run_original
                             : siprint_lists(entry) ? siprint_run_original
                             : cup_stage_lists(entry) ? cup_stage_run_original
                             : db_files_lists(entry) ? db_files_run_original
                             : international_awards_lists(entry) ? international_awards_run_original
                             : nation_awards_lists(entry)      ? nation_awards_run_original
                             : award_manager_lists(entry)      ? award_manager_run_original
                             : award_shortlist_lists(entry)    ? award_shortlist_run_original
                             : dispute_lists(entry)           ? dispute_run_original
                             : news_lists(entry)              ? news_run_original
                             : news_screens_lists(entry)      ? news_screens_run_original
                             : contract_screens_lists(entry)  ? contract_screens_run_original
                             : oceania_nations_lists(entry)   ? oceania_nations_run_original
                             : inter_amer_cup_lists(entry)    ? inter_amer_cup_run_original
                             : euro_champ_qual_lists(entry)   ? euro_champ_qual_run_original
                             : pol_cup_lists(entry)           ? pol_cup_run_original
                             : league_engine_lists(entry)     ? league_engine_run_original
                             : cup_engine_lists(entry)        ? cup_engine_run_original
                             : match_official_lists(entry)    ? match_official_run_original
                             : match_stats_lists(entry)       ? match_stats_run_original
                             : weather_lists(entry)           ? weather_run_original
                             : comp_stats_lists(entry)        ? comp_stats_run_original
                             : fix_man_lists(entry)           ? fix_man_run_original
                             : qsort4x_lists(entry) ? qsort4x_run_original
                             : date_lists(entry) ? date_run_original
                             : game_config_lists(entry) ? game_config_run_original
                             : bra_reg_central_lists(entry)   ? bra_reg_central_run_original
                             : bra_reg_parana_lists(entry)   ? bra_reg_parana_run_original
                             : bra_reg_gaucho_lists(entry)   ? bra_reg_gaucho_run_original
                             : european_cup_lists(entry)      ? european_cup_run_original
                             : media_lists(entry)             ? media_run_original
                             : utils_lists(entry)             ? utils_run_original
                             : file_screens_lists(entry)      ? file_screens_run_original
                             : match_pl_lists(entry)          ? match_pl_run_original
                             : match_eng_lists(entry)         ? match_eng_run_original
                             : club_records_lists(entry)      ? club_records_run_original
                             : club_history_lists(entry)      ? club_history_run_original
                             : contract_manager_lists(entry)  ? contract_manager_run_original
                             : player_stats_lists(entry)      ? player_stats_run_original
                             : shortlist_manager_lists(entry) ? shortlist_manager_run_original
                                                              : tactics_run_original)(t, entry);
                        },
                        [](State& t, std::uint32_t entry) {
                            (main_program_lists(entry)        ? main_program_run_rewrite
                             : screen_manager_lists(entry)    ? screen_manager_run_rewrite
                             : transfer_screens_lists(entry)  ? transfer_screens_run_rewrite
                             : cash_lists(entry)              ? cash_run_rewrite
                             : awol_lists(entry)              ? awol_run_rewrite
                             : fifa_rankings_lists(entry)     ? fifa_rankings_run_rewrite
                             : database_lists(entry) ? database_run_rewrite
                             : match_man_lists(entry) ? match_man_run_rewrite
                             : manager_manager_lists(entry) ? manager_manager_run_rewrite
                             : transfer_offer_unit_lists(entry) ? transfer_offer_unit_run_rewrite
                             : transfer_manager_native_lists(entry) ? transfer_manager_native_run_rewrite
                             : injury_unit_lists(entry) ? injury_unit_run_rewrite
                             : finance_lists(entry) ? finance_run_rewrite
                             : human_manager_lists(entry) ? human_manager_run_rewrite
                             : fog_of_war_lists(entry) ? fog_of_war_run_rewrite
                             : comp_lists(entry) ? comp_run_rewrite
                             : league_base_lists(entry) ? league_base_run_rewrite
                             : cup_base_lists(entry) ? cup_base_run_rewrite
                             : comp_util_lists(entry) ? comp_util_run_rewrite
                             : player_regen_lists(entry) ? player_regen_run_rewrite
                             : game_unit_lists(entry) ? game_unit_run_rewrite
                             : font_engine_lists(entry) ? font_engine_run_rewrite
                             : font_cpp_lists(entry) ? font_cpp_run_rewrite
                             : graph_carbon_lists(entry) ? graph_carbon_run_rewrite
                             : assertion_lists(entry) ? assertion_run_rewrite
                             : display_lists(entry) ? display_run_rewrite
                             : discipline_lists(entry) ? discipline_run_rewrite
                             : siprint_lists(entry) ? siprint_run_rewrite
                             : cup_stage_lists(entry) ? cup_stage_run_rewrite
                             : db_files_lists(entry) ? db_files_run_rewrite
                             : international_awards_lists(entry) ? international_awards_run_rewrite
                             : nation_awards_lists(entry)      ? nation_awards_run_rewrite
                             : award_manager_lists(entry)      ? award_manager_run_rewrite
                             : award_shortlist_lists(entry)    ? award_shortlist_run_rewrite
                             : dispute_lists(entry)           ? dispute_run_rewrite
                             : news_lists(entry)              ? news_run_rewrite
                             : news_screens_lists(entry)      ? news_screens_run_rewrite
                             : contract_screens_lists(entry)  ? contract_screens_run_rewrite
                             : oceania_nations_lists(entry)   ? oceania_nations_run_rewrite
                             : inter_amer_cup_lists(entry)    ? inter_amer_cup_run_rewrite
                             : euro_champ_qual_lists(entry)   ? euro_champ_qual_run_rewrite
                             : pol_cup_lists(entry)           ? pol_cup_run_rewrite
                             : league_engine_lists(entry)     ? league_engine_run_rewrite
                             : cup_engine_lists(entry)        ? cup_engine_run_rewrite
                             : match_official_lists(entry)    ? match_official_run_rewrite
                             : match_stats_lists(entry)       ? match_stats_run_rewrite
                             : weather_lists(entry)           ? weather_run_rewrite
                             : comp_stats_lists(entry)        ? comp_stats_run_rewrite
                             : fix_man_lists(entry)           ? fix_man_run_rewrite
                             : qsort4x_lists(entry) ? qsort4x_run_rewrite
                             : date_lists(entry) ? date_run_rewrite
                             : game_config_lists(entry) ? game_config_run_rewrite
                             : bra_reg_central_lists(entry)   ? bra_reg_central_run_rewrite
                             : bra_reg_parana_lists(entry)   ? bra_reg_parana_run_rewrite
                             : bra_reg_gaucho_lists(entry)   ? bra_reg_gaucho_run_rewrite
                             : european_cup_lists(entry)      ? european_cup_run_rewrite
                             : media_lists(entry)             ? media_run_rewrite
                             : utils_lists(entry)             ? utils_run_rewrite
                             : file_screens_lists(entry)      ? file_screens_run_rewrite
                             : match_pl_lists(entry)          ? match_pl_run_rewrite
                             : match_eng_lists(entry)         ? match_eng_run_rewrite
                             : club_records_lists(entry)      ? club_records_run_rewrite
                             : club_history_lists(entry)      ? club_history_run_rewrite
                             : contract_manager_lists(entry)  ? contract_manager_run_rewrite
                             : player_stats_lists(entry)      ? player_stats_run_rewrite
                             : shortlist_manager_lists(entry) ? shortlist_manager_run_rewrite
                                                              : tactics_run_rewrite)(t, entry);
                        },
                        routine_checker && routine_checker->strict_volatile);
                    return awol_dispatch_probe(s) || database_dispatch_probe(s) || match_man_dispatch_probe(s) || manager_manager_dispatch_probe(s) || transfer_offer_unit_dispatch_probe(s) || transfer_manager_native_dispatch_probe(s) || injury_unit_dispatch_probe(s) || finance_dispatch_probe(s) || human_manager_dispatch_probe(s) || fog_of_war_dispatch_probe(s) || comp_dispatch_probe(s) || league_base_dispatch_probe(s) || cup_base_dispatch_probe(s) || comp_util_dispatch_probe(s) || player_regen_dispatch_probe(s) || game_unit_dispatch_probe(s) || font_engine_dispatch_probe(s) || font_cpp_dispatch_probe(s) || graph_carbon_dispatch_probe(s) || assertion_dispatch_probe(s) || display_dispatch_probe(s) || discipline_dispatch_probe(s) || bra_reg_central_dispatch_probe(s) || bra_reg_parana_dispatch_probe(s) || bra_reg_gaucho_dispatch_probe(s) || european_cup_dispatch_probe(s) || media_dispatch_probe(s) || utils_dispatch_probe(s) || file_screens_dispatch_probe(s) || siprint_dispatch_probe(s) || cup_stage_dispatch_probe(s) || db_files_dispatch_probe(s) || match_pl_dispatch_probe(s) || match_eng_dispatch_probe(s) || tactics_dispatch_probe(s) || main_program_dispatch_probe(s) || player_stats_dispatch_probe(s) || club_history_dispatch_probe(s) || club_records_dispatch_probe(s) || league_engine_dispatch_probe(s) || cup_engine_dispatch_probe(s) || match_official_dispatch_probe(s) || match_stats_dispatch_probe(s) || weather_dispatch_probe(s) || comp_stats_dispatch_probe(s) || fix_man_dispatch_probe(s) || qsort4x_dispatch_probe(s) || date_dispatch_probe(s) || game_config_dispatch_probe(s) || transfer_screens_dispatch_probe(s) || dispute_dispatch_probe(s) || award_manager_dispatch_probe(s) || award_shortlist_dispatch_probe(s) || international_awards_dispatch_probe(s) || nation_awards_dispatch_probe(s) || cash_dispatch_probe(s) || fifa_rankings_dispatch_probe(s) || news_dispatch_probe(s) || news_screens_dispatch_probe(s) || inter_amer_cup_dispatch_probe(s) || euro_champ_qual_dispatch_probe(s) || pol_cup_dispatch_probe(s) || oceania_nations_dispatch_probe(s) || screen_manager_dispatch_probe(s) || contract_manager_dispatch_probe(s) ||
                       shortlist_manager_dispatch_probe(s);
                };
        }
        if (snapshot_file) {
            if (checker || !census.empty()) throw std::runtime_error("--snapshot-at runs alone");
            dispatch_probe = [](State& s) {
                if (s.pc == snapshot_entry && ++snapshot_seen == snapshot_nth) {
                    save_runtime_snapshot(s, *snapshot_file);
                    std::cout << "snapshot of dispatch #" << snapshot_nth << " of " << hex_address(snapshot_entry) << " written to "
                              << snapshot_file->string() << std::endl;
                    std::_Exit(0);
                }
                return false;
            };
        }
        if (!census.empty()) {
            if (checker) throw std::runtime_error("--census and --check-routines are separate runs");
            dispatch_probe = [](State& s) {
                if (const auto found = census.find(s.pc); found != census.end()) ++found->second;
                return false;
            };
        }
        initialize_native_match_speed();
        set_native_list_search_index(true);
        set_match_turbo_enabled(true);
        auto initial = std::make_unique<State>(), expected = std::make_unique<State>();
        load_match_snapshot(*initial, capture / "initial.snapshot");
        load_match_snapshot(*expected, expected_file ? *expected_file : capture / "expected.snapshot");
        if (club_control_check) return check_club_control(*initial, club_control_shifted);
        // A sort capture starts at its routine's entry rather than its saved PC.
        if (const auto entry = capture_field(capture, "entry")) initial->pc = std::uint32_t(std::stoul(*entry, nullptr, 16));
        const auto days = capture_field(capture, "days");
        // A session capture (automation "capture start/stop") ends where its
        // transcript does; a season capture at its final day boundary.
        const bool session = capture_field(capture, "session") == "1";
        if (legacy_ui && !session) throw std::runtime_error("--legacy-session-ui requires a session capture");
        const bool season = (days && std::stoul(*days) > 0) || session;
        if (season && !std::filesystem::exists(capture / "imports.gz"))
            throw std::runtime_error("A season capture needs its imports.gz transcript");
        if (flip) initial->memory.write<1>(*flip, initial->memory.read<1>(*flip) ^ 0xff);
        const bool transcript = std::filesystem::exists(capture / "imports.gz");
        if (profile) guest_profiler::reset(4000000);
        for (unsigned run = 0; run < runs; ++run) {
            replay::MenuExit menu_exit;
            auto state = cm::semantic_io_checks::clone(*initial);
            if (counts && counts->family == "menubar") menu_exit.observe(*state);
            if (legacy_ui) replay_session_ui(*state).legacy = true;
            state->budget = UINT64_MAX;
            select_original_routes(*state, false, &std::cerr);
            // Timing measures the game's mode: hardware bounds (a stray access
            // stops the process). Checked replays keep exact bounds.
            if (timing && !stack_audit && !flip && !profile && !checker && !std::getenv("CM_AOT_EXACT_BOUNDS"))
                state->memory.use_hardware_bounds();
            if (transcript) {
                if (session) open_session_replay(capture, timing);
                else if (timing) open_timing_replay(capture); else open_operation_replay(capture);
                seed_season_replay(*state);
                if (session) begin_session_replay(*state);
                // Closing a transcript restores strict mode. Apply the requested policy to every run.
                if (relaxed || match_sharing || club_sharing || worker_heap) season_replay_relax_import_inputs();
                season_replay_trace_relaxed_imports(relaxed_trace.get());
            }
            std::optional<StackAudit> audit;
            // A capture whose last screen does not replay ends in an exception: the listing made up to there is
            // printed on the way out all the same (as the sharing report is), marked as partial.
            bool audit_reported = false;
            struct AuditOnExit {
                std::optional<StackAudit>& audit; bool& reported; bool& all;
                ~AuditOnExit() {
                    if (!audit || reported) return;
                    try { std::cerr << "stack audit of a replay that did not reach its end:\n"; audit->report(std::cerr, all); }
                    catch (const std::exception& failure) { std::cerr << "stack audit report failed: " << failure.what() << '\n'; }
                }
            } audit_on_exit{audit, audit_reported, stack_audit_all};
            if (stack_audit) {
                if (scramble) audit.emplace(*state, *scramble); else audit.emplace(*state);
                state->memory.date_observer = audit->observer();
            }
            // Reports on the way out too: a capture's last screen may not replay.
            struct SharingRun {
                std::optional<MatchSharing> sharing;
                State* state = nullptr;
                ~SharingRun() {
                    if (!sharing) return;
                    dispatch_probe = nullptr;
                    state->memory.date_observer = nullptr;
                    sharing->report(std::cerr);
                }
            } sharing_run;
            static MatchSharing* active_sharing = nullptr;
            if (match_sharing) {
                if (stack_audit || dispatch_probe) throw std::runtime_error("--match-sharing runs alone");
                sharing_run.sharing.emplace(*state);
                sharing_run.state = state.get();
                active_sharing = &*sharing_run.sharing;
                state->memory.date_observer = active_sharing->observer();
                dispatch_probe = [](State& s) { active_sharing->probe(s); return false; };
            }
            // --club-sharing: the same for the clubs' daily shortlist calls (club_sharing.hpp).
            struct ClubRun {
                std::optional<ClubSharing> sharing;
                State* state = nullptr;
                ~ClubRun() {
                    if (!sharing) return;
                    dispatch_probe = nullptr;
                    shortlist_candidate_hook = nullptr;
                    if (state) state->memory.date_observer = nullptr;
                    try { sharing->report(std::cout); } catch (const std::exception& failure) { std::cerr << "club sharing report failed: " << failure.what() << '\n'; }
                }
            } club_run;
            static ClubSharing* active_club_sharing = nullptr;
            if (club_sharing) {
                if (stack_audit || dispatch_probe) throw std::runtime_error("--club-sharing runs alone");
                club_run.sharing.emplace(*state);
                club_run.state = state.get();
                active_club_sharing = &*club_run.sharing;
                state->memory.date_observer = active_club_sharing->observer();
                dispatch_probe = [](State& s) { active_club_sharing->probe(s); return false; };
                shortlist_candidate_hook = [](State&, int phase) { active_club_sharing->candidate(phase); };
            }
            std::optional<GuestWorker> worker;   // before the digest, which reads its count on the way out
            struct DigestRun {
                State* state = nullptr;
                GuestWorker* worker = nullptr;
                ~DigestRun() {
                    if (!state) return;
                    try { print(); } catch (const std::exception& failure) { std::cerr << "state digest failed: " << failure.what() << '\n'; }
                }
                void print() const {
                    // The second digest leaves the guest stacks out (the game's and the workers', 0x70000000 up):
                    // what a call on a worker's own stack can be compared on.
                    std::uint64_t digest = UINT64_C(14695981039346656037), bytes = 0, outside = digest;
                    const auto mix = [&](const std::uint8_t* data, std::size_t size, bool stack) {
                        for (std::size_t n = 0; n < size; ++n) digest = (digest ^ data[n]) * UINT64_C(0x100000001b3);
                        if (!stack) for (std::size_t n = 0; n < size; ++n) outside = (outside ^ data[n]) * UINT64_C(0x100000001b3);
                        bytes += size;
                    };
                    for (const auto& [start, size] : state->memory.mapped_ranges()) {
                        const auto copy = state->memory.copy_out(start, size);
                        mix(copy.data(), copy.size(), start >= 0x70000000 && start < 0x80000000);
                    }
                    mix(state->registers.data(), state->registers.size(), false);
                    std::cerr << "state digest: " << std::hex << digest << std::dec << " over " << bytes << " bytes; pc "
                              << hex_address(state->pc) << "; instructions " << state->executed << "; native calls "
                              << state->native_calls << "; worker calls " << (worker ? worker->calls() : 0)
                              << "; scratch heap in use " << (worker ? worker->scratch_in_use() : 0) << '\n';
                    std::cerr << "state digest outside the stacks: " << std::hex << outside << std::dec << '\n';
                }
            } digest_run;
            static GuestWorker* active_worker = nullptr;
            static State* worker_main = nullptr;
            struct WorkerProbe { bool on = false; ~WorkerProbe() { if (on) dispatch_probe = nullptr; } } worker_probe;
            if (advance_on_worker) {
                if (dispatch_probe) throw std::runtime_error("--advance-on-worker runs alone");
                worker.emplace(*state, worker_stack ? std::optional<unsigned>(0) : std::nullopt, worker_heap);
                active_worker = &*worker; worker_main = state.get();
                dispatch_probe = [](State& s) {
                    if (&s != worker_main || s.pc != 0x101d3f60) return false;
                    active_worker->call(std::uint32_t(s.r<4>(4128)));
                    return true;
                };
                worker_probe.on = true;
            }
            if (state_digest) { digest_run.state = state.get(); digest_run.worker = worker ? &*worker : nullptr; }
            const auto executed = state->executed, calls = state->native_calls;
            // A replay mismatch can throw before the ordinary stop below.
            // Stop sampling before unwinding destroys the sampled State.
            struct ProfileStop {
                bool enabled;
                ~ProfileStop() { if (enabled) guest_profiler::stop(); }
            } profile_stop{profile.has_value()};
            if (profile) guest_profiler::start(*state);
            std::optional<match_phase_timing::Recorder> phases;
            if (match_phases) phases.emplace();
            const auto begin = std::chrono::steady_clock::now();
            const auto cpu = std::clock();
            try {
            if (season) {
                bool complete = false;
                try { cm::aot::run(*state); } catch (const SeasonReplayComplete&) { complete = true; }
                if (!complete) throw std::runtime_error("The replay ended before the end of its capture");
            } else {
                run_until(*state, expected->pc);
            }
            } catch (const std::exception& failure) {
                // Where the guest stood: the PC of the current straight-line run and its link register.
                std::cerr << "replay stopped at pc " << hex_address(state->pc) << " lr " << hex_address(std::uint32_t(state->r<4>(cm::aot::guest::reg::lr))) << '\n';
                throw;
            }
            if (profile) guest_profiler::stop();
            state->memory.leave_hardware_bounds();
            const auto wall = std::chrono::duration<double>(std::chrono::steady_clock::now() - begin).count();
            const auto cpu_seconds = double(std::clock() - cpu) / CLOCKS_PER_SEC;
            if (phases) { phases->report(std::cerr); phases.reset(); }
            if (transcript) { require_season_replay_eof(); close_season_replay(); }
            if (counts) {
                menu_exit.report(*state, season, std::cout);
                counts->report(*state, std::cout);
            }
            state->memory.observer = nullptr;
            if (audit) { state->memory.date_observer = nullptr; audit->report(std::cerr, stack_audit_all); audit_reported = true; }
            // The flipped byte itself is excluded; only its effects on the run count.
            if (flip) state->memory.write<1>(*flip, expected->memory.read<1>(*flip));
            if (scramble || live_diff) {
                // Every live byte that differs (the stack below the final SP is dead).
                const auto sp = std::uint32_t(expected->r<4>(4));
                std::uint64_t differing = 0;
                std::map<std::uint32_t, std::uint64_t> by_allocation;
                for (const auto& [start, size] : expected->memory.mapped_ranges()) {
                    const auto a = expected->memory.copy_out(start, size), b = state->memory.copy_out(start, size);
                    for (std::size_t i = 0; i < a.size(); ++i) {
                        const auto at = start + std::uint32_t(i);
                        if (a[i] == b[i] || (at >= 0x70000000 && at < sp)) continue;
                        ++differing;
                        auto allocation = expected->allocated.upper_bound(at);
                        std::uint32_t owner = at;
                        if (allocation != expected->allocated.begin() && at - std::prev(allocation)->first < std::prev(allocation)->second)
                            owner = std::prev(allocation)->first;
                        if (++by_allocation[owner] == 1 && by_allocation.size() <= 40)
                            std::cerr << "differs at " << hex_address(at) << " (allocation " << hex_address(owner) << ") expected="
                                      << unsigned(a[i]) << " actual=" << unsigned(b[i]) << '\n';
                    }
                }
                std::cerr << differing << " live bytes differ, in " << by_allocation.size() << " allocations or places\n";
                // Saved too when asked, to compare the bytes past the first of each allocation.
                if (write_expected) save_runtime_snapshot(*state, *write_expected);
            } else if (write_expected) {
                save_runtime_snapshot(*state, *write_expected);
                std::cerr << "Wrote " << write_expected->string() << '\n';
            } else if (const auto difference = compare_operation_states(*expected, *state); !difference.empty()) {
                if (!relaxed) throw std::runtime_error(difference);
                std::cerr << "relaxed end state differs from the capture: " << difference << '\n';
            }
            if (relaxed) std::cerr << "relaxed import digest: " << std::hex << season_replay_import_digest() << std::dec << '\n';
            if (transcript) {
                const auto [digest, bytes] = season_replay_written_digest();
                std::cerr << "written digest: " << std::hex << digest << std::dec << " over " << bytes << " bytes\n";
            }
            std::cout << std::setprecision(9) << "{\"run\":" << run << ",\"wall\":" << wall << ",\"cpu\":" << cpu_seconds
                      << ",\"instructions\":" << state->executed - executed << ",\"nativeCalls\":" << state->native_calls - calls
                      << "}" << std::endl;
            if (write_expected) break;
        }
        if (relaxed_trace && (std::ferror(relaxed_trace.get()) || std::fflush(relaxed_trace.get())))
            throw std::runtime_error("cannot finish the relaxed import trace");
        if (profile) guest_profiler::write(*profile);
        for (const auto& [entry, calls] : census) std::cout << "census " << hex_address(entry) << ' ' << calls << '\n';
        if (checker) {
            std::uint64_t checked = 0, calls = 0;
            for (const auto& [entry, totals] : checker->totals()) {
                checked += totals.checked; calls += totals.calls;
                std::cerr << "routine " << hex_address(entry) << ": " << totals.calls << " calls, " << totals.checked
                          << " checked, " << totals.differences << " differ\n";
            }
            std::cout << "routine check: " << checker->totals().size() << " routines, " << calls << " calls, "
                      << checked << " checked, " << checker->differences() << " differ" << std::endl;
            routine_checker = nullptr;
            dispatch_probe = nullptr;
            if (!synthetic.empty()) std::cout << "synthetic calls: " << synthetic.size() << " listed, " << synthetic_calls_made() << " made, "
                                               << synthetic_differences << " differ" << std::endl;
            // A line whose trigger never dispatched checked nothing: a hooked
            // trigger, a wrong from= or an nth past the recording.
            unsigned unmade = 0;
            for (const auto& call : synthetic)
                if (!call.made && ++unmade) std::cerr << "synthetic call never made: " << call.line << '\n';
            if (checker->differences() || synthetic_differences || unmade) return 1;
        }
        return 0;
    } catch (const std::exception& error) {
        close_season_replay();
        std::cerr << error.what() << '\n';
        if (checker) {
            std::uint64_t checked = 0, calls = 0;
            for (const auto& [entry, totals] : checker->totals()) {
                checked += totals.checked; calls += totals.calls;
                std::cerr << "routine " << hex_address(entry) << ": " << totals.calls << " calls, " << totals.checked
                          << " checked, " << totals.differences << " differ (the replay stopped early)\n";
            }
            std::cerr << "routine check (the replay stopped early): " << checker->totals().size() << " routines, " << calls << " calls, "
                      << checked << " checked, " << checker->differences() << " differ" << std::endl;
        }
        return 1;
    }
}

int main(int argc, char** argv) {
    // Exercise the production worker/stack with recorded OS input, without
    // opening AppKit or recording a career. Final state/RNG checks are intact.
    if (argc > 1 && std::string_view(argv[1]) == "--game-thread") {
        try { return cm::aot::run_game_thread([&] { return replay_main(argc - 1, argv + 1); }, cm::aot::service_main_queue); }
        catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
    }
    return replay_main(argc, argv);
}
