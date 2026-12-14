// Real catalog, roster, name, font and allocation services on copies of
// a saved match. The only synthetic import is a repeatable clock tick.
#include "allocator_adapter.hpp"
#include "match_eng_adapter.hpp"
#include "code_fragment_adapter.hpp"
#include "guest_abi.hpp"
#include "match_event_adapter.hpp"
#include "match_replay.hpp"
#include "match_turbo.hpp"
#include "semantic_io_checks.hpp"
#include <set>
#include <string_view>

namespace cm::checks::commentary {
void history_storage(const cm::aot::State&);
void catalog_storage(const cm::aot::State&);
}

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
        case 0x101fef60: case 0x10204d70: break;
        case 0x101ff140: break;
        case 0x101ff180: break;
        case 0x10204710: case 0x10204b20: break;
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
struct DisposalLog final : AllocatorBoundaryObserver {
    std::vector<std::array<Word, 5>> releases;
    void enter(const State& s, Word entry, bool original) override {
        if (entry == 0x10775170)
            releases.push_back({Word(s.r<4>(12)), Word(s.r<4>(4128)), Word(s.r<4>(8)), Word(s.r<4>(4)), original});
    }
    void leave(State&, Word, bool) override {}
};

// Execute the loader's own call with the populated tables. The observer
// compares every free, then a separate run checks direct allocation calls.
void populated_catalog(const State& input) {
    constexpr Word caller = 0x10204db4, after = caller + 4;
    static_assert(allocator_entries[24] == 0x10775170);
    auto a = clone(input), b = clone(input), direct = clone(input);
    DisposalLog expected, actual;
    const auto run = [&](State& s, DisposalLog* log) {
        s.pc = caller;
        s.allocator_observer = log;
        s.budget = s.executed + 50000000;
        run_until(s, after);
        s.allocator_observer = nullptr;
        require(s.pc == after && s.r<4>(4) == input.r<4>(4) && s.r<4>(2432) == input.r<4>(4),
                "Catalog release frame mismatch");
    };
    struct Original {
        const State* saved = match_eng_original_state;
        explicit Original(State& s) { match_eng_original_state = &s; }
        ~Original() { match_eng_original_state = saved; }
    };
    {
        Original select(*a);
        run(*a, &expected);
    }
    run(*b, &actual);
    run(*direct, nullptr);
    require(!expected.releases.empty() && expected.releases == actual.releases &&
            direct->allocator_calls[24] == b->allocator_calls[24] && a->executed > b->executed,
            "Missing catalog route or changed free order");
    const Image released(*a);
    released.compare(*b, "Catalog release order");
    released.compare(*direct, "Catalog direct release");
    direct->wr<4>(2432, direct->r<4>(2432) ^ 1);
    bool rejected = false;
    try { released.compare(*direct, "Catalog residual"); }
    catch (const std::runtime_error& e) {
        rejected = std::string_view(e.what()).starts_with("Catalog residual register byte=2435 ");
    }
    require(rejected, "Accepted stale effective address");
    DisposalLog second;
    run(*b, &second);
    require(second.releases.empty(), "Double free on second catalog cleanup");
    // Use one owned row to check all three ways to select the original
    // allocator. A resumed entry bypasses the hook exactly once.
    enum class Path { original, single, resume };
    for (auto path : {Path::original, Path::single, Path::resume}) {
        auto before = clone(input), after_clear = clone(input);
        for (auto* s : {before.get(), after_clear.get()}) {
            guest::Cpu c(*s);
            const auto table = c.toc(-0x5298), sentinel = c.toc(-0x529c);
            bool kept = false;
            for (unsigned i = 0; i < 677; ++i) {
                auto slot = table + 20 * i + 8;
                const auto lines = c.u32(slot);
                if (!lines || lines == sentinel) continue;
                if (kept) c.put32(slot, 0);
                kept = true;
            }
            require(kept, "No owned row for allocator selection");
            s->allocator_original = path == Path::original;
            s->allocator_entry_original[24] = path == Path::single;
            if (path == Path::resume) s->allocator_original_resume = 0x10775170;
        }
        {
            Original select(*before);
            run(*before, nullptr);
        }
        run(*after_clear, nullptr);
        Image(*before).compare(*after_clear, "Catalog allocator selection");
        require(!after_clear->allocator_original_resume && before->allocator_calls == after_clear->allocator_calls &&
                before->allocator_original_calls == after_clear->allocator_original_calls &&
                (path == Path::resume || after_clear->allocator_original_calls[24]),
                "Catalog allocator call lost or counted twice");
    }
    std::cout << "Populated catalog frees=" << actual.releases.size()
              << " repeat=0 residual controls=1 allocator selections=3\n";
}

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
    const bool storage = argc == 3 && std::string_view(argv[2]) == "--storage";
    const bool catalog = argc == 3 && std::string_view(argv[2]) == "--catalog";
    require(argc == (storage || catalog ? 3 : 2), "Expected a match snapshot and optional --storage or --catalog");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    set_match_turbo_enabled(false);
    if (catalog) {
        cm::checks::commentary::catalog_storage(*state);
        return 0;
    }
    if (storage) {
        cm::checks::commentary::history_storage(*state);
        return 0;
    }
    const Play play(*state);
    populated_catalog(*state);
    const auto exercise = [&](Word entry, Word site, std::initializer_list<Word> variants) {
        for (auto variant : variants) compare(*state, play, entry, site, variant);
    };
    exercise(0x101fef60, 0x101d2c8c, {0});
    exercise(0x10204d70, 0x101feff0, {0});
    exercise(0x101ff140, 0x101d3e94, {0});
    exercise(0x101ff180, 0x101cce9c, {0x9f40, 0x21e4});
    exercise(0x10201ef0, 0x101cce88, {0xff, 0});
    exercise(0x102036f0, 0x101cce38, {99, 100, 101});
    exercise(0x10204710, 0x1029f06c, {0});
    exercise(0x10204b20, 0x10294cac, {0});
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
