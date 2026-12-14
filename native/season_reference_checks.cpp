#include "season_reference.hpp"
#include "compat/replay/fork_read.hpp"
#include "match_replay.hpp"
#include "callbacks.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string_view>
#include <unistd.h>

using namespace cm::aot;
namespace {
void require(bool condition, const char* message) { if (!condition) throw std::runtime_error(message); }
constexpr std::uint32_t fixture = 0x30000000, boundary = 0x101195e8, service = 0x10bf7b48;
struct Directory {
    std::filesystem::path path;
    Directory() {
        auto pattern = (std::filesystem::temp_directory_path() / "cm-season-checks-XXXXXX").string();
        if (!mkdtemp(pattern.data())) throw std::runtime_error("Cannot create private test directory");
        path = pattern;
    }
    ~Directory() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
};
void synthetic_input(State& s) { s.pc = service; s.wr<4>(12, 16); ++s.executed; }
void synthetic_engine_step(State& s) {
    const auto cursor = s.memory.read<4>(0x108b3f0c);
    s.memory.write<4>(cursor, s.memory.read<4>(cursor) + 2);
    s.memory.write<2>(fixture, 40);
    s.pc = boundary; ++s.executed;
}
std::unique_ptr<State> initial(const std::filesystem::path& path) {
    auto s = std::make_unique<State>(); load_match_snapshot(*s, path / "initial.snapshot"); return s;
}
void replay_fixture(State& s, const std::filesystem::path& path) {
    open_season_replay(path); season_day_boundary(s, boundary); synthetic_input(s);
    require(season_replay_import(s, "synthetic-native-service"), "Recorded native service was not replayed");
    ++s.native_calls; synthetic_engine_step(s);
    bool complete = false;
    try { season_day_boundary(s, boundary); } catch (const SeasonReplayComplete&) { complete = true; }
    require(complete, "Final private fixture boundary was not reached"); close_season_replay();
}

void check_read_fields(State& s, std::uint32_t pb) {
    constexpr std::array<std::uint8_t, 4> zero{}, four{0, 0, 0, 4};
    constexpr std::array<std::uint8_t, 2> status{0xff, 0xd9};
    const auto rejects = [](auto action, std::string_view issue) {
        try { action(); }
        catch (const std::runtime_error& error) {
            if (std::string_view(error.what()).contains(issue)) return;
            throw;
        }
        throw std::runtime_error("Accepted invalid fork read " + std::string(issue));
    };
    transcript::ForkRead empty(s);
    rejects([&] { empty.write(pb + 12, four); }, "completion field");
    empty.write(pb + 12, zero);
    rejects([&] { empty.write(pb + 40, four); }, "actual count");
    empty.write(pb + 40, zero);
    rejects([&] { empty.finish(); }, "Incomplete");
    empty.write(pb + 16, status);
    empty.finish();
    rejects([&] { empty.write(pb + 16, status); }, "after result");

    // A read can target its own parameter block. The first zero word is
    // payload, even though it could be the count of a zero-byte transfer.
    s.memory.write<4>(pb + 32, pb + 40);
    transcript::ForkRead aliased(s);
    aliased.write(pb + 12, zero);
    aliased.write(pb + 40, zero);
    aliased.write(pb + 40, four);
    aliased.write(pb + 16, status);
    aliased.finish();
    s.memory.write<4>(pb + 32, 0xfffffffc);
    rejects([&] { (void)transcript::ForkRead(s); }, "address boundary");
}

// The pointer in r3 can agree while the destination inside the parameter
// block differs. Exercise the recorder and reader without a host file.
void check_fork_reads(const std::filesystem::path& base) {
    constexpr auto pb = fixture + 32, destination = fixture + 96;
    constexpr auto service_pc = 0x10bf7d20u;
    constexpr auto name = "CarbonLib::PBReadForkSync";
    Directory session;
    auto source = initial(base);
    source->pc = service_pc;
    source->wr<4>(12, pb);
    source->memory.write<4>(pb + 32, destination);
    source->memory.write<4>(pb + 36, 11);
    source->memory.write<8>(destination, 0);
    season_session_request(session.path);
    season_record_import_end(*source, "CarbonLib::WaitNextEvent");
    require(source->memory.date_observer, "Missing synthetic fork recorder");
    season_record_import_begin(*source);
    source->memory.write<4>(pb + 12, 0);
    source->memory.copy_in(destination, {1, 2, 3, 4});
    source->memory.copy_in(destination + 4, {5, 6, 7});
    source->memory.write<4>(pb + 40, 7);
    source->memory.write<2>(pb + 16, std::uint16_t(-39));
    season_record_import_end(*source, name);
    season_session_request(std::nullopt);
    season_record_import_begin(*source);
    require(!source->memory.date_observer, "Synthetic fork recorder did not finish");

    const auto replay_read = [&](bool timing, bool relaxed, std::uint32_t buffer, unsigned count,
                                 std::string_view failure, std::uint64_t expected) {
        auto input = initial(session.path);
        input->memory.write<4>(pb + 32, buffer);
        input->memory.write<4>(pb + 36, count);
        open_session_replay(session.path, timing);
        seed_season_replay(*input);
        begin_session_replay(*input);
        if (relaxed) season_replay_relax_import_inputs();
        bool completed = false;
        try {
            require(season_replay_import(*input, name), "Synthetic fork read was skipped");
            require_season_replay_eof();
            completed = true;
        } catch (const std::runtime_error& error) {
            if (failure.empty() || !std::string_view(error.what()).contains(failure)) throw;
        }
        require(completed == failure.empty(), "Replayed a fork read outside the live request");
        require(input->memory.read<8>(destination) == expected, "Wrong bytes at the recorded destination");
        if (completed) {
            require(input->memory.read<4>(pb + 40) == 7 && input->memory.read<2>(pb + 16) == std::uint16_t(-39),
                    "Short fork read lost its actual count or EOF");
        }
        close_season_replay();
    };
    for (const bool timing : {false, true}) {
        for (const bool relaxed : {false, true}) {
            replay_read(timing, relaxed, destination, 11, {}, 0x0102030405060700);
            replay_read(timing, relaxed, destination + 8, 11, "PBReadForkSync destination", 0);
            replay_read(timing, relaxed, destination, 6, "PBReadForkSync extent", 0x0102030400000000);
        }
    }
    check_read_fields(*source, pb);
}
}
int main(int argc, char** argv) {
    if (argc != 2) { std::cerr << "Usage: cm-season-reference-checks <original-segments>\n"; return 2; }
    try {
        Directory directory;
        setenv("CM_AOT_SEASON_REFERENCE", directory.path.c_str(), 1);
        auto s = std::make_unique<State>(); load_program(*s, argv[1]);
        s->memory.map(fixture, 128);
        s->memory.write<4>(0x108b3f10, fixture); s->memory.write<2>(fixture, 39);
        s->memory.write<2>(fixture + 2, 2002); s->memory.write<1>(fixture + 4, 0);
        s->memory.write<4>(0x108b40a4, fixture + 8); s->memory.write<1>(fixture + 8, 0);
        for (const auto& [global, offset] : std::vector<std::pair<std::uint32_t, unsigned>>{
            {0x108b3f00, 16}, {0x108b3f0c, 20}, {0x108b3f08, 24}}) {
            s->memory.write<4>(global, fixture + offset); s->memory.write<4>(fixture + offset, 123 + offset);
        }
        s->memory.write<1>(0x108b8564, 0); s->executed = 100;
        season_day_boundary(*s, boundary); synthetic_input(*s);
        season_record_import_begin(*s);
        const auto allocation = allocate(*s, 32, true);
        s->memory.write<4>(allocation, 0x12345678);
        s->memory.copy_in(allocation + 4, {1,2,3,4}); s->memory.clear(allocation + 8, 8);
        // Execute the same four original launch instructions during replay,
        // including stack marshalling/restoration, rather than copying their
        // game-memory effects into the native transcript.
        require(call_original(*s, 0x108bdaf4, {}) == 0, "Original callback fixture did not return");
        require(s->memory.read<1>(0x108b8564) == 1, "Original callback effect was not exercised");
        s->wr<4>(12, allocation); s->pc = boundary;
        season_record_import_end(*s); ++s->native_calls;
        synthetic_engine_step(*s); season_day_boundary(*s, boundary);
        require(s->memory.observer == nullptr, "Native memory observer leaked into normal engine execution");
        auto a = initial(directory.path), b = initial(directory.path);
        replay_fixture(*a, directory.path); replay_fixture(*b, directory.path);
        require(compare_season_states(*s, *a).empty() && compare_season_states(*a, *b).empty(),
                "Equivalent synthetic transcript executions disagreed");
        // Semantic replay permits instruction accounting only. Every other
        // boundary remains strict, including architectural and native order.
        ++a->executed;
        require(!compare_season_states(*s, *a).empty() && compare_season_states(*s, *a, true).empty(),
                "Calendar accounting boundary changed the strict comparison");
        ++a->native_calls;
        require(!compare_season_states(*s, *a, true).empty(), "Semantic comparison masked native-call order");
        --a->native_calls;
        a->registers[0] ^= 1;
        require(!compare_season_states(*s, *a, true).empty(), "Semantic comparison masked registers");
        a->registers[0] ^= 1;
        a->pc ^= 4;
        require(!compare_season_states(*s, *a, true).empty(), "Semantic comparison masked PC");
        a->pc ^= 4;
        --a->executed;
        const auto seed = a->memory.read<4>(0x108b3f00);
        a->memory.write<4>(seed, a->memory.read<4>(seed) ^ 1);
        require(compare_season_states(*s, *a).find("rng.seed") != std::string::npos,
                "Named RNG divergence was not detected");
        b->memory.write<1>(allocation + 9, 42);
        require(compare_season_states(*s, *b).find("allocation") != std::string::npos,
                "Allocated-memory divergence was not detected");
        auto changed = initial(directory.path);
        open_season_replay(directory.path); season_day_boundary(*changed, boundary); synthetic_input(*changed);
        changed->wr<4>(12, 17);
        bool rejected = false;
        try { (void)season_replay_import(*changed, "synthetic-native-service"); }
        catch (const std::runtime_error& error) { rejected = std::string(error.what()).find("native input register") != std::string::npos; }
        close_season_replay(); require(rejected, "Changed native service input was accepted");
        // An operation replay checks an import on what it can observe: its own
        // arguments and the registers its caller keeps. Scratch it never reads
        // may differ. A season replay still compares every register.
        const auto replays = [&](bool operation, const char* import, unsigned offset, unsigned size) {
            auto input = initial(directory.path);
            if (operation) { open_operation_replay(directory.path); seed_season_replay(*input); } else open_season_replay(directory.path);
            season_day_boundary(*input, boundary); synthetic_input(*input);
            if (size == 8) input->wr<8>(offset, input->r<8>(offset) ^ 1);
            else input->wr<4>(offset, input->r<4>(offset) ^ 1);
            bool accepted = true;
            try { (void)season_replay_import(*input, import); }
            catch (const std::runtime_error& error) {
                accepted = std::string(error.what()).find("native input register") == std::string::npos;
            }
            close_season_replay();
            return accepted;
        };
        require(replays(true, "CarbonLib::FSOpenFork", 16384, 8), "Scratch f0 was compared");
        require(replays(true, "CarbonLib::FSOpenFork", 16400, 8), "f1 was compared for an integer-only import");
        require(replays(true, "CarbonLib::FSOpenFork", 32, 4), "FSOpenFork's unused r8 was compared");
        require(!replays(true, "CarbonLib::FSOpenFork", 28, 4), "FSOpenFork's fifth argument r7 was not compared");
        require(!replays(true, "CarbonLib::X2Fix", 16400, 8), "X2Fix's argument f1 was not compared");
        require(replays(true, "CarbonLib::X2Fix", 16416, 8), "X2Fix's unused f2 was compared");
        require(!replays(true, "CarbonLib::FSOpenFork", 124, 4), "Preserved r31 was not compared");
        require(!replays(true, "CarbonLib::FSOpenFork", 16640, 8), "Preserved f16 was not compared");
        require(!replays(true, "CarbonLib::FSOpenFork", 4128, 4), "The return address was not compared");
        require(!replays(true, "synthetic-native-service", 40, 4), "An unlisted import's r10 was not compared");
        require(!replays(false, "CarbonLib::FSOpenFork", 16384, 8), "A season replay ignored scratch f0");
        check_fork_reads(directory.path);
        const auto transcript = directory.path / "imports.gz";
        // Opening a bad header must not occupy the process-wide replay slot.
        // Test legacy and current headers before returning to the synthetic run.
        Directory retry;
        const auto path = retry.path / "imports.gz";
        for (const std::string_view bad : {"CM", "CMDAY000"}) {
            std::ofstream(path, std::ios::binary) << bad;
            bool failed = false;
            try { open_season_replay(retry.path); }
            catch (const std::runtime_error& error) {
                const auto expected = bad.size() < 8 ? "Truncated private season transcript"
                                                     : "Unrecognized private season transcript";
                if (std::string_view(error.what()) != expected) throw;
                failed = true;
            }
            require(failed, "Bad season header accepted");
        }
        for (const auto valid : {"CMDAY001", "CMDAY002"}) {
            std::ofstream(path, std::ios::binary) << valid;
            open_season_replay(retry.path);
            require_season_replay_eof();
            close_season_replay();
        }
        std::filesystem::copy_file(transcript, path, std::filesystem::copy_options::overwrite_existing);
        std::filesystem::resize_file(path, std::filesystem::file_size(path) - 1);
        auto short_trailer = initial(directory.path);
        rejected = false;
        try { replay_fixture(*short_trailer, retry.path); }
        catch (const std::runtime_error& error) {
            if (std::string_view(error.what()) != "Truncated private season transcript") throw;
            rejected = true;
        }
        close_season_replay(); require(rejected, "Incomplete gzip trailer accepted");
        std::filesystem::resize_file(transcript, std::filesystem::file_size(transcript) / 2);
        rejected = false;
        try { auto truncated = initial(directory.path); replay_fixture(*truncated, directory.path); }
        catch (const std::runtime_error&) { rejected = true; }
        close_season_replay(); require(rejected, "Truncated native transcript was accepted");
        std::cout << "Synthetic season transcript: native writes/clear/map/allocation, fork destinations and counts, original callback, two equivalent executions, RNG/input/memory divergence, header retry and truncation checks passed\n";
        return 0;
    } catch (const std::exception& error) { close_season_replay(); std::cerr << error.what() << '\n'; return 1; }
}
