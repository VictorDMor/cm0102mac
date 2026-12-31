#pragma once
#include "appearance.hpp"
#include "compat/gui_utils/choices.hpp"
#include "start_screen.hpp"

namespace cm::aot::setup_start {
struct Builder : Launch {
    using Launch::Launch;
    static constexpr Word frame = 0x1b40, capacity = 25;
    using Choice = gui_utils::Choice;
    Word destructor{}, disabledInk{}, title{};
    Word choices() const { return c.sp() + 0x668; }
    Choice row(start_screen::Choice action) const { return {choices() + (action - 1) * Choice::bytes}; }

    template <Word target> void storage(Word back) {
        auto& s = c.s;
        service<target, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    void begin() {
        save<24>();
        destructor = load(29, -0x7a5c);
        disabledInk = load(28, -0x7bc4);
        title = load(25, -0x7bb8);
        manager.base = load(30, -0x7bb0);
        pool = load(31, -0x4e18);
        const Word constructor = c.toc(-0x7a58);
        push(frame);
        c.set({{3, choices()}, {4, constructor}, {5, destructor}, {6, Choice::bytes}, {7, capacity}});
        storage<0x10773320>(0x1033458c);
        const Word loading = c.toc(-0x62ac);
        c.put8(loading, 0);
        invoke<0x10712d00>(0x1033459c, {loading});
        const Word background = keep(27, invoke<0x10355cf0>(0x103345a0));
        const Word ink = keep(26, invoke<0x10355d30>(0x103345ac, {1}));
        const Word paper = invoke<0x10355d30>(0x103345b8, {0});
        invoke<0x10744250>(0x103345cc, {manager.base, paper, ink, background});
        invoke<0x102a1070>(0x103345d8, {4, 0});
        invoke<0x10727890>(0x103345e4, {title, pool + 0x3e});
        invoke<0x107442f0>(0x103345f0, {manager.base, title});
    }
    // Both searches close their own cursor, including a failed first lookup.
    // Only the low byte of the search result determines availability.
    Word search(Word folder, Word cursor, Word back) {
        c.set({{3, folder}, {4, pool}});
        owned<try_modern_utils>(0x10746280, back);
        const Word result = invoke<0x10739690>(back + 12, {c.r(3), cursor, 0});
        const Word status = keep(25, Word(std::int8_t(result)));
        invoke<0x107156a0>(back + 24, {cursor});
        return status;
    }
    void caption(start_screen::Choice action, Word text, Word back) {
        invoke<0x10727890>(back, {row(action).label(), pool + text});
    }
    void selectable(start_screen::Choice action, bool enabled) {
        const auto item = row(action);
        if (!enabled) {
            const Word ink = c.u16(disabledInk);
            c.set({{4, Choice{choices()}.inkSlot()}, {5, ink}});
            c.put16(item.inkSlot(), ink);
        }
        c.put32(item.actionSlot(), enabled ? Word(action) : 0);
        keep(26, action);
    }
    void menu() {
        using namespace start_screen;
        keep(26, 0);
        caption(new_game, 0x49, 0x10334600);
        keep(27, row(new_game).actionSlot());
        keep(24, Choice::bytes);
        selectable(new_game, true);

        caption(quick_start, 0x58, 0x1033462c);
        const auto quickStatus = search(pool + 2, c.sp() + 0x358, 0x10334638);
        c.compare(0, std::int32_t(quickStatus), 0);
        selectable(quick_start, quickStatus == 0);

        const Word saves = c.u32(c.toc(-0x7ac8)) + 0xc;
        const bool hasSave = search(saves, c.sp() + 0x48, 0x1033469c) == 0;
        keep(25, hasSave);
        keep(24, 2 * Choice::bytes);
        c.set(5, hasSave);
        caption(start_screen::resume, 0x69, 0x103346d8);
        selectable(start_screen::resume, flag(hasSave));
        keep(24, 3 * Choice::bytes);
        caption(erase, 0x7c, 0x10334728);
        selectable(erase, flag(hasSave));
        keep(24, 4 * Choice::bytes);
        caption(start_screen::network, 0x8e, 0x10334778);
        selectable(start_screen::network, flag(c.u8(c.r(2) - 0x38b8)));

        caption(options, 0x9b, 0x103347cc);
        auto next = [&](start_screen::Choice previous, start_screen::Choice action, Word text, Word back) {
            selectable(previous, true);
            c.set(5, previous);
            caption(action, text, back);
        };
        next(options, hall_of_fame, 0xa9, 0x103347f4);
        next(hall_of_fame, credits, 0xb6, 0x1033481c);
        next(credits, web_sites, 0xc3, 0x10334844);
        selectable(web_sites, true);
    }
    void panels() {
        const Word args = c.sp() + 0x38;
        c.put32(args, choices());
        c.put32(args + 4, 0);
        c.put32(args + 8, 0);
        c.set({{3, 110}, {4, 145}, {5, 780}, {6, 535}, {7, 2}, {8, 6}, {9, 3}, {10, start_screen::web_sites}});
        owned<try_modern_gui_utils>(0x1074a650, 0x1033488c);
        const Word first = invoke<0x1073eb00>(0x10334898, {manager.base, 0});
        c.set({{3, std::int8_t(first) == 0}, {4, 0}});
        owned<try_modern_gui_utils>(0x1074b0a0, 0x103348b0);
        if (!present(invoke<0x1073ef70>(0x103348bc, {manager.base, 0}))) return;
        c.put32(args, 0);
        c.put32(args + 4, 2);
        c.put32(args + 8, 0);
        c.put32(args + 12, Word(-1));
        const Word index = Word(c.i16(manager.base + 0x2c58));
        const Word display = c.u32(manager.base + 0x2c0 * index + 0x24);
        c.set({{3, display}, {4, 0}, {5, 0}, {6, 799}, {7, 599}, {8, 1}, {9, 0}, {10, 1}});
        owned<try_modern_display>(0x107198c0, 0x10334910);
    }
    void end() {
        c.set({{3, choices()}, {4, destructor}, {5, Choice::bytes}, {6, capacity}});
        storage<0x10773420>(0x10334924);
        finish<24>(frame, c.r(3));
    }
};
inline void buildScreen(State& s, Port* port) {
    Builder call(s, 0x10334550, port);
    call.begin();
    call.menu();
    call.panels();
    call.end();
}
} // namespace cm::aot::setup_start
