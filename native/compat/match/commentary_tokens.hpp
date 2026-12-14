#pragma once
#include "commentary_names.hpp"

namespace cm::aot::match_event::native::detail {
template<bool Live> class CommentaryTokens : public CommentaryNames<Live> {
    using Names = CommentaryNames<Live>;
    using Word = std::uint32_t;
    using Token = markup::Token;
    using Names::call, Names::c, Names::literal, Names::event, Names::match, Names::destination;
    using Names::tag, Names::tail, Names::half, Names::byte, Names::length, Names::format;

    void decimal(bool check_increment) {
        bool increment = false;
        if (check_increment) {
            c.set(0, c.u8(c.r(tag) + 2));
            c.compare(0, c.r(0), '1');
            increment = c.r(0) == '1';
        }
        if (increment) c.set(5, c.u32(event() + 12));
        c.set(0, half(c.r(length)));
        if constexpr (Live) c.set(3, destination());
        if (!increment) c.set(5, c.u32(event() + 12));
        c.set({{3, tail()}, {4, literal(0x3f)}, {5, c.r(5) + increment}});
        if constexpr (Live) format(!check_increment ? 0x10202b70 : increment ? 0x10202b10 : 0x10202b2c);
        else format(increment ? 0x10203f80 : 0x10203f98);
    }

    void colours(bool neutral) {
        c.set(3, c.toc(-0x7bd4));
        c.set({{0, half(c.r(length))}, {4, 0}});
        c.set(6, c.u16(c.r(3)));
        c.set(3, c.toc(neutral ? -0x7bd0 : -0x7a74));
        c.put16(c.sp() + 0x38, c.r(6));
        c.set(5, c.u16(c.r(3)));
        c.set(3, destination());
        c.put8(c.r(3) + c.r(0), 0);
        c.put16(c.sp() + 0x3a, c.r(5));
    }
    void opponent() {
        c.set(3, c.u8(event() + 6));
        c.set(0, byte(c.r(3)));
        call.record(c.r(0));
        c.set(4, c.u32(match() + (c.r(0) ? 0 : 4)));
        c.set(0, byte(c.r(3)));
        c.set(8, c.u32(c.r(13)));
        c.set(28, c.r(4));
        c.set({{3, c.r(0) ? 0u : 0x664u}, {5, c.sp() + 0x38}, {6, c.sp() + 0x3a}, {7, c.r(4) * 0x248}});
        c.set(0, c.r(3) + 0x154);
        c.set(4, c.u8(match() + c.r(0)));
        c.set(3, c.r(8) + c.r(7));
        call.external(0x100c7a50, 0x10202bc0);
        c.set({{0, half(c.r(length))}, {3, destination()}, {4, 0}});
        c.put8(c.r(3) + c.r(0), 0);
    }
    void reference(bool first) {
        c.set(0, c.u8(c.r(tag) + 2));
        c.compare(0, c.r(0), 'f');
        if (c.r(0) != 'f') {
            if constexpr (Live) colours(false);
            return;
        }
        c.set(0, c.u32(match() + 0x40));
        c.compare(0, std::int32_t(c.r(0)), -1);
        if (std::int32_t(c.r(0)) < 0) {
            c.set({{0, half(c.r(length))}, {4, literal(first ? 0x42 : 0x4e)}, {3, tail()}});
            return call.external(0x10727890, Live ? (first ? 0x10202c94 : 0x10202d58)
                                                 : (first ? 0x102040d4 : 0x10204048));
        }
        // A deterministic signed remainder selects the wording. The
        // screen includes the active colour's club, the report does not.
        c.set(4, c.u8(event() + 7));
        c.set(3, 0x66660000);
        c.set(5, c.u8(event() + 5));
        c.set(0, 0x66666667);
        if constexpr (Live) {
            c.set(3, byte(c.r(4)));
            c.set(4, c.u32(match() + 4));
            c.set(4, c.r(3) + c.r(28) + c.r(4));
        } else {
            c.set(7, c.u32(match() + 4));
            c.set(4, byte(c.r(4)) + c.r(7));
        }
        c.set({{3, match()}, {6, byte(c.r(5)) + c.r(4)}, {5, first}});
        const auto high = EventCall::high(0x66666667, c.r(6));
        call.carry(high, 1);
        const auto mode = Word(std::int32_t(c.r(6)) % 5);
        c.set({{0, mode}, {4, mode}});
        call.event(0x102064e0, Live ? (first ? 0x10202c68 : 0x10202d2c) : (first ? 0x102040b0 : 0x10204024));
        c.set({{4, c.r(3)}, {0, half(c.r(length))}, {3, tail()}});
        format(Live ? (first ? 0x10202c7c : 0x10202d40) : (first ? 0x102040c0 : 0x10204034));
    }

    void unknown() {
        constexpr Word buffer = Live ? 0x44 : 0x40, small = Live ? 0x3c : 0x38;
        c.set({{3, literal(0x18)}, {6, c.sp() + buffer}, {7, c.sp() + small}, {4, 0}, {5, 0}});
        call.external(0x10739890, Live ? 0x102032b0 : 0x102045f4);
        call.external(0x10768810, Live ? 0x102032b4 : 0x102045f8);
        c.set(5, c.r(3));
        c.set(3, Live ? c.toc(-0x7ba8) : c.r(14));
        c.set({{4, literal(0x29)}, {6, c.sp() + buffer}, {7, c.sp() + small}, {8, Live ? 0x89cu : 0xb0bu}});
        format(Live ? 0x102032d0 : 0x10204614);
        c.set(4, Live ? c.toc(-0x7ba8) : c.r(14));
        c.set({{3, literal(0x36)}, {5, 0}});
        call.external(0x10769b60, Live ? 0x102032e0 : 0x10204624);
        if constexpr (Live) c.set(3, c.toc(-0x7bac));
        c.set(0, 0);
        c.put8(Live ? c.r(3) : c.r(13), 0);
    }
public:
    using Names::CommentaryNames;
    void replace(Token token) {
        switch (token) {
        case Token::player: return this->player();
        case Token::team: return this->team();
        case Token::competition: return this->template competition<false>();
        case Token::stage: return this->template competition<true>();
        case Token::decimal: return decimal(true);
        case Token::number: return decimal(false);
        case Token::localized_number:
            c.set(3, c.u32(event() + 12));
            c.set(4, UINT32_MAX);
            call.external(0x107467a0, Live ? 0x10202b3c : 0x10203fa8);
            return this->append_string(c.r(3), Live ? 0x10202b54 : 0x10203fbc);
        case Token::reference: return reference(true);
        case Token::alternate_reference: return reference(false);
        case Token::opponent: return opponent();
        case Token::neutral: return colours(true);
        case Token::ignored: return;
        case Token::unknown: return unknown();
        }
    }
};
} // namespace cm::aot::match_event::native::detail
