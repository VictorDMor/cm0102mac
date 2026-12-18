#include "fixture.hpp"
#include "match_replay.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include "linked_text_adapter.hpp"

namespace cm::checks::linked_text {
namespace {
void exercise_world(State& initial) {
    constexpr Word doc = world_scratch, dup = doc + 0x20, body = doc + 0x100, tag = doc + 0x200,
                   tail = doc + 0x300, position = doc + 0x400, club = doc + 0x600, multi = doc + 0x700;
    // Use the captured fonts with a fresh control table. Area -1 adds
    // controls to the table's own list, without an enclosing grid.
    constexpr Word display = doc + 0x1000, table = doc + 0x4000;
    map_world_scratch(initial, doc, 0x140000);
    guest::Cpu c(initial);
    c.set(2, toc);
    c.put32(toc - 0x7bb0, display);
    c.put32(display + 0x24, table);
    c.put32(c.sp() + 0x38, 1);
    c.put32(position, 7);
    const auto put = [&](Word address, std::string_view value) {
        for (auto ch : value) c.put8(address++, ch);
        c.put8(address, 0);
    };
    put(body, "Blue Blue");
    put(tag, "Blue");
    put(tail, " club");
    put(multi, "Blue\nBlue ?");

    DeterministicWorld<owner::entries, linked_text_diagnostics> world(initial);
    guest::Cpu current(world.state());
    require(world.invoke(0x1074b6e0, {doc, 0}) == doc, "Construct");
    require(!world.invoke(0x1074bcd0, {doc, 0, 100, 320, position, 3, 0xffff, 0}), "Empty document");
    require(world.invoke(0x1074b960, {doc, body}) == 1, "Initialize through append");
    require(world.invoke(0x1074b960, {doc, tail}) == 1, "Append");
    require(world.invoke(0x1074bab0, {doc, tag, 2005, club}) == 1, "Add a link");
    require(world.invoke(0x1074bab0, {doc, tag, 2005, club}) == 1, "Duplicate link");
    require(!world.invoke(0x1074bab0, {doc, tag, 2005, club + 4}), "Conflicting link");
    require(world.invoke(0x1074b730, {dup, doc}) == dup, "Duplicate document");
    const auto check = [&](Word address) {
        auto p = current.u32(address);
        for (auto ch : std::string_view("Blue Blue club")) require(current.u8(p++) == ch, "Text");
        require(!current.u8(p), "Text terminator");
        const auto links = current.u32(address + 4);
        require(current.u16(links) == 1, "Link count");
        const auto node = current.u32(links + 4);
        require(current.u16(node + 4) == 208, "Link size");
        const auto payload = current.u32(node);
        require(current.u32(payload + 200) == 2005 && current.u32(payload + 204) == club, "Destination");
        return payload;
    };
    require(check(doc) != check(dup) && current.u32(doc) != current.u32(dup), "Deep copy");
    const auto control = [&](Word i, Word y, Word type) {
        const Word at = table + 0xba864 + i * 0x17c;
        require(current.u32(at + 0x0c) == type && current.u32(at + 0x24) == y, "Control row and type");
        if (type == 2)
            require(current.u32(at + 8) == 2005 && current.u32(at + 0x48) == club, "Clickable destination");
        return at;
    };
    require(world.invoke(0x1074bcd0, {doc, 0xffffffff, 100, 760, position, 3, 0x1f, 1}) == 1, "Render");
    require(current.u16(table + 0x129da6) == 3 && current.u16(table + 0x12a8fe) == 3 &&
                current.u32(position) == 7,
            "One centered row and two links");
    const auto line = control(0, 7, 1), first = control(1, 7, 2), second = control(2, 7, 2);
    require(current.u32(line + 0x10) == current.u32(first + 0x10) &&
                current.u32(first + 0x18) == current.u32(second + 0x10) &&
                current.u32(second + 0x18) < current.u32(line + 0x18),
            "Hits follow the first and second occurrences");
    world.compare("Linked document");

    // Replacing the text retains the links. The one-row budget forces
    // a second pass that shortens the right edge by the scrollbar width.
    require(world.invoke(0x1074b830, {doc, multi}) == 1, "Replace");
    require(world.invoke(0x1074bcd0, {doc, 0xffffffff, 100, 760, position, 3, 0x1f, 0}) == 1, "Wrap");
    require(current.u16(table + 0x129da6) == 7 && current.u16(table + 0x12a8fe) == 7 &&
                current.u32(position) == 8,
            "Two rows and one link on each");
    require(current.u32(control(3, 7, 1) + 0x18) == 738 && current.u8(control(4, 8, 1) + 0x7c) == '|' &&
                current.u8(current.u32(doc) + 9) == '|',
            "Narrowed row and protected space");
    control(5, 7, 2);
    control(6, 8, 2);
    world.compare("Reflowed document");
    require(world.invoke(0x1074c570, {doc}) == 1 && !current.u32(doc) && !current.u32(doc + 4), "Clear");
    check(dup);
    require(world.invoke(0x1074b7c0, {dup, 0}) == dup, "Destroy");
    world.compare("Freed document");
    std::cout << "Linked text world: " << owner::entries.size() << " entries, " << world.checked_calls()
              << " calls, two layouts, seven controls, deep copy and conflict verified\n";
    world.check_corruption(dup + 3);
}
} // namespace
} // namespace cm::checks::linked_text
int main(int argc, char** argv) try {
    using namespace cm::checks::linked_text;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise_world(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
