// Run the actual file services in two private roots. The OS returns
// different FSRefs and fork numbers for two physically distinct files.
// Replay the original imports once more to compare all guest bytes with
// identical OS outputs, including residual identifiers on the stack.
#include "code_fragment_adapter.hpp"
#include "guest_abi.hpp"
#include "match_event_adapter.hpp"
#include "platform.hpp"
#include "season_reference.hpp"
#include "semantic_io_checks.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <unistd.h>

namespace cm::checks::commentary {
namespace {
using namespace cm::semantic_io_checks;
namespace fs = std::filesystem;
using Word = std::uint32_t;
using Bytes = std::vector<std::uint8_t>;
constexpr Word queue = 0x32000000, info = queue + 0x7000, payload = queue + 0x978;
constexpr Word save_call = 0x1029f06c, load_call = 0x10294cac;

struct Temporary {
    fs::path path;
    Temporary() {
        auto name = (fs::temp_directory_path() / "cm-match-history-XXXXXX").string();
        require(mkdtemp(name.data()) != nullptr, "Cannot create private history fixture");
        path = fs::absolute(name);
    }
    ~Temporary() { std::error_code error; fs::remove_all(path, error); }
};
struct Imports final : CodeFragmentBoundaryObserver {
    std::vector<std::string> names;
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    void import_enter(const State&, const char* name) override { names.emplace_back(name); }
};

Bytes header(Word serial, Word count) {
    Bytes bytes(12);
    write_be<4>(bytes.data(), 1);
    write_be<4>(bytes.data() + 4, serial);
    write_be<4>(bytes.data() + 8, count);
    return bytes;
}
Bytes packets(unsigned index) {
    Bytes bytes((3 - index) * 20);
    for (unsigned i = 0; i < bytes.size(); ++i) bytes[i] = std::uint8_t(7 + 83 * index + i * 37);
    return bytes;
}
Bytes read_file(const fs::path& path) {
    std::ifstream stream(path, std::ios::binary);
    require(stream.good(), "Missing match history");
    return Bytes(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}
void seed_file(const fs::path& path, const Bytes& bytes) {
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    out.close();
    require(out.good(), "Cannot seed match history");
}

struct Filenames {
    std::string human, computer_first, computer_second;
    explicit Filenames(State& s) {
        guest::Cpu c(s);
        const auto pool = c.toc(-0x52a0);
        const auto leaf = [&](Word offset) {
            std::string text;
            for (unsigned i = 0; i < 32; ++i) {
                const auto x = c.u8(pool + offset + i);
                if (!x) {
                    require(!text.empty() && text != "." && text != "..", "Invalid archive name");
                    return text;
                }
                require(x != '/' && x != ':', "Nonlocal archive name");
                text += char(x);
            }
            throw std::logic_error("Unterminated archive name");
        };
        human = leaf(0x5e);
        computer_first = leaf(0x82);
        computer_second = leaf(0x97);
    }
    void attach(State& s, const fs::path& root) const {
        const auto game = root / "Game", user = root / "User";
        fs::create_directories(game);
        fs::create_directories(user);
        // Both computer files are full. The second has the older serial.
        seed_file(game / computer_first, header(900, 2500));
        seed_file(game / computer_second, header(400, 2501));
        s.platform = std::make_shared<NativePlatform>(game, user, AudioMode::offline, EventMode::isolated);
    }
    void verify(const fs::path& root, Word initial) const {
        const auto game = root / "Game", files = root / "User" / "Files";
        const auto check = [&](const std::string& name, Bytes expected, std::initializer_list<unsigned> indices) {
            for (auto i : indices) {
                const auto bytes = packets(i);
                expected.insert(expected.end(), bytes.begin(), bytes.end());
            }
            const auto data = read_file(files / name);
            require(data == expected, "Match history bytes or item count");
            expected.back() ^= 1;
            require(data != expected, "History byte control");
        };
        check(human, header(initial + 1, 2), {0, 1});
        check(computer_second, header(initial + 2, 1), {2});
        require(read_file(game / computer_first) == header(900, 2500) &&
                read_file(game / computer_second) == header(400, 2501), "Original history files changed");
    }
};

enum class Run { original, native, replay };
struct Checkpoint {
    decltype(State::registers) registers;
    decltype(State::unique) temporaries;
    Bytes stack;
    bool operator==(const Checkpoint&) const = default;
};

void sequence(State& s, Run mode, Word initial, std::vector<Checkpoint>& expected) {
    auto& diag = match_event_diagnostics(s);
    diag.original = mode == Run::original;
    guest::Cpu c(s);
    unsigned step = 0;
    const auto invoke = [&](bool load, unsigned index) {
        const auto caller = load ? load_call : save_call;
        const Word entry = load ? 0x10204b20 : 0x10204710;
        const auto owner = std::find(match_event::routes.begin(), match_event::routes.end(), entry);
        require(owner != match_event::routes.end(), "Missing history route");
        const auto slot = owner - match_event::routes.begin();
        const auto items = 3 - index;
        const auto descriptor = info + index * 16;
        const auto content = packets(index);
        const auto category = unsigned(index < 2);
        c.put16(queue + 6, load ? 0 : items);
        s.memory.clear(payload, 60);
        if (!load) s.memory.copy_in(payload, content);
        c.set({{3, queue}, {4, descriptor}, {5, category}});
        c.set_lr(return_sentinel);
        const auto before = c.sp();
        const auto previous = diag.calls[slot] + diag.original_calls[slot];
        s.pc = caller;
        s.budget = s.executed + 100000000;
        run_until(s, caller + 4);
        require(c.sp() == before && c.r(3) == 1 && s.pc == caller + 4, "Failed archive operation");
        require(diag.calls[slot] + diag.original_calls[slot] == previous + 1 && !diag.dispatch_escapes &&
                !diag.profile_original_calls[slot] && (diag.original ? !diag.calls[slot] :
                !diag.original_calls[slot] && diag.returns[slot] == previous + 1), "Wrong history owner");
        require(c.u32(descriptor) == (index == 1 ? 72u : 12u) && c.u32(descriptor + 4) == items &&
                c.u32(descriptor + 8) == initial + (category ? 1 : 2) && c.u8(descriptor + 12) == category,
                "History metadata mismatch");
        require(c.u16(queue + 6) == items && s.memory.copy_out(payload, content.size()) == content,
                "Packet bytes did not survive history round trip");
        if (mode != Run::native) {
            const Checkpoint image{s.registers, s.unique, s.memory.copy_out(before - 0x4000, 0x4000)};
            if (mode == Run::original) expected.push_back(image);
            else require(image == expected.at(step), "History ABI or residual mismatch at step " + std::to_string(step));
        }
        ++step;
    };
    for (auto i : {0u, 1u, 2u}) invoke(false, i);
    for (auto i : {2u, 0u, 1u}) invoke(true, i);
    require(c.u32(c.u32(c.toc(-0x7b4c)) + 0x18) == initial + 2, "Unexpected archive generation");
}
} // namespace

void history_storage(const State& source) {
    Temporary temp;
    const auto transcript = temp.path / "imports";
    auto original = clone(source), direct = clone(source), replay = clone(source);
    for (auto* s : {original.get(), direct.get(), replay.get()}) s->memory.map(queue, 0x9000);
    const Filenames files(*original);
    guest::Cpu c(*original);
    const auto initial = c.u32(c.u32(c.toc(-0x7b4c)) + 0x18);
    files.attach(*original, temp.path / "reference");
    files.attach(*direct, temp.path / "native");
    Imports expected, actual;
    std::vector<Checkpoint> checkpoints;
    original->code_fragment_observer = &expected;
    direct->code_fragment_observer = &actual;
    season_session_request(transcript);
    season_record_import_end(*original, "CarbonLib::WaitNextEvent");
    require(original->memory.date_observer, "Missing history test recorder");
    sequence(*original, Run::original, initial, checkpoints);
    season_session_request(std::nullopt);
    // A synthetic OS boundary ends the test transcript before the call.
    const Word end = original->pc;
    original->pc = 0x10bf7d20;
    season_record_import_begin(*original);
    original->pc = end;
    require(!original->memory.date_observer, "History test transcript unfinished");
    files.verify(temp.path / "reference", initial);
    sequence(*direct, Run::native, initial, checkpoints);
    files.verify(temp.path / "native", initial);
    require(expected.names == actual.names && std::ranges::count(expected.names, "CarbonLib::PBWriteForkSync") &&
            std::ranges::count(expected.names, "CarbonLib::PBReadForkSync"), "Different history OS calls");
    open_session_replay(transcript, false);
    seed_season_replay(*replay);
    begin_session_replay(*replay);
    sequence(*replay, Run::replay, initial, checkpoints);
    require_season_replay_eof();
    replay->memory.observer = nullptr;
    close_season_replay();
    Image(*original).compare(*replay, "History with identical OS responses");
    std::cout << "Archive saves=3 reads=3 disk_bytes=144 imports=" << expected.names.size()
              << " strict checkpoints=" << checkpoints.size() << '\n';
}
} // namespace cm::checks::commentary
