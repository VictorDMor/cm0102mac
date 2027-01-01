#pragma once
#include "records.hpp"
#include "database_adapter.hpp"
#include "linked_text_adapter.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::staff_records {
// Both types render into the game's current text buffer before setting
// the linked document. A staff event stores the club separately and
// shifts the remaining arguments four bytes further into the record.
template<bool Club> struct Description : Method {
    using Method::Method;
    static constexpr unsigned pool = Club ? 28 : 30, buffer = Club ? 30 : 29;
    static constexpr unsigned output = Club ? 29 : 31, competitions = Club ? 31 : 22;
    static constexpr Word kind = Club ? 8 : 12, data = kind + 4;
    Word item() const { return c.r(Club ? 4 : 23); }
    Word pattern(Word n) const { return c.r(pool) + n; }
    Word text() const { return c.r(buffer); }
    Word local(Word n) const { return c.sp() + n; }
    bool is(Word code) {
        c.compare_logical(0, c.r(0), code);
        return c.r(0) == code;
    }
    static Word byte(Word n) { return Word(std::int8_t(n)); }
    static Word half(Word n) { return Word(std::int16_t(n)); }
    void format(Word back) { owned<try_modern_localization_format>(0x10727890, back); }
    void publish(Word back) {
        c.set({{3, c.r(output)}, {4, text()}});
        owned<try_modern_linked_text>(0x1074b830, back);
    }
    void link(Word back) { owned<try_modern_linked_text>(0x1074bab0, back); }
    void gender() {
        c.set(5, byte(c.r(5)));
        c.set(6, c.r(5));
    }
    void personLink(unsigned offset, unsigned id, unsigned given, unsigned surname, unsigned common,
                    Word label, Word verifyBack, Word linkBack) {
        c.set(offset, c.r(id) * 112);
        c.set(0, c.u32(c.r(27)));
        c.set({{4, c.r(given)}, {5, c.r(surname)}, {6, c.r(common)}, {7, 0}, {3, c.r(0) + c.r(offset)}});
        owned<try_modern_database>(0x100cbde0, verifyBack);
        c.set(0, byte(c.r(3)));
        record(c.r(0));
        if (!c.r(0)) return;
        c.set(0, c.u32(c.r(27)));
        c.set({{3, c.r(output)}, {4, local(label)}, {5, 2007}, {6, c.r(0) + c.r(offset)}});
        link(linkBack);
    }
    void managerName() {
        constexpr unsigned status = Club ? 23 : 22;
        constexpr Word name = Club ? 0x38 : 0xe44;
        if constexpr (Club) {
            c.set(31, c.u32(item() + 12));
            c.set(6, local(name));
            c.set(26, c.u32(item() + 16));
            c.set(7, 200);
            c.set(24, c.u32(item() + 24));
            c.set(9, c.r(31));
            c.set(0, c.u32(item() + 28));
            c.set(3, c.r(26));
            c.set(25, c.u32(item() + 20));
            c.set({{5, c.r(24)}, {23, byte(c.r(0))}, {8, 1}, {4, c.r(25)}});
        } else {
            c.set(0, c.u32(item() + 16));
            c.set(6, local(name));
            c.set(24, c.u32(item() + 20));
            c.set(7, 500);
            c.set(25, c.u32(item() + 24));
            c.set(22, byte(c.r(0)));
            c.set(26, c.u32(item() + 28));
            c.set(9, c.r(24));
            c.set(23, c.u32(item() + 32));
            c.set({{3, c.r(25)}, {4, c.r(26)}, {8, 1}, {5, c.r(23)}});
        }
        owned<try_modern_database>(0x100cb590, Club ? 0x103880c8 : 0x10386edc);
        c.compare(0, Int(c.r(status)), 1);
        Word id = Club ? 0xe50 : 0x134, back = Club ? 0x103880e0 : 0x10386ef4;
        if (c.r(status) != 1) {
            c.set(0, byte(c.r(status)));
            record(c.r(0));
            id = Club ? (c.r(0) ? 0xead : 0xe7d) : (c.r(0) ? 0x1a7 : 0x16c);
            back += c.r(0) ? 0x30 : 0x1c;
        }
        c.set({{3, text()}, {4, pattern(id)}, {5, local(name)}});
        format(back);
        publish(Club ? 0x1038811c : 0x10386f30);
        if constexpr (Club) personLink(28, 31, 26, 25, 24, name, 0x1038813c, 0x1038815c);
        else personLink(22, 24, 25, 26, 23, name, 0x10386f50, 0x10386f70);
    }

    bool podium() {
        constexpr unsigned index = Club ? 27 : 23;
        constexpr Word patterns[]{0x1e0, 0x20a, 0x237, 0x266};
        unsigned n = 0;
        for (Word code : {0, 1, 2, 5}) {
            if (is(code)) break;
            ++n;
        }
        if (n == 4) return false;
        const Word back = (Club ? 0x10388198 : 0x10386fac) + 96 * n;
        c.set(0, c.u32(item() + data));
        c.set(3, text());
        c.set(6, c.u32(c.r(competitions)));
        c.set(4, pattern(patterns[n]));
        c.set(index, c.r(0) * 108);
        c.set(5, c.r(6) + c.r(index));
        c.set(5, c.u8(c.r(5) + 106));
        c.set(7, c.r(6) + c.r(index) + 26);
        gender();
        format(back);
        publish(back + 12);
        c.set(0, c.u32(c.r(competitions)));
        c.set({{3, c.r(output)}, {5, 2000}, {6, c.r(0) + c.r(index)}});
        c.set(4, c.r(6) + 26);
        link(back + 36);
        return true;
    }
    void division(bool up) {
        c.set(0, c.u32(item() + data));
        c.set(23, 0);
        c.compare(0, Int(c.r(0)), -1);
        if (c.r(0) != Word(-1)) {
            c.set(0, c.r(0) * 108);
            c.set(3, c.u32(c.r(competitions)));
            c.set(23, c.r(3) + c.r(0));
        }
        // The original tests the pointer only for the link, after
        // reading the grammar byte for the competition.
        c.set(5, c.u8(c.r(23) + 106));
        c.set({{3, text()}, {4, pattern(up ? 0x652 : 0x694)}, {7, c.r(23) + 26}});
        gender();
        const Word back = (Club ? 0x10388320 : 0x103876a8) + (up ? 0 : 108);
        format(back);
        publish(back + 12);
        c.compare_logical(0, c.r(23), 0);
        if (c.r(23)) {
            c.set({{3, c.r(output)}, {6, c.r(23)}, {4, c.r(23) + 26}, {5, 2000}});
            link(back + 40);
        }
    }
};

struct ClubDescription : Description<true> {
    using Description::Description;
    void run() {
        save<23>();
        c.set(30, c.toc(-0x7bb8));
        c.set(29, c.r(5));
        c.set(31, c.toc(-0x7bbc));
        c.set(27, c.toc(-0x7be0));
        c.set(28, c.toc(-0x4d94));
        push(0x130);
        c.set(0, c.u8(item() + kind));
        if (is(150)) managerName();
        else if (!podium()) {
            if (is(8)) division(true);
            else if (is(9)) division(false);
        }
        finish<23>(0x130, c.r(3));
    }
};
inline void describeClub(State& s, Port* p) { ClubDescription(s, 0x10388060, p).run(); }
} // namespace cm::aot::staff_records
