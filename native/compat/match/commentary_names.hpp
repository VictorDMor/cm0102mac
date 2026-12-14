#pragma once
#include "commentary_qualifiers.hpp"

namespace cm::aot::match_event::native::detail {

// The callbacks can change a role, player or string. Keep the addresses
// of the packet and its tag, and read each field at the point of use.
template<bool Live> class CommentaryNames : public CommentaryLine<Live> {
    using Line = CommentaryLine<Live>;
    using Word = std::uint32_t;
    using Token = markup::Token;
protected:
    using Line::c, Line::call, Line::length, Line::tag, Line::half, Line::byte;
    using Line::destination, Line::tail, Line::literal, Line::event, Line::match, Line::format;
    using Line::before, Line::after, Line::name_at, Line::position, Line::clubs;

    void capitalized(Word back) {
        c.set(16, half(c.r(length)));
        if constexpr (Live) c.set(15, destination());
        c.set(17, 0);
        for (;;) {
            check_text_cursor(c.s, c.r(17), back + 16);
            c.set(4, half(c.r(17)));
            c.set(3, c.u8(c.r(18) + c.r(4)));
            c.set(0, byte(c.r(3)));
            call.record(c.r(0));
            if (!c.r(0)) break;
            call.external(0x10746760, back);
            c.set(0, c.r(16) + half(c.r(17)));
            c.set(17, c.r(17) + 1);
            c.put8((Live ? c.r(15) : destination()) + c.r(0), c.r(3));
        }
        c.set(0, half(c.r(length)) + c.r(4));
        if constexpr (Live) c.set({{3, destination()}, {4, 0}});
        else c.set(3, 0);
        c.put8(destination() + c.r(0), 0);
    }
    void append_name(Word indicator, Word transform, Word copy) {
        c.set(0, c.u8(c.r(tag) + indicator));
        c.set(18, c.r(3));
        c.set(0, byte(c.r(0)));
        const auto ch = std::int8_t(c.r(0));
        c.compare(0, ch, ch == 'C' ? 'C' : 'c');
        if (markup::capitalize(ch)) return capitalized(transform);
        append_string(c.r(18), copy);
    }

    bool supplied(unsigned offset) {
        if constexpr (Live) c.set(0, Word(c.i8(event() + offset)));
        else {
            c.set(4, c.u8(event() + offset));
            c.set(0, byte(c.r(4)));
        }
        c.compare(0, std::int32_t(c.r(0)), -1);
        return c.r(0) != UINT32_MAX;
    }
    void player() {
        c.set(0, c.u8(c.r(tag) + 2));
        c.compare(0, c.r(0), '1');
        const bool first = c.r(0) == '1' && supplied(5);
        if (!first && !supplied(7)) return;
        if constexpr (Live) {
            // Width is measured on the entire unexpanded part. Its call
            // precedes the second lookup of the player and side bytes.
            c.set({{3, c.r(23)}, {4, c.r(Line::source)}, {5, c.r(26)}});
            call.event(0x10206470, first ? 0x10202494 : 0x10202640);
            const auto width = std::int16_t(c.r(3));
            c.set({{0, Word(width) ^ 300u}, {3, 300}});
            c.set(4, c.u8(event() + (first ? 5 : 7)));
            call.carry(c.r(0), 1);
            c.set(6, Word(std::int32_t(c.r(0)) >> 1));
            c.set(5, c.u8(event() + (first ? 6 : 8)));
            c.set(0, markup::allow_name_variation(width));
            c.set({{8, c.r(0)}, {9, c.r(14)}});
        } else {
            c.set(5, c.u8(event() + (first ? 6 : 8)));
            c.set({{8, 0}, {9, 0}});
        }
        c.set({{3, match()}, {6, c.sp() + name_at}, {7, 200}, {10, 1}});
        call.event(0x10206210, Live ? (first ? 0x102024d4 : 0x10202680) : (first ? 0x10203998 : 0x10203b08));
        c.set(3, 0);
        NameQualifiers<Live, Token::player>(call).suffix(
            Live ? (first ? 0x102024f0 : 0x1020269c) : (first ? 0x102039b0 : 0x10203b20));
        c.set({{4, literal(0)}, {3, c.sp() + name_at}, {5, c.sp() + after}, {6, 100}, {7, 100}});
        if constexpr (Live) {
            call.external(0x10728ac0, first ? 0x1020259c : 0x10202748);
            append_name(3, first ? 0x102025cc : 0x10202778, first ? 0x1020261c : 0x102027c8);
        } else {
            call.external(0x10728ac0, first ? 0x10203a5c : 0x10203bcc);
            append_name(3, first ? 0x10203a8c : 0x10203bfc, first ? 0x10203ad4 : 0x10203c44);
        }
    }

    template<Token Kind> void qualifiers() {
        NameQualifiers<Live, Kind> text(call);
        text.prefix();
        constexpr Word scan = Kind == Token::team ? (Live ? 0x102029b8 : 0x10203e34) :
                              Kind == Token::stage ? (Live ? 0x102031a4 : 0x102044e8) :
                                                     (Live ? 0x10202f34 : 0x10204280);
        text.suffix(scan);
    }
    void team() {
        c.set(0, c.u8(c.r(tag) + 2));
        c.compare(0, c.r(0), '2');
        const bool second = c.r(0) == '2';
        c.set(0, c.u8(event() + 6));
        c.set(3, c.u32(c.r(clubs)));
        c.set(0, byte(c.r(0)));
        call.record(c.r(0));
        const auto side = markup::away_club(c.r(0) != 0, second);
        c.set(0, c.u32(match() + 4 * side) * 0x248);
        c.set(9, c.r(3) + c.r(0));
        c.set({{0, half(c.r(position))}, {3, 0}});
        c.compare(0, std::int32_t(c.r(0)), 1);
        c.put8(c.sp() + before, 0);
        c.put8(c.sp() + after, 0);
        qualifiers<Token::team>();
        describe(0x221, 0x23b, Live ? 0x10202a64 : 0x10203ee0);
        append_name(2, Live ? 0x10202a94 : 0x10203f10, Live ? 0x10202ae4 : 0x10203f58);
    }
    void describe(Word name, Word grammar, Word back) {
        c.set(6, c.u8(c.r(9) + grammar));
        c.set({{3, c.r(9) + name}, {4, c.sp() + before}, {5, c.sp() + after}, {7, c.r(6)}});
        call.external(0x10728ac0, back);
    }
    template<bool Stage> void competition() {
        const auto index = std::int32_t(c.r(Line::competition_id));
        c.compare(0, index, 0);
        if (index < 0) return;
        if constexpr (Live) {
            c.set(3, c.toc(-0x7bbc));
            c.set({{4, 0}, {0, half(c.r(position))}});
            c.put8(c.sp() + before, 0);
            c.set(5, Word(index) * 0x6c);
            c.set(3, c.u32(c.r(3)));
            c.compare(0, std::int32_t(c.r(0)), 1);
            c.put8(c.sp() + after, 0);
            c.set(Stage ? 3 : 9, c.r(3) + c.r(5));
        } else {
            c.set({{0, half(c.r(position))}, {3, 0}, {4, Word(index) * 0x6c}});
            c.set(5, c.u32(c.r(23)));
            c.compare(0, std::int32_t(c.r(0)), 1);
            c.put8(c.sp() + before, 0);
            c.put8(c.sp() + after, 0);
            c.set(Stage ? 3 : 9, c.r(5) + c.r(4));
        }
        if constexpr (!Stage) {
            qualifiers<Token::competition>();
            describe(0x4d, 0x67, Live ? 0x10202fe0 : 0x1020432c);
            append_string(c.r(3), Live ? 0x10202ff8 : 0x10204340);
        } else {
            qualifiers<Token::stage>();
            const auto buffer = c.sp() + (Live ? 0x12c : 0x128);
            c.set({{7, buffer}, {4, 0}, {5, 150}, {6, 3}, {8, 2000}});
            call.external(0x104769d0, Live ? 0x10203250 : 0x10204594);
            c.set({{3, 0}, {4, 0}, {5, 150}, {6, 3}});
            call.external(0x10476ec0, Live ? 0x10203264 : 0x102045a8);
            if constexpr (!Live) c.set(0, c.r(3));
            c.set({{6, c.r(3)}, {3, buffer}, {4, c.sp() + before}, {5, c.sp() + after}, {7, c.r(3)}});
            call.external(0x10728ac0, Live ? 0x1020327c : 0x102045c4);
            append_string(c.r(3), Live ? 0x10203294 : 0x102045d8);
        }
    }
    void append_string(Word value, Word back) {
        c.set({{0, half(c.r(length))}, {5, value}, {4, literal(0x3c)}, {3, tail()}});
        format(back);
    }
public:
    using Line::CommentaryLine;
};
} // namespace cm::aot::match_event::native::detail
