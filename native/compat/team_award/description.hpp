#pragma once
#include "team.hpp"
#include "compat/runtime/award_description.hpp"
#include "database_adapter.hpp"
#include "formatted_output_adapter.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::team_award {
struct Description : compat::AwardDescription<29, 31> {
    using AwardDescription::AwardDescription;
    Word at(Word offset) const { return c.sp() + offset; }
    Word label(Word i) const { return at(0xb8 + i * 200); }
    int count() const { return Int(c.r(22)); }

    // A story stores at most three staff keys, each with three name
    // parts. Resolve the displayed names even in headline mode. The
    // later link check validates each key against the current staff.
    void names() {
        c.set({{28, 0}, {26, at(0x40)}, {27, 0}, {23, at(0x64)}, {24, at(0x58)}, {25, at(0x4c)},
               {20, 6}, {21, 0}});
        for (int i = 0; ; ++i) {
            c.set(0, Word(i));
            c.compare(0, i, count());
            if (i >= count()) break;
            Word back = 0x1044b9b8;
            for (unsigned reg : {26, 23, 24, 25}) {
                const auto index = c.r(20);
                c.set(20, index + 1);
                const auto value = field(index, back);
                c.put32(c.r(reg) + c.r(28), value);
                back += 20;
            }
            c.set({{3, c.u32(c.r(23) + c.r(28))}, {6, label(i)}, {4, c.u32(c.r(24) + c.r(28))},
                   {7, 200}, {5, c.u32(c.r(25) + c.r(28))}, {8, 1}, {9, c.u32(c.r(26) + c.r(28))}});
            owned<try_modern_database>(0x100cb590, 0x1044ba1c);
            c.set({{28, c.r(28) + 4}, {27, c.r(27) + 200}, {21, Word(i + 1)}});
        }
    }

    void season() {
        const Word first = c.r(19), last = c.r(18);
        c.compare_logical(0, first, last);
        const bool span = first != last;
        if (span) {
            c.s.wr<1>(guest::reg::xer_ca, 0);
            c.set({{0, last - last % 100}, {6, last % 100}});
        }
        c.set({{3, at(0x70)}, {4, pattern(span ? 0x20e : 0x216)}, {5, first}});
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            span ? 0x1044ba74 : 0x1044ba88, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }

    void collective() {
        c.set({{3, c.r(22)}, {4, at(0x84)}, {5, 50}, {6, 1}});
        owned<try_modern_utils>(0x10746a70, 0x1044bb48);
        c.set(3, c.u8(at(0x84)));
        owned<try_modern_utils>(0x10746760, 0x1044bb50);
        c.put8(at(0x84), c.r(3));
        const auto offset = c.r(14) * 584;
        c.set({{5, offset}, {3, c.toc(-0x7be8)}, {0, at(0x70)}, {4, award()}, {9, at(0x84)}});
        c.set(11, c.u32(c.r(3)));
        const Word form = Word(c.i8(c.r(4) + 100)), club = c.r(11) + offset;
        c.set({{7, form}, {10, club + 0x221}, {4, c.r(4) + 48}, {5, Word(c.i8(club + 0x23b))}});
        arguments({c.r(4), c.r(0)});
        c.set({{6, c.r(5)}, {8, form}});
        format(0x4d3, 0x1044bba8);
    }

    void article() {
        season();
        for (int n : {1, 2, 3}) {
            c.compare(0, count(), n);
            if (count() != n) continue;
            const Word prize = award(), form = Word(c.i8(prize + 100));
            c.set({{5, form}, {6, form}, {7, label(0)}});
            if (n == 1) {
                c.set({{8, prize + 48}, {9, at(0x70)}});
                return format(0x219, 0x1044bab8);
            }
            c.set(8, label(1));
            if (n == 2) {
                c.set({{9, prize + 48}, {10, at(0x70)}});
                return format(0x2d3, 0x1044baf0);
            }
            c.set({{0, at(0x70)}, {9, label(2)}, {10, prize + 48}});
            arguments({c.r(0)});
            return format(0x3bd, 0x1044bb30);
        }
        collective();
    }

    void links() {
        c.compare(0, count(), 3);
        if (count() > 3) {
            c.set(3, c.toc(-0x7be8));
            c.set(0, c.r(14) * 584);
            const Word club = c.u32(c.r(3)) + c.r(0);
            return link(club + 0x221, 2005, club, 0x1044bc68);
        }
        c.set({{21, 0}, {18, at(0x40)}, {19, 0}, {16, at(0x64)}, {14, at(0x58)}, {13, at(0x4c)}});
        for (int i = 0; ; ++i) {
            c.set(0, Word(i));
            c.compare(0, i, count());
            if (i >= count()) return;
            c.set({{0, c.u32(c.r(18))}, {7, 0}, {3, c.u32(c.r(30))}});
            c.set({{20, c.r(0) * 112}, {4, c.u32(c.r(16))}, {5, c.u32(c.r(14))}, {6, c.u32(c.r(13))}});
            c.set(3, c.r(3) + c.r(20));
            owned<try_modern_database>(0x100cbde0, 0x1044bbfc);
            if (flag(c.r(3))) {
                c.set(0, c.u32(c.r(30)));
                link(label(i), 2007, c.r(0) + c.r(20), 0x1044bc20);
            }
            for (unsigned reg : {13, 14, 16, 18}) c.set(reg, c.r(reg) + 4);
            c.set({{19, c.r(19) + 200}, {21, Word(i + 1)}});
        }
    }

    void run() {
        save<13>();
        c.set({{16, item}, {15, object}});
        c.set({{29, c.toc(-0x7bb8)}, {17, result}});
        c.set({{30, c.toc(-0x7be0)}, {13, detail}});
        c.set(31, c.toc(-0x49fc));
        push(0x360);
        c.set(19, std::uint16_t(field(2, 0x1044b948)));
        c.set(18, std::uint16_t(field(3, 0x1044b958)));
        c.set(22, Word(std::int8_t(field(4, 0x1044b968))));
        c.set(14, field(5, 0x1044b978));
        c.compare(0, count(), 3);
        if (count() <= 3) names();
        const bool full = flag(detail);
        if (full) article();
        else {
            const Word prize = award(), form = Word(c.i8(prize + 100));
            c.set({{5, form}, {6, form}, {7, prize + 48}});
            format(0x5ac, 0x1044bca0);
        }
        c.set({{3, result}, {4, text()}});
        owned<try_modern_linked_text>(0x1074b830, full ? 0x1044bbb4 : 0x1044bcac);
        if (full) links();
        const auto prize = award();
        link(prize + 48, 2004, prize, full ? 0x1044bc7c : 0x1044bcc0);
        finish<13>(0x360, c.r(3));
    }
};
inline void describe(State& s, Port* port) { Description(s, 0x1044b910, port).run(); }
} // namespace cm::aot::team_award
