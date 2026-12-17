#include "fixture.hpp"
#include "compat/record_list/traversal.hpp"

namespace cm::checks::lists {
namespace {
constexpr Word back = 0x1048b480;
constexpr auto index = owner::Index::find(forward);
enum class Route { automatic, forced, family, resume, cold };

auto cursor(unsigned count, Word position, Route route) {
    auto s = input(forward);
    guest::Cpu c(*s);
    chain(c, list, 0, count, position);
    c.set(3, fresh);
    if (route != Route::cold) {
        auto& d = record_list_diagnostics(*s);
        d.original = route == Route::family;
        d.entry_original[index] = route == Route::forced;
        if (route == Route::resume) d.resume = forward;
    }
    return s;
}

std::string run(State& s, bool direct) {
    guest::Cpu c(s);
    try {
        if (direct)
            require(owner::next_item(c, list, back) == c.r(3), "Direct cursor result");
        else {
            c.set(3, list);
            c.call(forward, back);
        }
    } catch (const std::runtime_error& e) {
        return e.what();
    }
    require(s.pc == back && c.lr() == back && !s.dispatch_scope, "Cursor return boundary");
    return {};
}

void compare_cursor(unsigned count, Word position, Route route, Word budget) {
    auto before = cursor(count, position, route), after = cursor(count, position, route);
    before->budget = after->budget = budget;
    const auto original = run(*before, false);
    const auto linked = run(*after, true);
    const std::string label = "Direct next, " + std::to_string(position) + ", budget " + std::to_string(budget);
    const auto& d = record_list_diagnostics(*before);
    const auto& actual = record_list_diagnostics(*after);
    require(original == linked && before->executed == after->executed, label);
    require(d.calls == actual.calls && d.returns == actual.returns && d.exits == actual.exits &&
                d.original_calls == actual.original_calls &&
                d.profile_original_calls == actual.profile_original_calls && !actual.resume && !actual.original_body,
            label + " dispatch counts");
    Image(*before).compare(*after, label);
}

bool intercept(State& s) {
    guest::Cpu c(s);
    require(s.pc == forward && s.dispatch_scope && c.r(3) == list && c.lr() == back, "Cursor probe ABI");
    c.set(3, fresh);
    c.finish();
    return true;
}

struct Watch final : MemoryObserver, compat::RoutineObserver {
    State& state;
    unsigned calls = 0, returns = 0, stores = 0, loads = 0;
    explicit Watch(State& s) : state(s) {}
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word at, const std::uint8_t*, std::size_t) override {
        require(state.dispatch_scope && at == list + 12, "Cursor store left dispatch scope");
        ++stores;
    }
    void read(Word, const std::uint8_t*, unsigned) override {
        require(state.dispatch_scope, "Cursor read left dispatch scope");
        ++loads;
    }
    void enter(const State& s, Word at, bool) override {
        require(s.dispatch_scope && at == forward, "Missing cursor entry");
        ++calls;
    }
    void leave(State& s, Word at, bool, bool returned) override {
        require(s.dispatch_scope && at == forward && returned, "Missing cursor exit");
        ++returns;
    }
};
} // namespace

void check_traversal() {
    unsigned count = 0;
    for (auto route : {Route::automatic, Route::forced, Route::family, Route::resume, Route::cold})
        for (Word position : {0u, node(0), node(1), invalid})
            for (Word budget = 0; budget <= 8; ++budget) {
                compare_cursor(2, position, route, budget);
                ++count;
            }

    auto s = cursor(2, node(0), Route::automatic);
    guest::Cpu c(*s);
    {
        Scope<bool(State&)> probe(dispatch_probe, intercept);
        require(owner::next_item(c, list, back) == fresh && c.u32(list + 12) == node(0), "Cursor probe skipped");
    }
    Watch w(*s);
    {
        Scope<compat::RoutineObserver> hook(record_list_diagnostics(*s).observer, &w);
        require(owner::next_item(c, list, back) == data(0) && w.calls == 1 && w.returns == 1,
                "Cursor boundary observer");
    }
    {
        Scope<MemoryObserver> hook(s->memory.observer, &w);
        require(owner::next_item(c, list, back) == data(1) && w.stores == 1, "Cursor store observer");
    }
    {
        Scope<MemoryObserver> hook(s->memory.date_observer, &w);
        require(!owner::next_item(c, list, back) && w.loads == 1, "Cursor read observer");
    }
    c.put32(list + 12, node(0));
    require(owner::next_item(c, list, forward) == list && c.u32(list + 12) == node(0), "Return at entry");
    std::cout << count << " cursor route comparisons, probe and observer checks\n";
}
} // namespace cm::checks::lists
