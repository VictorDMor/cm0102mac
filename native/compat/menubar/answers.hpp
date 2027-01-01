#pragma once
#include "advance.hpp"
#include "restart_game.hpp"
#include <bit>

namespace cm::aot::menubar {
// The result of a modal belongs to the screen directory. Each action
// checks the live command again because handlers may replace it.
struct Answers : Advance {
    // The isolated comparator observes the two original calls. In the
    // application each of them first offers the restart to the Mac host.
    bool isolated;
    Answers(State& s, Word entry, Port* port) : Advance(s, entry, port), isolated(port != nullptr) {}
    void restart(Word back) {
        if (isolated || !restart_game(c.s, back - 4)) invoke<0x1076f880>(back);
    }

    Word response() const { return directory() + 0x2581a4; }
    Word question() const { return c.r(20); }
    Word readAnswer(unsigned reg, unsigned value = 0) {
        c.set(reg, directory() + 0x260000);
        const Word word = keep(value, c.u32(response()));
        c.set(reg, response());
        return word;
    }
    bool confirmed(Word answer, Word expected = 2) {
        const Word code = keep(0, answer & 255);
        c.compare_logical(0, code, expected);
        return code == expected;
    }
    bool asked(Int which) { return equal(keep(0, c.u32(question())), which); }
    void clear(Word field) { c.put32(field, keep(0, 0)); }
    void nameColors(Word person, Word offset, Word back) {
        c.put16(at(offset + 2), invoke<0x10355d30>(back, {1}));
        c.put16(at(offset), invoke<0x10355d30>(back + 12, {0}));
        invoke<0x100caeb0>(back + 36, {person, at(offset + 0x1084), 200, 1});
        Word team = keep(3, c.u32(person + 36));
        if (!present(team)) {
            team = keep(3, c.u32(person + 32));
            if (!present(team)) return;
            back += 32;
        }
        invoke<0x100c7a50>(back + 64, {team, 1, at(offset + 2), at(offset)});
    }
    void prompt(Word title, Word label, Word colors, Word mode, Word back) {
        c.set(6, c.u16(at(colors + 2)));
        c.set(4, c.r(3));
        c.set(0, c.u16(at(colors)));
        c.set(5, label);
        c.set(7, std::int16_t(c.r(6)));
        c.set(3, title);
        c.set(8, std::int16_t(c.r(0)));
        c.set({{6, 1}, {9, mode}});
        invoke<0x100f05a0>(back);
    }

    bool holiday() {
        c.set({{3, 0}, {16, directory() + 0x260000}});
        c.put32(question(), 0);
        if (confirmed(readAnswer(16))) {
            c.put32(response(), 0);
            if (!local()) {
                const Int players = keep(0, std::int16_t(invoke<0x1073e9b0>(0x102a62e8, {directory()})));
                c.compare(0, players, 1);
                if (players <= 1) {
                    c.set(0, c.i16(active()));
                    c.set(3, 1);
                    c.set(0, c.r(0) * 704);
                    c.set(4, directory() + c.r(0));
                    c.set(13, c.u32(c.r(4) + 4));
                    nameColors(c.r(13), 96, 0x102a630c);
                    c.set(13, format(0x102a6378, text(), 0x5e4));
                    format(0x102a6388, at(0x101c), 0x5d5);
                    prompt(at(0x10e4), c.r(13), 96, 9, 0x102a63b0);
                    return true;
                }
            }
            invoke<0x10147fd0>(0x102a63c8, {manager(), 1, 0});
            holiday_return::started(c.s);
            stamp(0x102a63cc);
            invoke<0x10740070>(0x102a63e4, {directory()});
            c.set(3, directory() + selected());
            c.set(3, c.u32(c.r(3) + 4));
            const Word club = keep(4, c.u32(c.r(3) + 36));
            if (present(club)) {
                load(3, -0x7b40);
                c.set(3, c.u32(c.r(3)));
                invoke<0x1036ec30>(0x102a6410, {c.u32(c.r(3) + 0x988)});
            }
        }
        clear(response());
        return false;
    }
    void restoreSquad(Word person) {
        if (!present(keep(0, c.u32(person + 36)))) return;
        if (!flag(invoke<0x10149df0>(0x102a650c, {manager(), 3, person}))) return;
        c.set(31, invoke<0x1014a1a0>(0x102a6520, {manager(), person}));
        c.set(3, c.u32(c.r(22)));
        invoke<0x103afff0>(0x102a653c, {c.r(3), c.u32(person + 36), 0, 0, 0});
        c.set(16, 0);
        for (;;) {
            const Int i = keep(0, std::int8_t(c.r(16)));
            c.compare(0, i, 16);
            if (i >= 16) return;
            const Int number = keep(0, c.u32(c.r(31)));
            c.compare(0, number, -1);
            if (number >= 0) {
                c.set(0, Word(number) * 112);
                c.set(3, c.u32(c.r(14)));
                c.set(4, c.u32(person + 36));
                const Word player = keep(6, c.r(3) + c.r(0));
                const Word club = keep(0, c.u32(player + 36));
                c.compare_logical(0, club, c.r(4));
                if (club == c.r(4))
                    invoke<0x103af9d0>(0x102a6580, {c.u32(c.r(22)), c.r(4), c.r(16), player, 0});
            }
            c.set({{31, c.r(31) + 8}, {16, c.r(16) + 1}});
        }
    }
    void team() {
        c.set({{4, 0}, {19, directory() + 0x260000}});
        c.put32(question(), 0);
        const Word slot = keep(3, c.i16(active()));
        const Word answer = readAnswer(19);
        c.set(3, slot * 704);
        c.set(0, answer & 255);
        c.set(3, directory() + c.r(3));
        c.compare_logical(0, c.r(0), 1);
        const Word person = keep(17, c.u32(c.r(3) + 4));
        if ((answer & 255) == 1) {
            c.put32(response(), 0);
            invoke<0x10147fd0>(0x102a64d0, {manager(), 1, 0});
            stamp(0x102a64d4);
            invoke<0x10740070>(0x102a64ec, {directory()});
        } else restoreSquad(person);
        clear(response());
    }
    bool modal(Word back) {
        const Int result = keep(0, std::int16_t(invoke<0x10744020>(back, {directory()})));
        record(result);
        return result != 0;
    }
    void report(Word offset, Word title, Word label, Word back) {
        c.set(14, format(back, text(), label));
        c.set(13, format(back + 16, at(offset), title));
        invoke<0x10355cf0>(back + 24);
        colorDialog(back + 68);
    }
    bool saveResponse() {
        const Word choice = keep(0, c.u32(question()));
        if (!equal(choice, 7) && !equal(choice, 58) && !equal(choice, 62) && !equal(choice, 55)) return false;
        if (equal(choice, 58)) {
            c.set(3, directory() + 0x260000);
            if (!present(keep(0, c.u32(response())))) invoke<0x1013f680>(0x102a65e4, {c.u32(options()), 4096});
        }
        const Word code = keep(5, c.u32(question()));
        c.set(0, 0);
        c.set(3, c.u32(options()));
        c.set(4, 62 - code);
        c.put32(question(), 0);
        c.s.wr<1>(guest::reg::xer_ca, code <= 55);
        c.set(0, 55 - code);
        c.set(4, std::countl_zero(c.r(4)));
        c.set(0, std::countl_zero(c.r(0)));
        c.set({{14, code == 62}, {16, code == 55}});
        invoke<0x1013feb0>(0x102a6610);
        const Word path = readAnswer(4, 17);
        if (!present(path)) return false;
        c.set({{0, 0}, {3, directory()}});
        c.put32(response(), 0);
        if (modal(0x102a6630)) {
            report(0xf54, 0x595, 0x611, 0x102a6644);
            invoke<0x10773610>(0x102a6690, {path});
            return true;
        }
        c.set(6, c.u32(options()));
        invoke<0x10739890>(0x102a66b4, {path, 0, 0, c.r(6) + 268, 0});
        if (!flag(invoke<0x1034ba30>(0x102a66c0, {path, 22}))) {
            failed(path, true);
            return true;
        }
        invoke<0x10773610>(0x102a67a8, {path});
        if (flag(c.r(14))) restart(0x102a67b4);
        if (flag(c.r(16))) invoke<0x1076f7d0>(0x102a67c4, {0});
        invoke<0x10742ec0>(0x102a67d4, {directory(), 1, 0});
        return false;
    }
    void toggle(bool second) {
        c.set({{0, 0}, {13, directory() + 0x260000}});
        c.put32(question(), 0);
        if (equal(readAnswer(13), 2)) {
            if (second) {
                const bool set = flag(invoke<0x101484b0>(0x102a686c, {manager(), 0, 0}));
                invoke<0x10148660>(set ? 0x102a6884 : 0x102a6898, {manager(), !set, 0});
            } else {
                const bool set = flag(invoke<0x101481d0>(0x102a6804, {manager(), 0}));
                invoke<0x10148340>(set ? 0x102a681c : 0x102a6830, {manager(), !set, 0});
            }
        }
        clear(response());
    }
    bool unsaved(Word offset) {
        const Word first = keep(3, c.u32(history()));
        const Word last = keep(0, c.u32(history() + 4));
        put(offset, first);
        const Word year = keep(3, c.u16(date() + 2));
        const Word saved = keep(4, c.u16(at(offset + 2)));
        put(offset + 4, last);
        c.compare_logical(0, saved, year);
        bool older = saved < year;
        if (saved == year) {
            const Word then = keep(0, c.i16(at(offset)));
            const Word now = keep(4, c.i16(date()));
            const Word bits = now ^ then;
            carry(bits, 1);
            const Word half = keep(3, Int(bits) >> 1);
            older = (half - (bits & now)) >> 31;
        }
        if (flag(older)) return true;
        return flag(keep(0, c.u8(load(3, -0x6434))));
    }
    Result quit(bool exit) {
        if (exit) {
            const Word fallback = directory() + 0x25819e;
            c.set(3, directory() + 0x260000);
            c.set(0, c.i16(fallback));
            c.set(3, fallback);
            if (equal(c.r(0), 0x402)) c.put16(fallback, keep(0, 0));
        }
        c.set({{3, 0}, {13, directory() + 0x260000}});
        c.put32(question(), 0);
        if (equal(readAnswer(13), 2)) {
            c.put32(response(), 0);
            if (exit && !local()) return -12;
            const Word delta = exit ? 0x214 : 0;
            if (modal(0x102a68d0 + delta)) {
                if (exit) report(0xb6c, 0x6c2, 0x6d1, 0x102a6af8);
                else report(0xdc4, 0x652, 0x664, 0x102a68e4);
                return -4;
            }
            if (present(current()) && equal(keep(0, c.u8(current())), 2) && local() &&
                !flag(invoke<0x103557e0>(0x102a695c + delta)) && !modal(0x102a696c + delta) &&
                (!flag(keep(0, c.u8(load(3, -0x63c0)))) || unsaved(exit ? 108 : 116))) {
                if (exit) selectFile(0x102a6c14, 0x9dc, 0x713, 55);
                else selectFile(0x102a6a00, 0xc34, 0x6a9, 62);
                return -4;
            }
            if (exit) invoke<0x1076f7d0>(0x102a6c90, {0});
            else restart(0x102a6a78);
        }
        clear(response());
        return {};
    }
    Result answers() {
        c.set(20, directory() + 0x260000);
        c.set(0, c.u32(directory() + 0x2581a0));
        c.set(20, directory() + 0x2581a0);
        if (equal(c.r(0), 8) && holiday()) return -4;
        if (asked(9)) {
            c.set(0, 0);
            c.set(3, manager());
            c.put32(question(), 0);
            invoke<0x10147fd0>(0x102a643c, {c.r(3), 1, 0});
            stamp(0x102a6440);
            invoke<0x10740070>(0x102a6458, {directory()});
            if (confirmed(readAnswer(4))) {
                c.set({{0, 0}, {3, Word(-12)}});
                c.put32(response(), 0);
                return -12;
            }
            clear(response());
        }
        if (asked(42)) team();
        if (saveResponse()) return -4;
        if (asked(10)) toggle(false);
        if (asked(68)) toggle(true);
        if (asked(61)) {
            if (auto result = quit(false)) return result;
        }
        if (asked(11)) return quit(true);
        return {};
    }
};
} // namespace cm::aot::menubar
