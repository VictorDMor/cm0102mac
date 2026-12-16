#include "fixture.hpp"
#include "training_manager_adapter.hpp"
#include "routine_check.hpp"

namespace cm::checks::training {
namespace {
constexpr auto path = std::to_array<Word>({exchange_entry, apply_entry, find_entry});
auto nested() {
    auto state = adjustments(0, 2, 16);
    state->pc = exchange_entry;
    guest::Cpu c(*state);
    c.set(5, 0);
    return state;
}

std::vector<Word> observed;
bool observe(State& s) {
    if (std::ranges::find(path, s.pc) != path.end()) observed.push_back(s.pc);
    return false;
}

struct Visitor final : compat::RoutineObserver {
    enum class Mode { record, redirect, bad_stack, fault };
    Mode mode;
    std::vector<std::pair<Word, bool>> entered, left;
    explicit Visitor(Mode mode = Mode::record) : mode(mode) {}
    void enter(const State&, Word entry, bool original) override { entered.emplace_back(entry, original); }
    void leave(State& s, Word entry, bool, bool returned) override {
        left.emplace_back(entry, returned);
        if (entry != find_entry || !returned) return;
        if (mode == Mode::redirect) s.pc = 0x102065e0; // empty blr callback
        if (mode == Mode::bad_stack) s.wr<4>(4, s.r<4>(4) + 4);
        if (mode == Mode::fault) throw std::runtime_error("Injected callback failure");
    }
};
void selectors(const Image& expected, bool profile) {
    for (unsigned first = 0; first <= path.size(); ++first) {
        auto state = nested();
        auto& d = training_manager_diagnostics(*state);
        if (first < path.size()) d.entry_original.at(training_manager::Index::find(path[first])) = true;
        Visitor visitor;
        Scope<compat::RoutineObserver> guard(d.observer, &visitor);
        run_until(*state, return_sentinel);
        expected.compare(*state, "Nested training selection");
        require(!d.resume && !d.original_body && !d.original && visitor.entered.size() == path.size() &&
                    visitor.left.size() == path.size(),
                "Original selector leaked");
        for (unsigned j = 0; j < path.size(); ++j) {
            const auto entry = path[j];
            const auto i = training_manager::Index::find(entry);
            const bool original = profile || j >= first;
            const bool by_profile = profile && j != first;
            require(visitor.entered[j] == std::pair{entry, original} &&
                        visitor.left[path.size() - 1 - j] == std::pair{entry, true} && d.calls[i] == !original &&
                        d.returns[i] == !original && d.original_calls[i] == (original && !by_profile) &&
                        d.profile_original_calls[i] == by_profile && !d.exits[i],
                    "Nested route " + hex_address(entry));
        }
    }
}
void callbacks(const Image& expected) {
    using enum Visitor::Mode;
    for (auto mode : {record, redirect, bad_stack, fault}) {
        auto state = nested();
        auto& d = training_manager_diagnostics(*state);
        Visitor visitor(mode);
        Scope<compat::RoutineObserver> guard(d.observer, &visitor);
        observed.clear();
        Scope<bool(State&)> probe(dispatch_probe, mode == record ? observe : nullptr);
        bool interrupted = false;
        try {
            run_until(*state, return_sentinel);
        } catch (const std::logic_error& e) {
            if (mode != bad_stack ||
                std::string_view(e.what()) != "Native call returned on a different stack: 0x103d5a20")
                throw;
            interrupted = true;
        } catch (const std::runtime_error& e) {
            if (mode != fault || std::string_view(e.what()) != "Injected callback failure") throw;
            interrupted = true;
        }
        require(interrupted == (mode == bad_stack || mode == fault) && !d.resume && !d.original_body &&
                    visitor.entered.size() == path.size() && visitor.left.size() == path.size(),
                "Unexpected callback outcome");
        for (unsigned j = 0; j < path.size(); ++j) {
            const auto i = training_manager::Index::find(path[j]);
            const bool returned = !interrupted || path[j] == find_entry;
            require(d.calls[i] == 1 && d.returns[i] == returned && d.exits[i] == !returned &&
                        visitor.left[path.size() - 1 - j] == std::pair{path[j], returned},
                    "Callback outcome at " + hex_address(path[j]));
        }
        if (mode == record) require(std::ranges::equal(path, observed), "Dispatch probe skipped nested training");
        if (!interrupted) expected.compare(*state, "Training callback continuation");
    }
}
void checker(const Image& expected) {
    for (bool all : {false, true}) {
        RoutineChecker compare(
            [=](Word entry) {
                return entry == exchange_entry || (all && std::ranges::find(path, entry) != path.end());
            },
            1, 1);
        compare.strict_volatile = compare.compare_f1 = true;
        Scope<RoutineChecker> guard(routine_checker, &compare);
        auto state = nested();
        run_until(*state, return_sentinel);
        const auto& d = training_manager_diagnostics(*state);
        require(!compare.differences() && compare.totals().size() == (all ? path.size() : 1),
                "Training checker selection");
        for (auto entry : path) {
            const bool selected = all || entry == exchange_entry;
            require(d.returns.at(training_manager::Index::find(entry)) == selected &&
                        (!selected || compare.totals().at(entry).checked == 1),
                    "Training checker coverage");
        }
        expected.compare(*state, "Checked training return");
    }
}
} // namespace

void check_boundaries(bool profile) {
    auto reference = nested();
    training_manager_diagnostics(*reference).original = true;
    run_until(*reference, return_sentinel);
    const Image expected(*reference);
    selectors(expected, profile);
    if (!profile) {
        callbacks(expected);
        checker(expected);
    }
    std::cout << "Training nested selectors, returns and unwind checks passed\n";
}
} // namespace cm::checks::training
