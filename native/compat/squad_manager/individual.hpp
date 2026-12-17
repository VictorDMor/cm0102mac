#pragma once
#include "numbering.hpp"

namespace cm::aot::squad_manager {
struct Individual : Numbering {
    static constexpr Word choices = 0x38, taken = 0x40, squad = 0x74;
    void scan() {
        c.set({{3, c.sp() + taken}, {4, 0}, {5, rules::maximum_number}});
        clear(0x104ad874);
        c.set({{3, c.r(23)}, {4, c.sp() + squad}, {5, 0}});
        call.owned<try_modern_database>(0x100d06f0, 0x104ad884);
        order(squad, rules::maximum_number, 0x104ad898);
        c.set({{25, c.sp() + squad}, {26, 0}});
        while (below(26, rules::maximum_number)) {
            c.s.step(0x104ad8a4);
            inspect();
            c.set({{25, c.r(25) + 4}, {26, c.r(26) + 1}});
        }
        c.set({{3, c.sp() + choices}, {4, Word(-1)}, {5, rules::preference_slots}});
        clear(0x104ad944);
    }
    bool regular(unsigned reg) {
        c.compare_logical(0, c.r(reg), 0);
        if (!c.r(reg)) return true;
        c.set(3, c.u32(c.r(reg)));
        c.set(0, c.u32(c.r(30)));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(3)) < std::int32_t(c.r(0));
    }
    bool has_profile() {
        c.compare_logical(0, c.r(4), 0);
        if (!c.r(4)) return false;
        c.set(0, c.u32(c.r(4) + Person::player));
        c.compare_logical(0, c.r(0), 0);
        return c.r(0) != 0;
    }
    void inspect() {
        c.set(4, c.u32(c.r(25)));
        if (!has_profile() || !regular(4)) {
            // The second read can see a new player link.
            if (!has_profile() && c.r(4)) {
                c.set(0, 0);
                c.put32(c.r(25), 0);
            }
            return;
        }
        c.set({{3, c.r(22)}, {5, c.r(23)}});
        call.manager(0x104add10, 0x104ad900);
        if (magnitude(0x104ad908, 4)) {
            c.set(3, c.sp() + taken);
            c.set(0, c.r(4) - 1);
            c.set(4, 1);
            c.put8(c.r(3) + c.r(0), 1);
        }
    }

    int rating(rules::Rating field) {
        using namespace database::player;
        constexpr std::array fields{
            goalkeeper,           defender, sweeper, right, left, midfielder, defensive_midfielder,
            attacking_midfielder, attacker};
        const auto value = c.i8(c.r(3) + fields[std::size_t(field)]);
        c.set(0, Word(value));
        c.compare(0, value, rules::natural);
        return value;
    }
    void prepare_choices(rules::Preferences list) {
        if (list.count) {
            // The final preference stays in r3. An empty list leaves
            // even the terminator from the previous player untouched.
            for (Word i = 0; i < list.count; ++i) c.set(list.count + 2 - i, list.first + i);
            c.set(0, Word(-1));
            for (Word i = 0; i < list.count; ++i) c.put8(c.sp() + choices + i, c.r(list.count + 2 - i));
            c.put8(c.sp() + choices + list.count, c.r(0));
        }
    }
    bool try_preferred() {
        c.set({{28, c.sp() + choices}, {3, c.sp() + taken}, {25, 0}});
        while (below(25, rules::preference_slots)) {
            c.s.step(0x104adaf4);
            c.set(31, Word(std::int8_t(c.r(25))));
            c.set(0, Word(c.i8(c.r(28) + c.r(31))));
            c.compare(0, std::int32_t(c.r(0)), -1);
            if (c.r(0) == Word(-1)) break;
            c.set(0, Word(c.i8(c.r(3) + c.r(0))));
            call.record(c.r(0));
            if (!c.r(0)) {
                const bool positive = managed(c.r(23), 0x104adb2c);
                const Word index = c.u8(c.r(28) + c.r(31));
                offer(index, positive, c.r(22), c.r(26), c.r(23), positive ? 0x104adb50 : 0x104adb70);
                c.set(0, c.u8(c.r(28) + c.r(31)));
                c.set({{3, c.sp() + taken}, {4, 1}, {0, Word(std::int8_t(c.r(0)))}});
                c.put8(c.r(3) + c.r(0), 1);
                break;
            }
            c.set(25, c.r(25) + 1);
        }
        c.set({{0, Word(std::int8_t(c.r(25)))}, {3, c.sp() + choices}});
        c.set(0, Word(c.i8(c.r(3) + c.r(0))));
        c.compare(0, std::int32_t(c.r(0)), -1);
        return c.r(0) != Word(-1);
    }
    bool available(bool later) {
        c.set(25, Word(std::int8_t(c.r(31))));
        c.set(0, Word(c.i8(c.r(28) + c.r(25))));
        call.record(c.r(0));
        if (c.r(0)) return false;
        const bool positive = managed(c.r(23), later ? 0x104adbe8 : 0x104adc90);
        const auto back = later ? (positive ? 0x104adc08 : 0x104adc24) : (positive ? 0x104adcb0 : 0x104adccc);
        offer(c.r(31), positive, c.r(22), c.r(26), c.r(23), back);
        c.set(0, 1);
        c.put8(c.r(28) + c.r(25), 1);
        return true;
    }
    void try_later(Word first, int limit) {
        c.set({{28, c.sp() + taken}, {31, first}});
        while (below(31, limit)) {
            c.s.step(0x104adbc0);
            if (available(true)) break;
            c.set(31, c.r(31) + 1);
        }
    }
    void try_earlier(Word first) {
        c.set({{28, c.sp() + taken}, {31, first}});
        for (;;) {
            call.byte(31);
            if (std::int32_t(c.r(0)) < 0) break;
            c.s.step(0x104adc68);
            if (available(false)) break;
            c.set(31, c.r(31) - 1);
        }
    }
    bool assigned(Word back = 0x104adc54) {
        c.set({{3, c.r(22)}, {4, c.r(26)}, {5, c.r(23)}});
        call.manager(0x104add10, back);
        return call.byte(3);
    }
    void assign() {
        c.set({{27, 0}, {29, 0}});
        while (below(27, rules::maximum_number)) {
            c.s.step(0x104ad950);
            c.compare_logical(0, c.r(24), 0);
            if (c.r(24)) {
                if (call.byte(27)) break;
                c.set(26, c.r(24));
            } else {
                c.set(3, c.sp() + squad);
                c.set(26, c.u32(c.r(3) + c.r(29)));
            }
            c.compare_logical(0, c.r(26), 0);
            if (c.r(26) && regular(26) && !assigned(0x104ad99c)) {
                c.set(3, c.u32(c.r(26) + Person::player));
                rules::assign_missing(*this);
            }
            c.set({{29, c.r(29) + 4}, {27, c.r(27) + 1}});
        }
    }
};
inline void assign_remaining(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ad840, services);
    auto& c = call.cpu;
    call.save<22>();
    c.set(24, c.r(5));
    call.record(c.r(24));
    c.set(30, c.toc(slot::people));
    c.set({{22, c.r(3)}, {23, c.r(4)}});
    call.push(0x170);
    // A null initial request exits here. Once the lookup has started,
    // a changed target switches the traversal to the whole sorted list.
    if (!(c.cr(0) & 2)) {
        Individual player{{call, c}};
        player.scan();
        player.assign();
    }
    call.finish<22>(0x170, c.r(3));
}
} // namespace cm::aot::squad_manager
