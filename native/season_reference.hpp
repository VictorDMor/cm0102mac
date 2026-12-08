#pragma once
#include <utility>
#include "aot_runtime.hpp"
#include <cstdio>
#include <optional>
#include <span>
#include <string>

namespace cm::aot {
// Private, versioned diagnostic fixtures; never part of the game's save format.
struct SeasonReplayComplete {};
// Exact identity of the passive RNG-write checker; other observers are not qualified.
bool passive_season_replay_observer(const MemoryObserver* observer) noexcept;
void season_day_boundary(State& state, std::uint32_t pc);
void season_record_import_begin(State& state);
void season_record_import_end(State& state, const char* name = nullptr);
void season_record_callback_begin(State& state, std::uint32_t vector,
                                  std::span<const std::uint32_t> arguments);
void season_record_callback_end(State& state, std::uint32_t result);
bool season_replay_import(State& state, const char* name);
void open_season_replay(const std::filesystem::path& directory, bool semantic_calendar = false);
// A bounded operation (a captured world pass): pure imports such as pow and
// BlockMoveData run live through the bridges and their records are skipped;
// OS imports replay from the transcript. Instruction and native-call counts
// are diagnostics here. The end state is checked by the caller.
void open_operation_replay(const std::filesystem::path& directory);
// Version 2 operation replays check the heap against a model built from the
// recorded heap changes; seed it with the replay's initial state, before
// anything runs.
void seed_season_replay(const State& initial);
// For timing: skip the recorded RNG state writes instead of checking each
// one through a memory observer (an observer also switches C++ owners to
// their observed paths), and skip the heap check before each OS import.
// The caller's end-state check still applies.
void open_timing_replay(const std::filesystem::path& directory);
void close_season_replay();
// Session captures for the automation channel: a directory starts recording
// at the end of the next import; nullopt stops at the next OS import. Returns
// a status line; throws when the request cannot be taken.
std::string season_session_request(const std::optional<std::filesystem::path>& directory);
// A launch capture (CM_AOT_LAUNCH_CAPTURE): a session capture that starts
// before the program's first instruction, so its replay runs main() from its
// entry. Any session capture also ends before ExitToShell, so a launch capture
// that runs until the game quits holds main()'s return. A capture that cannot
// be taken (date diagnostics attached, a used directory) is refused with a
// message on stderr; the game starts anyway.
void season_launch_capture(State& state, const std::filesystem::path& directory);
// The integer argument registers (from r3) an import reads, as the replays
// check them: 8 for an import the bridges do not list.
unsigned import_integer_arguments(std::string_view name);
// Replays a session capture: ends with SeasonReplayComplete at the OS import
// the capture stopped before.
void open_session_replay(const std::filesystem::path& directory, bool timing);
// After seed_season_replay, on the State that runs the session.
void begin_session_replay(State& state);
// In a forked child (native/routine_check.cpp): read the transcript through a
// file offset of its own.
void season_replay_after_fork();
// A synthetic call (routine_check.hpp) runs on its own stack with its own
// arguments: its imports must still come in the recorded order, but their
// input registers and the instruction counts are not compared. The original
// and the rewrite get the same recorded outputs, and the inputs each import
// observes go into a digest the two runs must share.
void season_replay_relax_import_inputs();
std::uint64_t season_replay_import_digest();
// FNV-1a over the bytes, count, fork and position of every file write the replay made, and the byte total:
// two runs that write the same files byte for byte share it.
std::pair<std::uint64_t, std::uint64_t> season_replay_written_digest();
// A synthetic call whose path draws from the RNG where the recording didn't (rng=free): its runs' RNG writes
// aren't held to the recording's order; the checker compares the RNG state they leave instead.
void season_replay_free_rng(bool free);
// With relaxed inputs, one line per import into `file` (null stops): its index, PC, name, the hash of its own
// inputs, the digest after it and the instruction count, to find where two relaxed runs part (cm-world-replay --relax-trace).
void season_replay_trace_relaxed_imports(std::FILE* file);
// Direct dependency fixtures can end after the last import, without a day
// boundary. Require physical EOF/checksum before closing those short fixtures.
void require_season_replay_eof();
// Empty means exact agreement. Reports named game/RNG fields first, then the
// first architectural or allocated-memory byte. No volatile fields are masked.
std::string compare_season_states(const State& expected, const State& actual, bool semantic_calendar = false);
// For an operation replay: as above, but instruction and native-call counts
// are diagnostics, and only registers the caller can read are compared.
std::string compare_operation_states(const State& expected, const State& actual);
std::string season_state_summary(const State& state);
}
