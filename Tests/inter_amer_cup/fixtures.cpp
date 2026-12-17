#include "fixtures.hpp"
#include "fix_man_adapter.hpp"
#include "match_replay.hpp"
#include "platform.hpp"
#include "routine_check.hpp"
#include "semantic_io_checks.hpp"
#include <algorithm>

namespace cm::aot {
bool retirement_fixture_reference(State&);
}

namespace cm::aot::inter_amer_cup::checks {
using cm::semantic_io_checks::require;
void initialize_at(State& s, std::uint32_t call_site) {
    Cpu c(s);
    const auto stack = c.sp();
    s.pc = call_site;
    run_until(s, call_site + 4);
    require(s.pc == call_site + 4 && c.sp() == stack && !s.native_scope && !s.dispatch_scope,
            "Ruling-body initializer did not return to its caller");
}
void call(Cpu& c, std::uint32_t entry, std::initializer_list<std::uint32_t> arguments) {
    unsigned reg = 3;
    for (auto value : arguments) c.set(reg++, value);
    c.call(entry, sentinel);
    require(c.s.pc == sentinel, "Retirement dependency did not return");
}
std::uint32_t word(const Row& row, unsigned offset, unsigned size) {
    std::uint32_t value = 0;
    for (unsigned i = 0; i < size; ++i) value = (value << 8) | row.at(offset + i);
    return value;
}
std::uint32_t cup_id(Cpu& c) {
    const auto id = c.u32(c.toc(-0x6af8));
    require(id < c.u32(c.toc(-0x7b60)), "Missing competition identity");
    return id;
}
Rows rows(Cpu& c, std::uint32_t manager) {
    Rows result;
    const auto bodies = c.u8(c.toc(-0x73f0));
    for (unsigned day = 0; day < 366; ++day)
        for (unsigned slot = 0; slot < 3; ++slot) {
            const auto lists = c.u32(manager + day * 12 + slot * 4);
            for (unsigned body = 0; body < bodies; ++body) {
                const auto list = c.u32(lists + body * 4);
                unsigned count = 0;
                for (auto node = c.u32(list + 4); node; node = c.u32(node + 8)) {
                    require(c.u16(node + 4) == 0x50, "Fixture payload size changed");
                    result.push_back(c.s.memory.copy_out(c.u32(node), 0x50));
                    require(++count <= unsigned(c.u16(list)), "Fixture list cycle/count");
                }
                require(count == c.u16(list), "Fixture list count changed");
            }
        }
    std::ranges::sort(result);
    return result;
}
std::uint32_t new_manager(Cpu& c, unsigned year, bool original_reader) {
    call(c, 0x10773520, {0x1184});
    const auto manager = c.r(3);
    require(manager != 0, "Cannot allocate fixture manager");
    if (original_reader) {
        // FIX_MAN now calls its reader directly in C++. Enter the generated
        // constructor to dispatch the unfiltered reference at its call site.
        static unsigned entries;
        require(!dispatch_probe, "Unexpected FIX_MAN dispatch probe");
        entries = 0;
        dispatch_probe = [](State& s) {
            if (s.pc == 0x1048a930) ++entries;
            return s.pc >= 0x1048a930 && s.pc < 0x1048ad10 && retirement_fixture_reference(s);
        };
        c.set({{3, manager}, {4, year}, {5, 0}, {6, 0}});
        c.set_lr(sentinel);
        try {
            fix_man_run_original(c.s, 0x10487ff0);
        } catch (...) {
            dispatch_probe = nullptr;
            throw;
        }
        dispatch_probe = nullptr;
        require(entries == 1 && c.s.pc == sentinel, "Unfiltered fixture reader must run once");
    } else {
        call(c, 0x10487ff0, {manager, year, 0, 0});
    }
    require(c.r(3) == manager && c.u8(c.toc(-0x7bac)), "Fixture constructor/reader failed");
    return manager;
}

std::unique_ptr<State> world(const char* snapshot, const char* game, const std::filesystem::path& root) {
    std::filesystem::create_directories(root / "Files");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, snapshot);
    Cpu c(*state);
    // In an event import the application TOC is in the caller's linkage area.
    if (!c.r(2)) c.set(2, c.u32(c.sp() + 0x14));
    require(c.r(2) == 0x108bba90, "Not a native or event-boundary game snapshot");
    state->budget = state->executed + 1000000000;
    state->platform = std::make_shared<NativePlatform>(game, root, AudioMode::offline, EventMode::isolated);
    return state;
}

void isolate_factory(Cpu& c) {
    const auto bodies = c.toc(-0x7b44);
    c.put8(c.toc(-0x7bac), 1);
    for (unsigned i = 0; i < 34; ++i)
        if (i != 2) c.put32(bodies + i * 0x4c + 8, 0);
}

} // namespace cm::aot::inter_amer_cup::checks
