#include "display_detail.hpp"
#include "gui_utils_adapter.hpp"
#include "match_replay.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::gui {
using namespace cm::checks::isolated;
namespace owner = cm::aot::gui_utils;

void exercise(State& initial) {
    constexpr Word root = world_scratch, table = root + 0x3000, choices = root + 0x140000;
    constexpr Word text = choices + 0x800, label = text + 128, doc = label + 16;
    constexpr Word top = doc + 32, bottom = top + 4;
    map_world_scratch(initial, root, 0x150000);
    guest::Cpu c(initial);
    c.set(2, toc);
    c.put32(toc - 0x7bb0, root);
    c.put32(root + 0x24, table);
    c.put32(top, 75);
    c.put32(bottom, 540);
    const auto put = [&](Word at, std::string_view value) {
        for (char ch : value) c.put8(at++, ch);
        c.put8(at, 0);
    };
    put(text, "North United");
    put(label, "North");
    c.put32(doc, text);
    for (Word i = 0; i < 7; ++i) {
        const auto at = choices + 212 * i;
        c.put16(at, 0xffff);
        c.put8(at + 4, 'G' - i);
        c.put32(at + 204, 200 + i);
        c.put32(at + 208, 400 + i);
    }
    DeterministicWorld<owner::entries, gui_utils_diagnostics> world(initial);
    guest::Cpu current(world.state());
    const auto areaCount = [&] { return current.u16(table + display::table::area_count); };
    const auto controlCount = [&] { return current.u16(table + display::table::guio_count); };
    require(world.invoke(0x1074a350, {110, 140, 780, 545, 2, 0, 3, 3},
                         {0xffff, text, label, 2005, choices, 0}) == 1, "Panel with link");
    require(world.invoke(0x1074a500, {110, 140, 780, 545, 2, 0, 3, 3}, {0xffff, doc}) == 1, "Borrowed text");
    require(areaCount() == 2 && current.u32(doc) == text, "Borrowed document lifetime");
    world.compare("Panels");

    const Word before = controlCount();
    require(world.invoke(0x1074a650, {110, 140, 780, 545, 3, 2, 1, 5}, {choices, 1, 1}) == 1, "Sorted grid");
    require(controlCount() == before + 5 && current.u8(choices + 4) == 'G', "Grid altered source or dropped cells");
    require(world.invoke(0x1074aa90, {choices, 7, 401, top, bottom, 1}) == 1, "Split tabs");
    require(controlCount() == before + 12 && areaCount() == 7, "Two strips and tables");
    require(current.u32(top) == 120 && current.u32(bottom) == 495, "Tab bounds");
    world.compare("Grid and tabs");
    require(world.invoke(0x1074b0a0, {1, 0}) == 1, "Navigation");
    require(world.invoke(0x1074b270, {780, 125, 2, 11, 32, 33, 34, 35}) < 700, "Page buttons");
    require(controlCount() == before + 19, "Navigation and pager controls");
    world.compare("Page navigation");
    std::cout << "Screen builders: " << world.checked_calls() << " calls with " << areaCount()
              << " areas and " << controlCount() << " controls\n";
    world.check_corruption(bottom + 3);
}
}
int main(int argc, char** argv) try {
    using namespace cm::checks::gui;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
