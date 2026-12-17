#include "matches.hpp"
#include "compat/virtual_staff/release.hpp"
#include "engine_initialization_fixtures.hpp"
#include <cstdlib>
#include <string_view>

namespace cm::aot {
extern void (*graph_carbon_leaver_probe)(State&, std::uint32_t);
}

namespace cm::checks::virtuals {
void check_boundaries();
void check_template_search();
namespace {
using namespace matches;
using cm::engine_initialization_checks::NativeEnvironment;
Word operate(State& s, Word entry, Word object, Word argument = 0) {
    guest::Cpu c(s);
    const auto initial = c.sp();
    c.set({{3, object}, {4, argument}, {5, 8}});
    c.set_lr(return_sentinel);
    s.pc = entry;
    run_until(s, return_sentinel);
    require(c.sp() == initial && s.pc == return_sentinel && !s.native_scope && !s.dispatch_scope, "Production return");
    return c.r(3);
}
void prepare_removal(State& s) {
    guest::Cpu c(s);
    c.put32(game + 0x1c, home);
    c.put32(game + 0x20, away);
    c.put32(first, game);
    c.put32(first + 4, 0xfffe5aa5);
    operate(s, 0x10738c00, list);
    for (Word n = 0; n < 2; ++n) require(operate(s, append, list, first), "Match registration");
    require(c.u16(list) == 2, "Expected two records");
}
void resumed_removal(const State& seed, bool watched) {
    auto old = clone(seed), modern = clone(seed);
    NativeEnvironment environment(*old, *modern);
    for (State* s : {old.get(), modern.get()}) prepare_removal(*s);
    constexpr auto index = record_list::Index::find(erase);
    auto& d = record_list_diagnostics(*modern);
    const auto before = d.calls[index], originals = d.original_calls[index];
    d.resume = erase;
    record_list_diagnostics(*old).entry_original[index] = true;
    for (State* s : {old.get(), modern.get()}) {
        Effects effects;
        effects.state = s;
        Scope<MemoryObserver> reads(s->memory.date_observer, watched ? &effects : nullptr);
        guest::Cpu c(*s);
        const auto tail = c.u32(list + 8);
        operate(*s, release, manager, game);
        require(c.u16(list) == 1 && c.u32(list + 4) == tail && c.u32(list + 8) == tail, "Duplicate match removal");
        require(!record_list_diagnostics(*s).resume, "Unconsumed list resume");
    }
    require(d.calls[index] == before && d.original_calls[index] == originals, "Selected a resumed list method twice");
    Image(*old).compare(*modern, "Resumed match removal");
    record_list_diagnostics(*old).entry_original[index] = false;
    for (State* s : {old.get(), modern.get()}) {
        operate(*s, release, manager, game);
        require(!guest::Cpu(*s).u16(list) && s->allocated == seed.allocated, "Missing final removal");
    }
    require(d.calls[index] == before + 1, "Resume leaked to the next removal");
    Image(*old).compare(*modern, "Final match removal");
}

struct DialogReached {};
void report(const State& seed, bool watched) {
    // An invalid independent reservation must format its real source
    // and line. Stop before the modal UI, even on a filtered report.
    auto old = clone(seed), modern = clone(seed);
    virtual_staff_diagnostics(*old).original = true;
    static unsigned visits;
    Scope<void(State&, Word)> leaves(graph_carbon_leaver_probe, [](State& s, Word entry) {
        guest::Cpu c(s);
        const bool version = visits++ == 0;
        require(entry == (version ? 0x10768810u : 0x10769b60u) && s.pc == entry &&
                    c.lr() == (version ? 0x10431f7cu : 0x10431fa8u),
                "Repeated or missing Carbon service");
        if (!version) {
            require(c.r(4) == c.toc(-0x7ba8) && c.u8(c.r(4)) && !c.r(5) && c.u8(c.toc(-0x7bac)), "Alert contents");
            throw DialogReached{};
        }
    });
    for (State* s : {old.get(), modern.get()}) {
        guest::Cpu c(*s);
        c.put8(c.toc(-0x7bac), 1);
        Effects effects;
        effects.state = s;
        Scope<MemoryObserver> reads(s->memory.date_observer, watched ? &effects : nullptr);
        visits = 0;
        try {
            c.set({{3, manager}, {4, 0xffffffff}, {5, 0}});
            c.set_lr(return_sentinel);
            s->pc = bases;
            run_until(*s, return_sentinel);
        } catch (const DialogReached&) {
            require(visits == 2 && !s->native_scope && !s->dispatch_scope, "Alert unwind");
            continue;
        }
        throw std::runtime_error("Missing alert");
    }
    Image(*old).compare(*modern, "Filtered report");
}
} // namespace
void production(const std::filesystem::path& directory, bool filtered) {
    auto seed = std::make_unique<State>();
    load_program(*seed, directory);
    seed->budget = 100000000;
    seed->memory.map(fixture, 0x4000);
    if (filtered) {
        const auto* only = std::getenv("CM_GRAPH_CARBON_ONLY");
        require(only && std::string_view(only) == "0x1076ca50", "Expected filtered Carbon dialogs");
        for (bool watched : {false, true}) report(*seed, watched);
        std::cout << "Filtered source alert, version and dialog boundaries passed\n";
        return;
    }
    check_boundaries();
    check_template_search();
    for (bool observed : {false, true}) resumed_removal(*seed, observed);
    std::cout << "Virtual staff list continuations, removals and original resumes passed\n";
}
} // namespace cm::checks::virtuals
int main(int argc, char** argv) try {
    cm::semantic_io_checks::require(argc == 2 || (argc == 3 && std::string_view(argv[2]) == "--filtered-dialogs"),
                                    "Expected original fixture directory");
    cm::checks::virtuals::production(argv[1], argc == 3);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
