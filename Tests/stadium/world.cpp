#include "contract.hpp"
#include "routine_check.hpp"
#include "file_path_adapter.hpp"
#include "match/attendance/contract.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::grounds {
using namespace cm::checks::isolated;

// Use an in-memory archive at the platform boundary. No owned calls
// are intercepted. The two dispatchers must serialize the same bytes.
struct Stream final : FilePathBoundaryObserver {
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        if (std::string_view(name) != "CarbonLib::FSMakeFSSpec") return false;
        Cpu c(s);
        c.set(3, 0);
        c.finish();
        return true;
    }
    std::vector<std::uint8_t> bytes;
    std::size_t offset = 0;
    bool opened = false;
    static inline thread_local Stream* active;
    static bool handle(State& s) {
        auto& io = *active;
        Cpu c(s);
        switch (s.pc) {
        case 0x10746280: c.set(3, path); break;
        case 0x10739de0:
            require(!io.opened, "Already open");
            io.opened = true;
            io.offset = 0;
            c.set(3, path);
            break;
        case 0x10775fe0:
        case 0x10776360: {
            require(io.opened && c.r(6) == path, "Archive handle");
            const auto count = c.r(4) * c.r(5);
            for (Word i = 0; i < count; ++i) {
                if (s.pc == 0x10775fe0) c.put8(c.r(3) + i, io.bytes.at(io.offset++));
                else io.bytes.push_back(c.u8(c.r(3) + i));
            }
            c.set(3, c.r(5));
            break;
        }
        case 0x107766f0:
            require(io.opened && c.r(3) == path, "Archive close");
            io.opened = false;
            c.set(3, 0);
            break;
        default: return false;
        }
        c.finish();
        return true;
    }
};

struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    Stream stream;
    Run(const State& initial, bool original, bool observe)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()) {
        auto& s = *state;
        auto& d = stadium_diagnostics(s);
        auto& crowd = match_attendance_diagnostics(s);
        d.original = crowd.original = original;
        if (observe) d.observer = crowd.observer = &trace;
        s.budget = s.executed + 30000000;
        map_world_scratch(s, fixture, 0x4000);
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
                    !s.dispatch_scope && !s.native_scope, "Ground manager return " + hex_address(entry));
            return c.r(3);
        };
        const Word table = c.u32(c.toc(-0x7548));
        constexpr Word copy = manager + 40, game = fixture + 0x100, host = city + 256;
        c.put32(manager, bookings);
        c.put32(manager + 8, 8);
        c.put32(manager + 12, indexRows);
        c.put32(manager + 16, 3);
        c.put32(manager + 20, 3);
        for (Word i = 0; i < 3; ++i) {
            c.put32(indexRows + i * 16 + 12, table + 80 * i);
            c.put32(table + 80 * i + 4, 70000 - 100 * i);
            c.put32(table + 80 * i + 16, city + i * 56);
            c.put_f64(city + i * 56, .25 * i);
        }
        c.put32(toc - 0x374c, -1);
        c.put32(day, 0x000407d5);
        c.put32(home + 60, table + 80);
        c.put32(away + 60, table + 160);
        c.put32(home + 44, nation);
        c.put32(away + 44, nation);
        c.put32(game + 28, home);
        c.put32(game + 32, away);
        c.put32(game + 20, c.u32(c.u32(c.toc(-0x7b54)) + 4));
        c.put16(game + 40, 4);
        c.put16(game + 42, 2005);
        c.put32(nation + 116, host);
        invoke(0x104aff20, {manager, 16, game, 1});
        require(c.u32(game + 24) == table + 80, "Explicit stadium");
        invoke(0x104b3110, {manager, table + 80, day});
        invoke(0x104b3110, {manager, table + 160, day});
        require(!invoke(0x104b3070, {manager, table + 80, day}), "Reservation missing");
        // Preserve the original stop-before-last-row condition. The same
        // available ground becomes selectable with two rows after it.
        c.put32(manager + 16, 1);
        require(!invoke(0x104b05f0, {manager, 0, 0, 0, day, 0, 0, 0}), "Last row skipped");
        c.put8(manager + 24, 0);
        c.put32(manager + 16, 3);
        require(invoke(0x104b05f0, {manager, 0, 0, 0, day, 0, 0, 0}) == table, "First free ground");
        invoke(0x104b05f0, {manager, 0, host, 0, day, 0, 0, 0});
        invoke(0x104b05f0, {manager, 0, 0, nation, day, 0, 0, 0});
        invoke(0x104b28c0, {manager, table, 8, home, away, game});
        invoke(0x104b28c0, {manager, table, 4, home, away, game});
        invoke(0x104af1d0, {manager, day});
        c.put32(home + 8, 17000);
        c.put32(away + 8, 13000);
        c.put32(home + 16, 30000);
        c.put32(away + 16, 25000);
        c.put16(home + 0x1ec, 6900);
        c.put16(away + 0x1ec, 9100);
        c.put16(game + 48, 150);
        c.put8(game + 0x3a, 3);
        c.put8(game + 0x3c, 0);
        invoke(match_attendance::calculate_entry, {c.u32(c.toc(-0x742c)), game, fixture + 0x3800});
        {
            // Keep the external stream reader visible to the in-memory
            // fixture even when called directly by the generated load.
            const bool previous = s.stream_io_original;
            s.stream_io_original = true;
            Scope<FilePathBoundaryObserver> spec(s.file_path_observer, &stream);
            Scope<Stream> memory(Stream::active, &stream);
            Scope<bool(State&)> probe(dispatch_probe, Stream::handle);
            invoke(0x104afa30, {manager});
            invoke(0x104aef90, {copy});
            require(!stream.opened && !stream.bytes.empty() && stream.offset == stream.bytes.size(), "Incomplete I/O");
            require(c.u32(copy + 16) == 3 && c.u32(copy + 4) == c.u32(manager + 4), "Archive counts");
            s.stream_io_original = previous;
        }
        c.put32(c.toc(-0x7568), 3);
        invoke(0x104b3320, {copy});
        invoke(0x104af160, {copy, 0});
    }
};

void verify(const State& seed) {
    Run reference(seed, true, true), modern(seed, false, true), plain(seed, false, false);
    const auto& expected = stadium_diagnostics(*reference.state);
    const auto& crowd = match_attendance_diagnostics(*reference.state);
    for (unsigned i = 0; i < owner::entries.size(); ++i)
        require(expected.original_calls[i] > 0, "Missed " + hex_address(owner::entries[i]));
    for (unsigned i = 0; i < crowd.original_calls.size(); ++i)
        require(crowd.original_calls[i] > 0, "Missed " + hex_address(match_attendance::entries[i]));
    for (auto* run : {&modern, &plain}) {
        compare_family(expected, stadium_diagnostics(*run->state), "Stadium routes");
        compare_family(crowd, match_attendance_diagnostics(*run->state), "Attendance routes");
        require(reference.stream.bytes == run->stream.bytes, "Archive bytes");
        memory(*reference.state, *run->state, "World");
    }
    require(reference.trace.events.size() == modern.trace.events.size(), "Incomplete family trace");
    for (std::size_t i = 0; i < reference.trace.events.size(); ++i) {
        const auto& a = reference.trace.events[i];
        const auto& b = modern.trace.events[i];
        require(a.pc == b.pc && a.entry == b.entry && a.enter == b.enter, "Call order");
        const auto check = owner::Index::find(a.entry) == owner::Index::missing ? attendance::abi : abi;
        check(a.registers, b.registers, a.entry, a.enter, "World " + std::to_string(i) +
              (a.enter ? " enter " : " leave ") + hex_address(a.entry) + " PC " + hex_address(a.pc));
    }
    std::cout << "Stadium and attendance, 19 owners, " << reference.trace.events.size()/2
              << " calls, " << reference.stream.bytes.size() << " archive bytes\n";
}
}
int main(int argc, char** argv) try {
    using namespace cm::checks::grounds;
    require(argc == 2, "Expected a captured world");
    auto seed = std::make_unique<State>();
    load_match_snapshot(*seed, argv[1]);
    verify(*seed);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
