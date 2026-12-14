#pragma once
#include "event_call.hpp"
#include "event_layout.hpp"
#include "engine/match/expansion.hpp"
#include "formatted_output_adapter.hpp"
#include "string_core_adapter.hpp"
#include <string_view>

namespace cm::aot::match_event::native::detail {
namespace markup = engine::match::commentary;

struct RedirectedToken { std::uint32_t target; };

// An unterminated line can revisit the same 64 KiB forever. Poll the
// execution budget on each sign change without truncating the line,
// restarting the scan or re-reading a byte. Counts are diagnostic.
inline void check_text_cursor(State& state, std::uint32_t cursor, std::uint32_t loop) {
    if (std::uint16_t(cursor) == 0x8000) [[unlikely]] {
        state.charge(0x7fff);
        state.step(loop);
    }
}

// Live text is local to the presentation frame. Archived text is in a
// shared buffer and its caller keeps the returned pointer. Both use
// signed halfword offsets even after an external formatter returns.
template<bool Live> class CommentaryLine : protected EventLayout {
protected:
    using Word = std::uint32_t;
    using Token = markup::Token;
    static constexpr auto context = Live ? markup::LineText::playback : markup::LineText::history;
    static constexpr unsigned source = Live ? 29 : 31, position = Live ? 31 : 30, length = Live ? 30 : 29;
    static constexpr unsigned packet_reg = Live ? 24 : 27, match_reg = Live ? 27 : 26, competition_id = Live ? 25 : 24;
    static constexpr unsigned pool = Live ? 22 : 25, clubs = Live ? 13 : 15;
    static constexpr unsigned token_start = Live ? 20 : 21, tag = Live ? 21 : 22;
    static constexpr unsigned name_at = Live ? 0x64 : 0x60, before = Live ? 0x10cc : 0x10c8;
    static constexpr unsigned after = Live ? 0x8fc : 0x8f8;
    static constexpr Word half(Word value) { return Word(std::int16_t(value)); }
    static constexpr Word byte(Word value) { return Word(std::int8_t(value)); }
    EventCall& call;
    guest::Cpu& c;

    Word destination() const { return Live ? c.sp() + 0x189c : c.r(28); }
    Word tail() const { return destination() + half(c.r(length)); }
    Word event() const { return c.r(packet_reg); }
    Word match() const { return c.r(match_reg); }
    Word literal(Word offset) const { return c.r(pool) + offset; }

    template<Word Entry> void string_call(Word back) {
        auto& s = c.s;
        call.service<Entry, try_modern_string_core, string_core_entries>(
            back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
    }
    void format(Word back) {
        auto& s = c.s;
        call.service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }

    // The table is writable. Keep both the selected address in CTR and
    // the actual arm, even if the letter now names a different one.
    static constexpr Word target(Token type) {
        using enum markup::Token;
        switch (type) {
        case player: return Live ? 0x10202468 : 0x1020395c;
        case team: return Live ? 0x102027cc : 0x10203c48;
        case competition: return Live ? 0x10202d88 : 0x102040d8;
        case stage: return Live ? 0x10202ffc : 0x10204344;
        case decimal: return Live ? 0x10202ae8 : 0x10203f5c;
        case number: return 0x10202b58;
        case localized_number: return Live ? 0x10202b30 : 0x10203f9c;
        case reference: return Live ? 0x10202c00 : 0x1020404c;
        case alternate_reference: return Live ? 0x10202cc4 : 0x10203fc0;
        case opponent: return 0x10202b74;
        case neutral: return 0x10202bd4;
        case ignored: return 0x1020462c;
        case unknown: return Live ? 0x10203298 : 0x102045dc;
        }
    }
    static Token redirected(Word address) {
        for (char letter : std::string_view("CDFNnOPRrTY?")) {
            const auto alternate = markup::substitution(context, letter);
            if (target(alternate) == address) return alternate;
        }
        throw RedirectedToken{address};
    }

public:
    explicit CommentaryLine(EventCall& call) : call(call), c(call.cpu) {}
    bool requested() {
        if (std::int32_t(c.r(0)) <= 0) return false;
        c.set(4, Live ? c.r(5) : byte(c.r(7)));
        return true;
    }
    int peek() {
        c.set(3, c.u8(c.r(source)));
        c.set(0, byte(c.r(3)));
        call.record(c.r(0));
        if (c.r(0)) c.compare(0, std::int32_t(c.r(0)), '|');
        return std::int32_t(c.r(0));
    }
    int pass() {
        c.set(4, c.r(4) - 1);
        c.set(0, byte(c.r(4)));
        call.record(c.r(0));
        return std::int32_t(c.r(0));
    }
    void next() { c.set(source, c.r(source) + 1); }
    bool present() {
        c.set(0, Word(c.i8(c.r(source))));
        call.record(c.r(0));
        return c.r(0) != 0;
    }
    void begin() { c.set({{position, 0}, {length, 0}}); }
    void advance() { c.set(position, c.r(position) + 1); }
    void retreat() { c.set(position, c.r(position) - 1); }
    int read(markup::Position where) {
        using enum markup::Position;
        const Word loop = where == body ? (Live ? 0x10203384 : 0x102046c4) :
                          where == tag ? (Live ? 0x102032f4 : 0x10204638) : (Live ? 0x10203348 : 0x1020468c);
        check_text_cursor(c.s, c.r(position), loop);
        const auto reg = Live && where == markup::Position::body ? 4 : 3;
        c.set(0, half(c.r(position)));
        c.set(reg, c.u8(c.r(source) + c.r(0)));
        const auto ch = std::int8_t(c.r(reg));
        c.set(0, Word(ch));
        if (where == markup::Position::body) {
            call.record(c.r(0));
            // The last comparison survives a fault on the store or next load.
            if (ch) c.compare(0, ch, ch == '|' || ch == '<' || ch == '{' ? ch : '[');
        } else if (where == markup::Position::tag) {
            c.compare(0, ch, '>');
            call.record(c.r(0));
        } else {
            c.compare(0, ch, ch == '}' ? '}' : ']');
            if (!markup::closes_qualifier(ch)) call.record(c.r(0));
        }
        return ch;
    }
    Token token() {
        c.set(token_start, half(c.r(position)));
        c.set(tag, c.r(source) + c.r(token_start));
        const auto letter = c.i8(c.r(tag) + 1);
        const Word index = Word(letter - 'C');
        c.set({{3, Word(letter)}, {0, index}});
        c.compare_logical(0, index, 'y' - 'C');
        if (index > 'y' - 'C') return Token::unknown;
        c.set(3, c.toc(Live ? -0x52a8 : -0x52b0));
        c.set(0, index * 4);
        c.set(3, c.u32(c.r(3) + c.r(0)));
        c.s.wr<4>(guest::reg::ctr, c.r(3));
        const auto type = markup::substitution(context, letter);
        return c.r(3) == target(type) ? type : redirected(c.r(3));
    }
    void end_tag() {
        c.set(3, destination());
        string_call<0x1077dbd0>(Live ? 0x10203324 : 0x10204668);
        c.set(length, half(c.r(3)));
    }

private:
    // A literal run has no calls. With disjoint, unobserved spans only
    // the final byte affects the registers. Stay on the same side of
    // both signed cursor limits and preserve the last condition field.
    bool literals() {
        constexpr Word window = 64;
        const Word pos = c.r(position), len = c.r(length);
        if (pos > 0x8000 - window || len > 0x8000 - window) return false;
        const Word from = c.r(source) + pos, to = destination() + len;
        if ((from > to ? from - to : to - from) < window) return false;
        auto& memory = c.s.memory;
        const auto* in = GuestRegisterFrame::readable_span(memory, from, window);
        if (!in) return false;
        auto* out = GuestRegisterFrame::writable_span(memory, to, window);
        if (!out) return false;
        const Word n = Word(markup::copy_literals({in, window}, {out, window}));
        if (!n) return false;
        const auto last = in[n - 1];
        c.set({{position, pos + n - 1}, {length, len + n}, {0, len + n - 1}});
        if constexpr (Live) c.set({{3, destination()}, {4, last}});
        else c.set(3, last);
        c.compare(0, std::int8_t(last), '[');
        return true;
    }

public:
    void append(int ch) {
        if (literals()) return;
        c.set(0, half(c.r(length)));
        if constexpr (Live) c.set(3, destination());
        else c.set(length, c.r(length) + 1);
        c.put8(destination() + c.r(0), Word(ch));
        if constexpr (Live) c.set(length, c.r(length) + 1);
    }
    void terminate() {
        if constexpr (Live) c.set(4, destination());
        c.set(0, half(c.r(length)));
        if constexpr (Live) c.set({{5, 0}, {3, c.r(26)}});
        else c.set(3, 0);
        c.put8(destination() + c.r(0), 0);
        if constexpr (!Live) c.set(3, destination());
    }
};
} // namespace cm::aot::match_event::native::detail
