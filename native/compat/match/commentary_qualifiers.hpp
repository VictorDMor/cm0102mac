#pragma once
#include "commentary_line.hpp"

namespace cm::aot::match_event::native::detail {

// Team, competition and stage names take a prefix and a suffix. Players
// only take the suffix. The stage keeps its competition pointer in r3.
template<bool Live, markup::Token Kind> class NameQualifiers {
    using Word = std::uint32_t;
    static constexpr bool stage = Kind == markup::Token::stage;
    static constexpr bool team = Kind == markup::Token::team;
    static constexpr bool player = Kind == markup::Token::player;
    static constexpr unsigned source = Live ? 29 : 31, start = Live ? 20 : 21;
    static constexpr unsigned base = stage ? 4 : 3, cursor = base + 5;
    static constexpr unsigned prefix_at = Live ? 0x10cc : 0x10c8, suffix_at = Live ? 0x8fc : 0x8f8;
    static constexpr unsigned first = team ? (Live ? 15 : 16) : Live ? 19 : stage ? 17 : 20;
    static constexpr unsigned count = team ? first + 1 : first - 1;
    static constexpr unsigned limit = Live ? 17 : stage ? 19 : 18;
    static constexpr unsigned output = team ? (Live ? 18 : 19) : Live ? 16 : stage ? 20 : 17;
    static constexpr unsigned scratch = team ? output + 1 : Live ? 15 : stage ? 22 : 16;
    static constexpr Word half(Word value) { return Word(std::int16_t(value)); }

    EventCall& call;
    guest::Cpu& c;

    // The eight-byte copy is interleaved, not a memcpy. Its fourth
    // byte survives in a saved register at the localization call.
    void group() {
        constexpr bool split = !team && (Live || !stage);
        constexpr unsigned index = base + (split ? 2 : 1);
        constexpr unsigned second = base + (split ? 3 : 1);
        constexpr unsigned value = base + (split ? 1 : 2);
        const auto at = c.r(cursor);
        const auto get = [&](unsigned reg, unsigned i) { c.set(reg, c.u8(c.r(base) + c.r(i))); };
        const auto put = [&](unsigned reg, unsigned i) { c.put8(c.r(output) + c.r(i), c.r(reg)); };
        get(value, index);
        c.set({{0, c.r(index) - 1}, {second, at + 1}, {11, at + 2}});
        put(value, 0);
        c.set({{second, half(at + 1)}, {10, at + 3}, {base + (split ? 1 : 3), at + (split ? 4 : 6)}});
        get(base + 2, second);
        c.set({{0, half(at + 1) - 1}, {10, half(at + 3)}, {base + (split ? 3 : 1), at + (split ? 6 : 4)}});
        put(base + 2, 0);
        c.set({{11, half(at + 2)}, {base + 2, at + 5}, {base + 4, at + 7}});
        get(0, 11);
        c.set({{11, half(at + 2) - 1}, {12, half(at + 3) - 1}, {base + 1, half(at + 4)}});
        put(0, 11);
        c.set({{base + 3, half(at + 6)}, {11, half(at + 4) - 1}, {base + 2, half(at + 5)}});
        get(scratch, 10);
        c.set({{10, half(at + 5) - 1}, {0, half(at + 6) - 1}, {base + 4, half(at + 7)}});
        put(scratch, 12);
        c.set({{12, half(at + 7) - 1}, {cursor, at + 8}});
        for (unsigned n = 0; n < 4; ++n) {
            constexpr unsigned offsets[]{11, 10, 0, 12};
            const unsigned reg = n == 3 ? 0 : base + 1;
            get(reg, base + 1 + n);
            put(reg, offsets[n]);
        }
    }
    void copy_prefix() {
        constexpr bool split = !team && (Live || !stage);
        constexpr auto index = base + (split ? 2 : 1);
        c.set(0, c.r(count) - 1);
        c.set(limit, c.r(base) - 9);
        c.compare(0, std::int32_t(c.r(0)), 8);
        if (c.r(0) > 8) {
            c.set(base, c.r(source) + c.r(first));
            c.set(output, c.sp() + prefix_at);
            for (;;) {
                c.set(index, half(c.r(cursor)));
                c.compare(0, std::int32_t(c.r(index)), std::int32_t(c.r(limit)));
                if (std::int32_t(c.r(index)) >= std::int32_t(c.r(limit))) break;
                group();
            }
        }
        c.set(base, c.sp() + prefix_at);
        for (;;) {
            c.set(base + 2, half(c.r(cursor)));
            c.compare(0, std::int32_t(c.r(base + 2)), std::int32_t(c.r(count)));
            if (std::int32_t(c.r(base + 2)) >= std::int32_t(c.r(count))) break;
            c.set(base + 1, c.r(first) + c.r(base + 2));
            c.set(0, c.r(base + 2) - 1);
            c.set(base + 1, c.u8(c.r(source) + c.r(base + 1)));
            c.set(cursor, c.r(cursor) + 1);
            c.put8(c.r(base) + c.r(0), c.r(base + 1));
        }
    }

public:
    explicit NameQualifiers(EventCall& call) : call(call), c(call.cpu) {}
    void prefix() {
        if (std::int16_t(c.r(start)) <= 1) return;
        const auto previous = c.i8(c.r(start + 1) - 1);
        c.set(0, Word(previous));
        c.compare(0, previous, previous == '}' ? '}' : ']');
        if (!markup::closes_qualifier(previous)) return;
        c.set(0, c.r(start) - 2);
        c.set(base, half(c.r(0)));
        for (;;) {
            c.set(0, half(c.r(base)));
            call.record(c.r(0));
            if (std::int32_t(c.r(0)) < 0) break;
            const auto ch = c.i8(c.r(source) + c.r(0));
            c.set(0, Word(ch));
            c.compare(0, ch, ch == '{' ? '{' : '[');
            if (markup::opens_qualifier(ch)) break;
            c.set(base, c.r(base) - 1);
        }
        c.set(first, half(c.r(base)));
        c.set(cursor, 1);
        c.set(base, c.r(start) - c.r(first));
        c.set(count, c.r(base) - 1);
        c.compare(0, std::int32_t(c.r(count)), 1);
        if (std::int32_t(c.r(count)) > 1) copy_prefix();
        c.set(base + 1, half(c.r(cursor)));
        c.set(base, c.sp() + prefix_at);
        c.set(0, c.r(base + 1) - 1);
        c.set(base + 1, 0);
        c.put8(c.r(base) + c.r(0), 0);
    }
    void suffix(Word scan) {
        // Unlike the outer scanner, the suffix accepts either opener
        // but only a closing brace (or NUL) terminates its contents.
        c.set(0, c.r(start) + (player ? 3 : 2));
        if constexpr (player) c.put8(c.sp() + suffix_at, 0);
        c.set(base + 1, half(c.r(0)));
        for (;;) {
            check_text_cursor(c.s, c.r(base + 1), scan);
            c.set(0, half(c.r(base + 1)));
            c.set(base, c.u8(c.r(source) + c.r(0)));
            c.set(0, Word(std::int8_t(c.r(base))));
            c.compare(0, std::int32_t(c.r(0)), '>');
            if (c.r(0) == '>') break;
            call.record(c.r(0));
            if (!c.r(0)) break;
            c.set(base + 1, c.r(base + 1) + 1);
        }
        c.set(base, half(c.r(base + 1)));
        c.set(0, c.r(base) + 1);
        const auto ch = c.i8(c.r(source) + c.r(0));
        c.set(0, Word(ch));
        c.compare(0, ch, ch == '{' ? '{' : '[');
        if (!markup::opens_qualifier(ch)) return;
        c.set(0, c.r(base) + 2);
        c.set(base + 1, c.sp() + suffix_at);
        c.set(base + 4, half(c.r(0)));
        for (;;) {
            // In all five arms the copy loop follows the tag scan by 24 instructions.
            check_text_cursor(c.s, c.r(base + 4), scan + 0x60);
            c.set(0, half(c.r(base + 4)));
            c.set(base + 3, c.u8(c.r(source) + c.r(0)));
            c.set(0, Word(std::int8_t(c.r(base + 3))));
            c.compare(0, std::int32_t(c.r(0)), '}');
            if (c.r(0) == '}') break;
            call.record(c.r(0));
            if (!c.r(0)) break;
            c.set(0, half(c.r(base + 4)));
            c.set(base + 4, c.r(base + 4) + 1);
            c.set(base + 2, c.r(0) - c.r(base));
            c.set(0, c.r(base + 2) - 2);
            c.put8(c.r(base + 1) + c.r(0), c.r(base + 3));
        }
        c.set(0, half(c.r(base + 4)));
        c.set(base + 1, c.sp() + suffix_at);
        c.set(base, c.r(0) - c.r(base));
        c.set(base + 2, 0);
        c.set(0, c.r(base) - 2);
        c.put8(c.r(base + 1) + c.r(0), 0);
    }
};
} // namespace cm::aot::match_event::native::detail
