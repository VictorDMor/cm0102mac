#include "file_llist_adapter.hpp"
#include "routine_check.hpp"
#include "support/return_comparison.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"
#include "guest_abi.hpp"
#include "compat/record_list/layout.hpp"

namespace cm::checks::history {
using namespace cm::checks::isolated;
using guest::Cpu;
namespace records = cm::aot::record_list;
constexpr Word file = world_scratch, head = file + 8, tail = file + 12;
constexpr Word path = file + 32, data = file + 128, handle = file + 256;
constexpr Word width = 12, stride = width + 4, none = ~Word{};

// Intercept only the stream boundary. The list constructor, allocation,
// copying, cursor, removal and recursive write all execute in the game.
struct Disk {
    static inline thread_local Disk* active;
    std::vector<std::uint8_t> bytes;
    std::vector<std::pair<Word, Word>> operations;
    Word pos = 0;
    bool opened = false;
    bool operator==(const Disk&) const = default;

    static bool handleCall(State& s) {
        auto& io = *active;
        Cpu c(s);
        Word result = 0;
        switch (s.pc) {
        case 0x10739de0:
            require(!io.opened && c.r(3) == c.u32(file), "Archive path");
            io.opened = true;
            io.pos = 0;
            result = handle;
            break;
        case 0x10777f10:
            require(io.opened && c.r(3) == handle && c.r(5) <= 2, "Seek");
            io.pos = (c.r(5) == 2 ? Word(io.bytes.size()) : c.r(5) ? io.pos : 0) + c.r(4);
            require(io.pos <= io.bytes.size(), "Invalid history offset");
            break;
        case 0x10777cc0:
            require(io.opened && c.r(3) == handle, "Tell");
            result = io.pos;
            break;
        case 0x10776360:
        case 0x10775fe0:
            require(io.opened && c.r(6) == handle && c.r(5) == 1, "Transfer");
            require(c.r(4) == 4 || c.r(4) == width, "Unexpected record size");
            for (Word i = 0; i < c.r(4); ++i) {
                if (s.pc == 0x10775fe0) c.put8(c.r(3) + i, io.bytes.at(io.pos));
                else if (io.pos == io.bytes.size()) io.bytes.push_back(c.u8(c.r(3) + i));
                else io.bytes.at(io.pos) = c.u8(c.r(3) + i);
                ++io.pos;
            }
            result = 1;
            break;
        case 0x107766f0:
            require(io.opened && c.r(3) == handle, "Close");
            io.opened = false;
            break;
        default: return false;
        }
        io.operations.emplace_back(s.pc, io.pos);
        c.set(3, result);
        c.finish();
        return true;
    }
    Word word(Word at) const {
        Word result = 0;
        for (Word i = 0; i < 4; ++i) result = (result << 8) | bytes.at(at + i);
        return result;
    }
};

struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    Disk disk;
    Run(const State& initial, bool original, bool observe)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()) {
        auto& s = *state;
        auto& d = file_llist_diagnostics(s);
        d.original = original;
        if (observe) d.observer = &trace;
        s.budget = s.executed + 3000000;
        map_world_scratch(s, world_scratch, 0x1000);
        Cpu c(s);
        c.set(2, toc);
        const auto top = c.sp();
        const auto invoke = [&](Word entry, std::initializer_list<Word> args) {
            unsigned arg = 3;
            for (Word v : args) c.set(arg++, v);
            c.set_lr(return_sentinel);
            s.pc = entry;
            if (observe) run_until(s, return_sentinel);
            else run_owner_until(s, return_sentinel);
            require(c.sp() == top && c.r(2) == toc && s.pc == return_sentinel &&
                    !s.dispatch_scope && !s.native_scope, "History return " + hex_address(entry));
            return c.r(3);
        };
        Scope<Disk> active(Disk::active, &disk);
        Scope<bool(State&)> probe(dispatch_probe, Disk::handleCall);
        const bool io = s.stream_io_original, close = s.stream_buffer_original;
        s.stream_io_original = s.stream_buffer_original = true;
        const std::string filename = "history.dat";
        s.memory.copy_in(path, {filename.begin(), filename.end()});
        c.put8(path + filename.size(), 0);
        const auto reset = [&] { invoke(0x10749fc0, {file, head, tail}); };
        const auto row = [&](Word id) {
            c.put32(data, id);
            c.put32(data + 4, id * 13);
            c.put32(data + 8, ~id);
            return data;
        };
        const auto write = [&](Word id) { invoke(0x10748ce0, {file, head, tail, row(id)}); };
        const auto read = [&](std::initializer_list<Word> expected) {
            const records::List result{invoke(0x10749fd0, {file, c.u32(head), c.u32(tail)})};
            require(result.address && c.u16(result.size_field()) == expected.size(), "Read count");
            Word node = c.u32(result.first());
            for (Word id : expected) {
                require(node && s.memory.copy_out(c.u32(node), width) == s.memory.copy_out(row(id), width),
                        "Unexpected row " + std::to_string(id));
                node = c.u32(records::Node{node}.successor());
            }
            require(!node, "Unexpected extra record");
            return result.address;
        };
        require(invoke(0x10748bb0, {file, path, width}) == file, "History constructor");
        c.put32(head, none);
        reset();
        require(!invoke(0x10749fd0, {file, none, none}), "Empty history");
        write(17);
        write(23);
        write(41);
        require(c.u32(head) == 0 && c.u32(tail) == 2 * stride && disk.bytes.size() == 3 * stride &&
                disk.word(width) == stride && disk.word(stride + width) == 2 * stride &&
                disk.word(2 * stride + width) == none, "Initial chain");
        const Word originalRows = read({17, 23, 41});
        reset();
        write(71);
        write(73);
        require(c.u32(tail) == stride && disk.word(stride + width) == 2 * stride, "Single reuse");
        invoke(0x10738c20, {read({71, 73}), 1});
        reset();
        invoke(0x107495b0, {file, head, tail, originalRows});
        require(c.u16(originalRows) == 2 && disk.bytes.size() == 4 * stride && c.u32(tail) == 3 * stride &&
                disk.word(stride + width) == 3 * stride && disk.word(2 * stride) == 41, "Batch reuse");
        invoke(0x10738c20, {originalRows, 1});
        const Word copy = read({17, 23, 41});
        c.put32(head, none);
        reset();
        invoke(0x107495b0, {file, head, tail, copy});
        require(c.u32(head) == 4 * stride && c.u32(tail) == 6 * stride && disk.bytes.size() == 7 * stride,
                "New batch offsets");
        invoke(0x10738c20, {copy, 1});
        invoke(0x10738c20, {read({17, 23, 41}), 1});
        invoke(0x10748c80, {file, 0});
        require(!disk.opened, "Unclosed history");
        s.stream_io_original = io;
        s.stream_buffer_original = close;
    }
};

void verify(const State& seed) {
    Run reference(seed, true, true), modern(seed, false, true), plain(seed, false, false);
    const auto& expected = file_llist_diagnostics(*reference.state);
    for (auto count : expected.original_calls) require(count, "Missed history entry");
    require(expected.original_calls[3] == 3, "Missing recursive write");
    for (auto* run : {&modern, &plain}) {
        compare_family(expected, file_llist_diagnostics(*run->state), "History routes");
        require(reference.disk == run->disk, "Archive bytes or operations");
        memory(*reference.state, *run->state, "World");
    }
    require(reference.trace.events.size() == modern.trace.events.size(), "Incomplete family trace");
    for (std::size_t i = 0; i < reference.trace.events.size(); ++i) {
        const auto& a = reference.trace.events[i];
        const auto& b = modern.trace.events[i];
        require(a.pc == b.pc && a.entry == b.entry && a.enter == b.enter, "Call order");
        abi(a.registers, b.registers, a.entry, a.enter, "World " + std::to_string(i) +
              (a.enter ? " enter " : " leave ") + hex_address(a.entry) + " PC " + hex_address(a.pc));
    }
    std::cout << "History, " << reference.trace.events.size()/2
              << " calls, " << reference.disk.operations.size() << " stream operations\n";
}
}
int main(int argc, char** argv) try {
    using namespace cm::checks::history;
    require(argc == 2, "Expected a captured world");
    auto seed = std::make_unique<State>();
    load_match_snapshot(*seed, argv[1]);
    verify(*seed);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
