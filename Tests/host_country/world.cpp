#include "input.hpp"
#include "routine_check.hpp"
#include "support/world_archive.hpp"
#include "support/return_comparison.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::hosts {
using namespace cm::checks::isolated;

using Stream = ArchiveStream<names>;

struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    Stream stream;
    Run(const State& initial, bool original, bool observe)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()) {
        auto& s = *state;
        auto& d = host_country_diagnostics(s);
        d.original = original;
        if (observe) d.observer = &trace;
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
                    !s.dispatch_scope && !s.native_scope, "Host calendar return " + hex_address(entry));
            return c.r(3);
        };
        const Word copy = manager + 16;
        const bool previous = s.stream_io_original;
        s.stream_io_original = true;
        Scope<FilePathBoundaryObserver> spec(s.file_path_observer, &stream);
        Scope<Stream> memoryFile(Stream::active, &stream);
        Scope<bool(State&)> probe(dispatch_probe, Stream::handle);
        stream.missing = true;
        invoke(0x1049ba30, {manager});
        require(c.u16(manager + 4) == 57, "Initial calendar size");
        const auto events = c.u32(manager);
        const auto competition = c.u32(c.toc(-0x7bc0));
        invoke(0x1049cc40, {120000});
        invoke(0x1049e4c0, {events, events + 40});
        invoke(0x1049d7c0, {manager});
        require(invoke(0x1049d1c0, {manager, competition, 2002, first, second, 0}) == 2,
                "Missing joint hosts");
        require(invoke(0x1049d330, {manager, competition, first, second}) > 0, "Missing current host");
        invoke(0x1049db40, {manager});
        invoke(0x1049d800, {manager});
        invoke(0x1049dba0, {manager});
        c.put32(day, 2002);
        invoke(0x1049d430, {manager, day});
        invoke(0x1049e3d0, {manager});
        require(invoke(0x1049e1f0, {copy}) == 1, "Read failed");
        require(!stream.opened && stream.bytes.size() == 2 + 40 * 57 && stream.offset == stream.bytes.size(),
                "Incomplete host archive");
        require(c.u16(copy + 4) == 57 && s.memory.copy_out(c.u32(copy), 40 * 57) ==
                s.memory.copy_out(events, 40 * 57), "Host archive round trip");
        invoke(0x1049bc00, {copy, 0});
        invoke(0x1049bc00, {manager, 0});
        s.stream_io_original = previous;
    }
};

void verify(const State& seed) {
    Run reference(seed, true, true), modern(seed, false, true), plain(seed, false, false);
    const auto& expected = host_country_diagnostics(*reference.state);
    for (unsigned i = 0; i < owner::entries.size(); ++i)
        require(expected.original_calls[i] > 0, "Missed " + hex_address(owner::entries[i]));
    for (auto* run : {&modern, &plain}) {
        compare_family(expected, host_country_diagnostics(*run->state), "Host routes");
        require(reference.stream.bytes == run->stream.bytes, "Archive bytes");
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
    std::cout << "Host calendar, 15 owners, " << reference.trace.events.size()/2
              << " calls, " << reference.stream.bytes.size() << " archive bytes\n";
}
}
int main(int argc, char** argv) try {
    using namespace cm::checks::hosts;
    require(argc == 2, "Expected a captured world");
    auto seed = std::make_unique<State>();
    load_match_snapshot(*seed, argv[1]);
    verify(*seed);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
