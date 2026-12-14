// Real catalog, roster, name, font and allocation services on copies of
// a saved match. The only synthetic import is a repeatable clock tick.
#include "code_fragment_adapter.hpp"
#include "guest_abi.hpp"
#include "match_event_adapter.hpp"
#include "match_replay.hpp"
#include "match_turbo.hpp"
#include "semantic_io_checks.hpp"
#include <set>
#include <string_view>

namespace {
using namespace cm::semantic_io_checks;
using Word = std::uint32_t;
constexpr Word result = 0x32000000, scratch = result + 0x2000;

struct Imports final : CodeFragmentBoundaryObserver {
    unsigned clocks = 0;
    std::vector<std::pair<std::string, decltype(State::registers)>> calls;
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    void import_enter(const State& s, const char* name) override { calls.emplace_back(name, s.registers); }
    void import_leave(const State& s, const char* name) override { calls.emplace_back(name, s.registers); }
    bool import_fixture(State& state, const char* name) override {
        const std::string_view service(name);
        if (service == "CarbonLib::BlockMoveData" || service == "CarbonLib::sin" || service == "CarbonLib::cos")
            return false;
        require(std::string_view(name) == "CarbonLib::Microseconds", std::string("Unexpected import ") + name);
        ++clocks;
        state.memory.write<8>(state.r<4>(12), 500000);
        state.pc = state.r<4>(4128);
        return true;
    }
};

struct Play {
    Word match, queue;
    explicit Play(State& state) {
        guest::Cpu c(state);
        if (state.pc == 0x10201180) match = c.r(5);
        else {
            match = c.u32(c.r(3));
            require(state.pc == 0x1021b860 && c.r(3) == match + 0xe030, "Expected a match in play");
        }
        queue = c.u32(match + 0x79f4);
        require(queue && c.u32(match + 0x311c + 0x1a4) == match, "Missing queue or players");
        state.memory.map(result, 0x4000);
        // A compact match result carries club numbers and the original
        // staff and name indices. Read the name records from the fixture.
        for (unsigned side = 0; side < 2; ++side) {
            const auto actor = match + 0x311c + side * 0x2350;
            const auto person = c.u32(actor + 0x6c);
            const auto row = result + 0x664 * side;
            c.put32(result + 4 * side, side);
            c.put32(row + 0x194, c.u32(person));
            for (unsigned field = 0; field < 3; ++field)
                c.put32(row + 0x19c + 4 * field, c.u32(c.u32(person + 0x28 + 4 * field) + 0x20));
        }
    }
    void prepare(State& state, Word entry, Word variant) const {
        guest::Cpu c(state);
        c.set(3, queue);
        c.set(4, variant);
        c.set(5, 0);
        switch (entry) {
        case 0x101ff140: break;
        case 0x101ff180: break;
        case 0x10201ef0:
            c.set(4, scratch);
            c.put8(queue + 5, 1);
            c.put16(queue + 8, 5);
            c.put16(queue + 10, 6);
            c.put16(queue + 12, 0);
            c.put16(queue + 0x30, 0x1f40);
            c.put16(queue + 0x32, 0);
            c.put8(queue + 0x40, variant);
            break;
        case 0x102036f0:
            c.set(4, scratch);
            c.put8(scratch, 1);
            c.put8(queue + 0x10, 0xff);
            c.put32(queue + 0x402c, 400);
            c.put32(queue + 0x406c, variant);
            break;
        case 0x10206210:
            c.set(3, result);
            c.set(4, 0);
            c.set(5, variant & 1);
            c.set(6, scratch);
            c.set(7, 200);
            c.set(8, variant >> 1);
            c.set(9, 0);
            c.set(10, 2);
            break;
        case 0x10206470:
            c.set(4, scratch);
            c.set(5, variant);
            c.put32(scratch, 0x41427c43);
            break;
        case 0x102064e0:
            c.set(3, result);
            c.set(5, 1);
            break;
        default: throw std::logic_error("Unexpected commentary entry");
        }
        c.set_lr(return_sentinel);
        state.budget = state.executed + 50000000;
    }
};
std::set<Word> completed;
unsigned returns = 0, negatives = 0, imports = 0;

void compare(const State& input, const Play& play, Word entry, Word caller, Word variant) {
    const auto index = std::find(match_event::routes.begin(), match_event::routes.end(), entry) - match_event::routes.begin();
    const auto label = hex_address(entry) + " via " + hex_address(caller) + " variant " + std::to_string(variant);
    auto a = clone(input), b = clone(input);
    auto& original = match_event_diagnostics(*a);
    auto& modern = match_event_diagnostics(*b);
    original.original = true;
    Imports expected, observed;
    a->code_fragment_observer = &expected;
    b->code_fragment_observer = &observed;
    for (auto* s : {a.get(), b.get()}) {
        play.prepare(*s, entry, variant);
        s->pc = caller;
        try { run_until(*s, caller + 4); }
        catch (const std::exception& e) {
            throw std::runtime_error(label + (s == a.get() ? " original " : " C++ ") + hex_address(s->pc) + " " + e.what());
        }
        s->code_fragment_observer = nullptr;
        require(s->pc == caller + 4 && s->r<4>(4) == input.r<4>(4), label + " bad return");
    }
    require(original.original_calls.at(index) == 1 && !original.calls[index] && !original.dispatch_escapes &&
            modern.calls[index] == 1 && modern.returns[index] == 1 && !modern.original_calls[index] &&
            !modern.profile_original_calls[index] && !modern.dispatch_escapes, label + " missing route");
    require(expected.calls == observed.calls && expected.clocks == observed.clocks &&
            expected.clocks == unsigned(entry == 0x102036f0), label + " import mismatch");
    imports += unsigned(expected.calls.size() / 2);
    const Image before(*a);
    before.compare(*b, label);
    ++returns;
    if (completed.insert(entry).second) {
        b->wr<4>(12, b->r<4>(12) ^ 1);
        try { before.compare(*b, label); }
        catch (const std::runtime_error& error) {
            if (!std::string_view(error.what()).starts_with(label + " register byte=15 ")) throw;
            ++negatives;
            return;
        }
        throw std::runtime_error(label + " missed return corruption");
    }
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "Expected a match snapshot");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    const Play play(*state);
    set_match_turbo_enabled(false);
    const auto exercise = [&](Word entry, Word site, std::initializer_list<Word> variants) {
        for (auto variant : variants) compare(*state, play, entry, site, variant);
    };
    exercise(0x101ff140, 0x101d3e94, {0});
    exercise(0x101ff180, 0x101cce9c, {0x9f40, 0x21e4});
    exercise(0x10201ef0, 0x101cce88, {0xff, 0});
    exercise(0x102036f0, 0x101cce38, {99, 100, 101});
    exercise(0x10206210, 0x102024d0, {0, 1, 2, 3});
    exercise(0x10206470, 0x10202490, {1, 2});
    exercise(0x102064e0, 0x10202c64, {0, 1, 3});
    require(completed == std::set<Word>(match_event::commentary_entries.begin(), match_event::commentary_entries.end()) &&
            negatives == completed.size(), "Incomplete commentary world matrix");
    std::cout << "Commentary play entries=" << completed.size() << " returns=" << returns
              << " negatives=" << negatives << " imports=" << imports << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
