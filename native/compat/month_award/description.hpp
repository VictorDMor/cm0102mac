#pragma once
#include "publication.hpp"
#include "date_adapter.hpp"
#include "linked_text_adapter.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::month_award {

// A news item carries name indices as well as the winner's ID. A
// replacement in the staff table can still be named, but is not linked.
struct Description : Call {
    using Call::Call;
    Cpu& c = cpu;
    const Word object = c.r(3), item = c.r(4), result = c.r(5), detail = c.r(6);
    Word role() const { return c.sp() + 0x58; }
    Word shortName() const { return c.sp() + 0x120; }
    Word fullName() const { return c.sp() + 0x1e8; }
    Word award() const { return c.u32(object + 8); }
    Word text() const { return c.r(28); }
    Word pattern(Word offset) const { return c.r(29) + offset; }
    Word key() const { return c.r(27); }
    Word club() const { return c.r(30); }
    Word variant() const { return c.r(21); }
    Word field(Word index, Word back) {
        c.set({{3, item}, {4, index}});
        owned<try_modern_news>(0x102cb570, back);
        return c.r(3);
    }

    void read() {
        auto index = [&](unsigned reg, Word slot, Word back) {
            const auto id = field(slot, back);
            c.set({{0, id}, {reg, id}});
        };
        index(27, 2, 0x104432c8);
        index(26, 3, 0x104432dc);
        index(25, 4, 0x104432f0);
        index(24, 5, 0x10443304);
        c.set(30, field(6, 0x10443318));
        c.set(22, Word(std::int8_t(field(7, 0x10443328))));
        const Word type = field(9, 0x10443338);
        const Word special = type != 0x420e9;
        c.set({{5, 0x420e9 - type}, {0, special}, {18, special}});
        c.set(21, Word(std::int8_t(field(10, 0x10443360))));
        c.set(31, field(11, 0x10443370));
        c.set(20, Word(std::int16_t(field(12, 0x10443380))));
        index(23, 13, 0x10443390);
        c.set(17, Word(std::int8_t(field(14, 0x104433a4))));
    }

    bool flag(Word value) {
        c.set(0, Word(std::int8_t(value)));
        record(c.r(0));
        return c.r(0) != 0;
    }
    void name(Word buffer, Word mode, Word back) {
        c.set({{3, c.r(26)}, {4, c.r(25)}, {5, c.r(24)}, {9, key()}, {6, buffer}, {7, 200}, {8, mode}});
        owned<try_modern_database>(0x100cb590, back);
    }
    void labels() {
        c.compare(0, Int(c.r(31)), 0);
        if (!c.r(31) && !flag(c.r(18))) {
            c.set({{3, c.r(20)}, {4, role()}, {5, 200}, {6, 1}});
            owned<try_modern_database>(0x100d6300, 0x104433cc);
            c.set(19, c.r(3));
        }
        name(fullName(), 1, 0x104433f0);
        name(shortName(), 5, 0x10443410);
    }
    void format(Word offset, Word back) {
        c.set({{3, text()}, {4, pattern(offset)}});
        owned<try_modern_localization_format>(0x10727890, back);
    }
    Word month(Word back) {
        c.set(3, c.r(22));
        owned<try_modern_date>(0x107189d0, back);
        return c.r(3);
    }
    void arguments(std::initializer_list<Word> words) {
        Word at = c.sp() + 0x38;
        for (Word value : words) {
            c.put32(at, value);
            at += 4;
        }
    }
    void unattached() {
        const auto prize = award();
        const Word gender = Word(c.i8(prize + 0x64));
        c.set({{14, prize}, {17, gender}});
        const auto date = month(0x10443644);
        c.set({{0, prize + 0x30}, {6, gender}, {7, gender}, {10, fullName()}, {5, 100}, {8, 100}, {9, 100}});
        arguments({prize + 0x30, date});
        format(0x416, 0x10443674);
    }
    void standard() {
        const Word offset = club() * clubSize;
        c.set(18, offset);
        c.set(19, c.u32(c.r(13)));
        const auto prize = award(), team = c.r(19) + offset;
        c.set({{14, prize}, {3, c.r(22)}, {4, team}});
        const Word gender = Word(c.i8(prize + 0x64)), teamGender = Word(c.i8(team + 0x23b));
        c.set({{17, gender}, {20, teamGender}});
        const auto date = month(0x10443460);
        arguments({100, team + 0x221, fullName(), prize + 0x30, date});
        c.set({{0, prize + 0x30}, {5, teamGender}, {6, teamGender}, {8, gender}, {9, gender}, {7, 100}, {10, 100}});
        format(0x15b, 0x104434ac);
    }
    void roleLabel(bool first) {
        c.set({{3, key()}, {4, c.r(20)}, {5, c.r(23)}, {8, c.r(19)}, {6, role()}, {7, 200}, {9, 1}});
        owned<try_modern_database>(0x100d6af0, first ? 0x104434d8 : 0x10443594);
        c.set(14, c.r(3));
        if (flag(c.r(17))) {
            c.set({{3, role()}, {4, pattern(0x226)}});
            owned<try_modern_localization_format>(0x10727890, first ? 0x104434f0 : 0x104435ac);
        }
    }
    void withRole() {
        c.compare(0, Int(variant()), 1);
        const bool first = variant() == 1;
        roleLabel(first);
        const Word offset = club() * clubSize;
        const auto base = c.u32(c.r(13)), prize = award(), team = base + offset;
        const Word label = Word(std::int8_t(c.r(14)));
        c.set({{21, prize}, {4, team}});
        if (first) {
            const Word gender = Word(c.i8(prize + 0x64)), teamGender = Word(c.i8(team + 0x23b));
            c.set({{18, offset}, {19, base}, {17, label}, {14, gender}, {20, teamGender}});
            const auto date = month(0x1044351c);
            arguments({gender, gender, team + 0x221, role(), fullName(), date, prize + 0x30});
            c.set({{11, fullName()}, {0, prize + 0x30}, {5, teamGender}, {6, teamGender}, {7, label},
                   {8, label}, {9, 100}, {10, 100}});
            format(0x232, 0x10443570);
        } else {
            const Word teamGender = Word(c.i8(team + 0x23b)), gender = Word(c.i8(prize + 0x64));
            c.set({{17, offset}, {20, base}, {14, label}, {18, teamGender}, {19, gender}});
            const auto date = month(0x104435d8);
            arguments({label, label, date, prize + 0x30, team + 0x221, role(), fullName()});
            c.set({{11, role()}, {0, fullName()}, {7, gender}, {8, gender}, {9, teamGender},
                   {10, teamGender}, {5, 100}, {6, 100}});
            format(0x324, 0x1044362c);
        }
    }
    void article() {
        c.compare(0, Int(club()), -1);
        if (club() == Word(-1)) return unattached();
        c.compare(0, Int(c.r(31)), 0);
        if (c.r(31) || !flag(variant()) || flag(c.r(18))) return standard();
        withRole();
    }

    void headlineWithPrize(bool includeName) {
        const auto prize = award();
        const Word gender = Word(c.i8(prize + 0x63));
        c.set({{5, gender}, {6, gender}});
        if (includeName) c.set({{7, shortName()}, {8, prize + 0x16}});
        else c.set(7, prize + 0x16);
        format(includeName ? 0x4f6 : 0x5f5, includeName ? 0x1044370c : 0x10443780);
    }

    // The headline reuses the article variant as a divisor. No second
    // draw is made when rendering a news item or switching languages.
    void headline() {
        c.set({{0, variant() + 1}, {3, 0x2aab0000}});
        c.s.pc = 0x1044368c;
        const Word quotient = Word(divide_signed<4>(key(), c.r(0)));
        const Int kind = Int(quotient) % 6;
        c.set({{4, quotient}, {0, Word(kind)}});
        c.compare(0, kind, 2);
        if (kind < 2) c.compare(0, kind, 0);
        if (kind > 2) c.compare(0, kind, 4);
        switch (kind) {
        case 0:
            c.set(5, shortName());
            return format(0x4cb, 0x104436e4);
        case 1:
            return headlineWithPrize(true);
        case 2:
            c.set(5, shortName());
            return format(0x552, 0x10443720);
        case 3:
            c.set(5, shortName());
            return format(0x57b, 0x10443734);
        case 4:
            c.set(8, month(0x10443740));
            c.set({{7, shortName()}, {5, 100}, {6, 100}});
            return format(0x5a7, 0x1044375c);
        default:
            return headlineWithPrize(false);
        }
    }

    void link(Word label, Word type, Word target, Word back) {
        c.set({{3, result}, {4, label}, {5, type}, {6, target}});
        owned<try_modern_linked_text>(0x1074bab0, back);
    }
    Word person() {
        c.set(0, c.u32(c.toc(-0x7be0)));
        return c.r(0) + c.r(13);
    }
    void links() {
        c.compare(0, Int(club()), -1);
        if (club() != Word(-1)) {
            c.set(0, club() * clubSize);
            const auto team = c.u32(c.r(13)) + c.r(0);
            link(team + 0x221, 2005, team, 0x104437b0);
        }
        const auto people = c.toc(-0x7be0);
        c.set({{13, key() * staffSize}, {4, c.r(26)}, {0, c.u32(people)}, {5, c.r(25)}, {6, c.r(24)}, {7, 0}});
        c.set(3, c.r(0) + c.r(13));
        owned<try_modern_database>(0x100cbde0, 0x104437d4);
        if (flag(c.r(3))) {
            link(fullName(), 2007, person(), 0x104437f8);
            link(shortName(), 2007, person(), 0x10443814);
        }
        auto prize = award();
        link(prize + 0x30, 2004, prize, 0x10443828);
        prize = award();
        link(prize + 0x16, 2004, prize, 0x1044383c);
    }

    void run() {
        save<13>();
        c.set({{17, item}, {15, object}, {28, c.toc(-0x7bb8)}, {16, result},
               {13, c.toc(-0x7be8)}, {14, detail}, {29, c.toc(-0x4a38)}});
        push(0x300);
        read();
        labels();
        const bool full = flag(detail);
        if (full) article();
        else headline();
        c.set({{3, result}, {4, text()}});
        owned<try_modern_linked_text>(0x1074b830, full ? 0x10443680 : 0x1044378c);
        links();
        finish<13>(0x300, c.r(3));
    }
};
inline void describe(State& s, Port* port) { Description(s, 0x10443290, port).run(); }
} // namespace cm::aot::month_award
