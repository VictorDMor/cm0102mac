#include "match_event_adapter.hpp"
#include "match_debugger_event_capture.hpp"
#include "guest_abi.hpp"
#include "match_replay.hpp"
#include "semantic_io_checks.hpp"
#include "match_turbo.hpp"

namespace {
using namespace cm::semantic_io_checks;
using namespace cm::aot;
constexpr std::uint32_t packet = 0x60000800;
struct Play {
    std::uint32_t match, queue;
    explicit Play(State& input) {
        guest::Cpu c(input);
        if (input.pc == 0x10201180) match = c.r(5);
        else {
            match = c.u32(c.r(3));
            require(input.pc == 0x1021b860 && c.r(3) == match + 0xe030 && c.u32(c.r(4) + 0x1a4) == match, "Expected match in play");
        }
        require(match && c.u32(match + 0x311c + 0x1a4) == match, "Missing match players");
        queue = c.u32(match + 0x79f4);
        require(queue && (input.pc != 0x10201180 || c.r(3) == queue), "Missing match commentary");
        input.memory.map(packet, 0x100);
        input.memory.copy_in(packet, input.memory.copy_out(queue + 0x30, 20));
        c.put16(packet, 0x1f40);
    }
    void prepare(State& s, unsigned index, std::uint32_t argument, bool wrap) const {
        guest::Cpu c(s);
        c.set(3, queue);
        c.set(4, packet);
        c.set(5, match);
        c.set(6, 0);
        c.set(7, 0);
        c.set(8, 0xffffffff);
        c.set(9, 0xffffffff);
        c.set(10, 0);
        switch (index) {
        case 2: c.set(5,c.u32(match+0x30d8)); c.set(6,c.u8(match+1)); break;
        case 3: c.set(3, argument); break;
        case 4: c.put16(queue + 8, 1); c.put16(queue + 6, 0); break;
        case 5: case 6: c.set(5, queue + 0x30); break;
        case 7: c.set(4, argument); break;
        case 8: c.set(4, 0x1f46); break;
        default: throw std::runtime_error("Unexpected event index");
        }
        if (wrap) c.put32(c.toc(-0x7b84), c.u32(c.toc(-0x7b88)));
    }
};

unsigned returns = 0, controls = 0, committed = 0;
std::vector<match_debugger::MatchEvent> observe(State& state, const Play& play, bool injected) {
    std::vector<match_debugger::MatchEvent> events;
    match_debugger::MatchEventsCapture capture(state, play.match, injected,
        [&](const auto& value) { events.push_back(value); });
    run_until(state, return_sentinel);
    return events;
}
void compare(const State& input, const Play& play, unsigned index, std::uint32_t argument, bool wrap, bool spoil) {
    auto a = clone(input), b = clone(input);
    const auto entry = match_event::entries.at(index);
    const auto label = hex_address(entry) + (wrap ? " refill " : " normal ") + hex_address(argument);
    for (auto s : {a.get(), b.get()}) {
        play.prepare(*s, index, argument, wrap);
        s->pc = entry;
        s->budget = s->executed + 50000000;
        guest::Cpu(*s).set_lr(return_sentinel);
    }
    auto& original=match_event_diagnostics(*a);
    auto& native=match_event_diagnostics(*b);
    original.original = true;
    const auto top = guest::Cpu(*a).sp();
    if (index == 7) {
        const auto expected = observe(*a, play, wrap);
        const auto actual = observe(*b, play, wrap);
        if (argument == 0x1f3f) require(expected.empty(), "Rejected event was committed");
        else require(!expected.empty(), "Missing reference commit");
        require(actual == expected, label + " debugger events expected=" + std::to_string(expected.size()) +
                " actual=" + std::to_string(actual.size()));
        committed += unsigned(actual.size());
    } else {
        run_until(*a, return_sentinel);
        run_until(*b, return_sentinel);
    }
    require(a->pc == return_sentinel && b->pc == a->pc && guest::Cpu(*b).sp() == top, label + " did not return");
    require(original.original_calls[index] && !original.calls[index], label + " missed original route");
    require(native.calls[index] && native.returns[index] == native.calls[index] &&
            !native.original_calls[index] && !native.profile_original_calls[index], label + " missed C++ route");
    const Image expected(*a);
    expected.compare(*b, label);
    ++returns;
    if (spoil) {
        b->wr<4>(12,b->r<4>(12)^1);
        try { expected.compare(*b, label); }
        catch (const std::runtime_error& error) {
            if (!std::string_view(error.what()).starts_with(label + " register byte=15 ")) throw;
            ++controls;
            return;
        }
        throw std::runtime_error("Missed r3 negative at " + label);
    }
}
}

int main(int argc,char** argv) try {
    require(argc == 2, "Expected match in play");
    auto input = std::make_unique<State>();
    load_match_snapshot(*input, argv[1]);
    Play play(*input);
    set_match_turbo_enabled(false);
    for (unsigned i = match_event::first_owner; i < match_event::entries.size(); ++i) compare(*input, play, i, i == 3 ? 100000 : 0x212f, false, true);
    for (auto limit : {0u,1u,65535u,65536u,100000u,0x7fffffffu,0x80000000u,0xffff0000u,0xffffffffu})
        compare(*input, play, 3, limit, true, false);
    compare(*input, play, 2, 0, true, false);
    for (auto code : {0x1f3fu,0x1f40u,0x1f46u,0x213eu,0x2153u,0x21e4u}) compare(*input, play, 7, code, true, false);
    require(returns == 23 && controls == 7 && committed >= 6, "Incomplete production matrix");
    std::cout << "MATCH_EVENTS play: " << returns << " full images, " << controls << " corruptions, " << committed << " debugger events, all 7 owners\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
