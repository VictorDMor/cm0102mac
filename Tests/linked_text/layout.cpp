#include "fixture.hpp"
#include "compat/linked_text/render.hpp"

namespace cm::checks::linked_text {
namespace {
constexpr Word render = 0x1074bcd0, display = fixture + 0x2000, table = fixture + 0x4e00, index_at = fixture + 0x5011,
               log = fixture + 0x5200, lines = fixture + 0x8000;
constexpr Word font = 17, first_row = 13, area = 0x6fe5;

void put(guest::Cpu& c, Word at, std::string_view value) {
    for (unsigned char ch : value) c.put8(at++, ch);
    c.put8(at, 0);
}
std::string get(guest::Cpu& c, Word at) {
    std::string result;
    while (const auto ch = c.u8(at++)) {
        require(result.size() < 2048, "Missing text terminator");
        result += char(ch);
    }
    return result;
}

struct Screen {
    std::string_view body, target;
    Word width = 12, flags = 0, limit = 0;

    auto setup() const {
        auto s = input(render, object, area);
        guest::Cpu c(*s);
        c.set({{5, 10}, {6, 9 + width}, {7, index_at}, {8, font}, {9, 0xce015678}, {10, flags}});
        c.put32(toc - 0x7bb0, display);
        c.put32(toc - 0x3e24, lines);
        c.put16(display + 0x2c58, 2);
        c.put32(display + 2 * 0x2c0 + 0x24, table);
        c.put32(index_at, first_row);
        c.put8(running + 1, 0x37);
        c.put32(stack + 0x38, 0x316c5e00 | limit);
        put(c, text, body);
        if (target.empty()) c.put32(object + 4, 0);
        else put(c, row, target);
        return s;
    }
    static Word control(guest::Cpu& c) {
        require(c.r(3) == table && !c.r(6) && !c.r(8) && !c.r(9), "Display registers");
        require(c.u32(c.sp() + 0x38) == 1 && !c.u32(c.sp() + 0x3c) && !c.u32(c.sp() + 0x40) &&
                    c.u32(c.sp() + 0x44) == 1 && c.u32(c.sp() + 0x48) == font && !c.u32(c.sp() + 0x54) &&
                    c.u32(c.sp() + 0x60) == area, "Display parameters");
        if (c.r(4) == 1) {
            require(c.u32(c.sp() + 0x4c) == 0x5678 && c.u32(c.sp() + 0x50) >= lines &&
                        !c.u32(c.sp() + 0x58) && !c.u32(c.sp() + 0x5c), "Text fields");
        } else {
            require(c.r(4) == 2 && !c.u32(c.sp() + 0x4c) && !c.u32(c.sp() + 0x50) &&
                        c.u32(c.sp() + 0x58) == 0x12345678 && c.u32(c.sp() + 0x5c) == 0x87654321, "Link fields");
        }
        const auto i = c.u32(log);
        require(i < 200, "Excess display commands");
        c.put32(log + 4 + i * 16, c.r(4));
        c.put32(log + 8 + i * 16, c.r(10));
        c.put32(log + 12 + i * 16, c.r(5));
        c.put32(log + 16 + i * 16, c.r(7));
        c.put32(log, i + 1);
        return 0x8000 + i;
    }
    static Word reply(State& s, Word entry, unsigned ordinal) {
        guest::Cpu c(s);
        switch (entry) {
        case 0x1076d1e0:
            require(c.r(3) == font, "Measurement font");
            return Word(get(c, c.r(4)).size());
        case 0x10719740:
            return control(c);
        case length:
            return Word(get(c, c.r(3)).size());
        case copy:
            put(c, c.r(3), get(c, c.r(4)));
            return c.r(3);
        case next: {
            require(c.r(3) == list, "Rendering list");
            const Word value = c.u32(list + 12);
            c.put32(list + 12, 0);
            return value;
        }
        case 0x1077dd10:
        case 0x1077dda0: {
            auto body = get(c, c.r(3));
            const auto match = entry == 0x1077dd10 ? body.find(char(c.r(4))) : body.find(get(c, c.r(4)));
            return match == std::string::npos ? 0 : Word(c.r(3) + match);
        }
        default:
            break;
        }
        const Word back = c.lr();
        if (back < 0x1074c000) return Alert{344, 0xc0, 0x78}(s, entry, ordinal);
        if (back < 0x1074c200) return Alert{540, 0xa0, 0x70}(s, entry, ordinal);
        return Alert{553, 0x80, 0x68}(s, entry, ordinal);
    }
    auto run(bool interrupt = true) const {
        return check_calls(suite, *setup(), owner::render, reply, interrupt);
    }
};
void command(guest::Cpu& c, Word i, Word type, Word row, Word start, Word end) {
    const Word at = log + 4 + i * 16;
    require(i < c.u32(log) && c.u32(at) == type && c.u32(at + 4) == first_row + row && c.u32(at + 8) == start &&
                c.u32(at + 12) == end, "Display command " + std::to_string(i));
}
void errors() {
    for (bool rows : {false, true}) {
        const auto body = rows ? std::string(51, '\n') : std::string(500, 'a') + "\n";
        auto s = Screen{body, "", 600, 2}.run(false);
        guest::Cpu c(*s);
        require(c.u32(message) == 344 && !c.u8(running + 1) && c.u8(running) && c.u32(log) == 1,
                "Rendering limit and live dialog address");
    }
    // The content can change after laying out the line. Look up the
    // label in the live document but map its offsets on the old rows.
    for (const auto label : {"de", "cde", "ab"}) {
        auto s = Screen{"abc", label}.setup();
        const auto changed = [](State& state, Word target, unsigned i) {
            guest::Cpu c(state);
            const auto result = Screen::reply(state, target, i);
            if (target == 0x10719740) put(c, text, "abcde");
            if (target == 0x1077dda0 && result == text) c.put8(row, 0);
            return result;
        };
        auto observed = check_calls(suite, *s, owner::render, changed);
        guest::Cpu c(*observed);
        require(c.u32(message) == (label[0] == 'd' ? 540 : 553) && !c.u8(running + 1) && c.u8(running),
                "Label no longer on line");
    }
}
} // namespace

void check_layout() {
    auto empty = Screen{"", ""}.setup();
    guest::Cpu(*empty).put32(object, 0);
    require(!guest::Cpu(*check_calls(suite, *empty, owner::render)).r(3), "Missing text");
    Screen{"", ""}.run();
    auto simple = Screen{"name", "name"}.run();
    guest::Cpu c(*simple);
    command(c, 0, 1, 0, 10, 21);
    command(c, 1, 2, 0, 10, 14);
    auto centered = Screen{"abaaba", "aba", 13, 1}.run();
    guest::Cpu center(*centered);
    command(center, 0, 1, 0, 13, 18);
    command(center, 1, 2, 0, 13, 16);
    command(center, 2, 2, 0, 16, 19);
    auto overlap = Screen{"aaa", "aa", 8}.run();
    require(guest::Cpu(*overlap).u32(log) == 3, "Overlapping label matches");
    Screen{"name", "absent", 10, 0xffff}.run();
    Screen{"name", "none", 8}.run();
    Screen{"Why?", "Why", 3}.run();
    auto punctuation = Screen{"  ?\nB", "", 10, 1}.run();
    guest::Cpu marks(*punctuation);
    require(get(marks, text) == "||?\nB" && get(marks, lines) == "||? ", "Protected spaces and newline");
    auto across = Screen{"abcdefghi", "bcdefgh", 3}.run();
    guest::Cpu fragment(*across);
    require(fragment.u32(log) == 6 && fragment.u32(index_at) == first_row + 2, "Three rows and three links");
    command(fragment, 3, 2, 0, 11, 12);
    command(fragment, 4, 2, 1, 10, 12);
    command(fragment, 5, 2, 2, 10, 12);
    auto first = Screen{"abcdefghi", "bcdefgh", 3, 2}.run();
    guest::Cpu top(*first);
    require(top.u32(log) == 2 && top.u32(index_at) == first_row, "Hidden continuation");
    command(top, 1, 2, 0, 11, 12);
    Screen{"a b cc", "cc", 3, 0, 4}.run();
    for (Word flags : {0u, 1u, 2u, 3u}) {
        Screen{"abcdefghi", "bcdefgh", 3, flags}.run(false);
        Screen{"abcdefghijklm", "efghij", 3, flags}.run(false);
        Screen{"abcdefghi", "hi", 3, flags}.run(false);
    }
    auto retry = Screen{"abcdefghijklmnoabcdefghijklmnoabcdefghijklmnoabcdefghijklmno", "", 26, 0, 1}.run(false);
    guest::Cpu narrower(*retry);
    require(narrower.u32(log) == 15 && narrower.u32(index_at) == first_row + 14, "Single narrower retry");
    command(narrower, 14, 1, 14, 10, 13);
    errors();
    suite.compare(*Screen{"xy", ""}.setup(), owner::render,
                  {.reply = Screen::reply, .change = replace(object, index_at, 27)});
    suite.compare(*input(render, invalid), owner::render, {.fault = true});
}
} // namespace cm::checks::linked_text
