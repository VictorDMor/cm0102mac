#pragma once
#include "event_call.hpp"
#include "engine/match/draw.hpp"
#include "engine/match/transitions.hpp"
#include <optional>

namespace cm::aot::match_event::native {
namespace detail {
namespace events = cm::engine::match::events;

class TransitionContext {
    EventCall& call;
    guest::Cpu& c;
    const std::uint32_t now, last;
    const events::Sequence seq;
    bool matched = false;

    bool compare(std::uint32_t first, std::uint32_t second) {
        const auto left = c.u8(first);
        c.set(3, left);
        const auto right = c.i8(second);
        c.set(0, std::uint32_t(right));
        c.set(3, std::uint32_t(std::int8_t(left)));
        c.compare(0, std::int8_t(left), right);
        return std::int8_t(left) == right;
    }
    bool participants(std::uint32_t entry, std::uint32_t back) {
        c.set(3, c.r(21));
        c.set(4, last);
        c.set(5, now);
        call.event(entry, back);
        c.set(0, std::uint32_t(std::int8_t(c.r(3))));
        call.record(c.r(0));
        matched = c.r(0) != 0;
        return matched;
    }
    void copy(std::uint32_t to, std::uint32_t from) {
        c.set(0, c.u8(from));
        c.put8(to, c.r(0));
    }
    void copy_detail() {
        c.set(0, c.u32(last + 12));
        c.put32(now + 12, c.r(0));
    }
    void choose_variant() {
        call.advance<31>(0x101ffce8);
        c.set(4, c.u32(c.r(31)));
        c.set(3, 0);
        c.set(0, c.u32(c.r(28)));
        const auto sum = c.u16(c.r(4)) + c.r(0);
        c.set(4, sum >> 31);
        c.set(0, std::uint32_t(std::int32_t(sum) % 2));
        c.put16(last + 2, c.r(0));
    }

public:
    TransitionContext(EventCall& call, events::Sequence seq)
        : call(call), c(call.cpu), now(c.r(22)), last(c.r(25)), seq(seq) {}

    std::int8_t current_player() { return c.i8(now + 6); }
    bool changed_player() { return !compare(now + 6, last + 6); }
    bool previous_player_changed() { return !compare(last + 6, now + 6); }
    std::optional<std::int8_t> other_player() {
        const auto player = c.i8(now + 6);
        c.set(0, std::uint32_t(std::uint8_t(player)));
        c.set(4, c.u8(last + 6));
        const auto earlier = std::int8_t(c.r(4));
        c.set(0, std::uint32_t(player));
        c.set(3, std::uint32_t(earlier));
        c.compare(0, player, earlier);
        if (player != earlier) return earlier;
        return std::nullopt;
    }
    bool partner_is_actor() {
        return compare(last + 7, now + 5) && compare(last + 8, now + 6);
    }
    bool reversed_sides() {
        if (!compare(now + 5, last + 7)) return false;
        c.set(0, c.u8(now + 7));
        c.set(4, c.u8(last + 5));
        const auto partner = std::int8_t(c.r(0)), actor = std::int8_t(c.r(4));
        c.set(3, std::uint32_t(partner));
        c.set(0, std::uint32_t(actor));
        c.compare(0, partner, actor);
        return partner == actor;
    }
    std::int32_t current_detail() { return c.i32(now + 12); }
    std::int32_t previous_detail() { return c.i32(last + 12); }
    std::int32_t draw_detail() {
        c.set(4, c.u32(last + 12));
        return std::int32_t(c.r(4));
    }

    bool same_actor() {
        // Dependencies see the branch's actual return address, condition
        // and scratch word even though they all take the same arguments.
        c.set(0, 0);
        c.compare(0, 0, 0);
        const auto same = [&](std::uint32_t back) { return participants(0x10201080, back); };
        switch (seq.previous) {
        case 0x2111: return same(0x101ffef4);
        case 0x210f: return same(0x101fff4c);
        case 0x1fe6: return same(0x101fffa4);
        case 0x1fe7: return same(0x101ffffc);
        case 0x213e: case 0x1f71: return same(0x1020005c);
        case 0x2113:
            if (seq.current < 0x2076) return same(0x10200194);
            c.set(0, 1);
            return same(0x10200dec);
        case 0x1f47:
            if (seq.current == 0x1f44) return same(0x102001ec);
            if (seq.current == 0x1f43) return same(0x10200244);
            return same(0x102003d4);
        case 0x1f62: case 0x1f63: case 0x2150:
            c.set(0, std::uint16_t(seq.previous - 0x1f62));
            return same(0x1020043c);
        case 0x216e:
            c.set(0, std::uint16_t(seq.previous - 0x1f4e));
            return same(0x10200f90);
        default: throw std::logic_error("Unexpected participant rule");
        }
    }
    bool same_actor_after_draw() { return participants(0x10201080, 0x1020081c); }
    bool compatible() { return participants(0x102010c0, 0x102002e8); }

    std::int32_t third() {
        switch (seq.previous) {
        case 0x1f69: return call.third(0x101ffdb4);
        case 0x2113: return call.third(0x1020014c);
        case 0x1f84: return call.third(0x102005dc);
        case 0x1f85: return call.third(0x10200674);
        default: throw std::logic_error("Unexpected event draw");
        }
    }
    bool odd() {
        const auto back = seq.previous == 0x1f4d ? 0x102002acu : seq.previous == 0x1f43 ? 0x10200350u :
                          seq.previous == 0x1f80 ? 0x1020070cu : 0x10200f3cu;
        call.advance<31>(back);
        c.set(3, c.u32(c.r(31)));
        c.set(0, c.u32(c.r(28)));
        const auto sum = c.u16(c.r(3)) + c.r(0);
        c.set(3, sum >> 31);
        c.set(0, std::uint32_t(std::int32_t(sum) % 2));
        call.record(c.r(0));
        return c.r(0) != 0;
    }
    std::int32_t fifth() {
        call.advance<31>(0x102007b8);
        c.set(5, c.u32(c.r(31)));
        c.set(3, 0x66660000);
        c.set(4, c.u32(c.r(28)));
        c.set(0, 0x66666667);
        const auto sum = c.u16(c.r(5)) + c.r(4);
        c.set(4, sum);
        const auto high = (std::int64_t(std::int32_t(sum)) * 0x66666667) >> 32;
        c.s.wr<1>(guest::reg::xer_ca, high < 0 && (high & 1));
        c.set(3, sum >> 31);
        const auto remainder = std::int32_t(sum) % 5;
        c.set(0, std::uint32_t(remainder));
        call.record(c.r(0));
        return remainder;
    }
    std::int32_t draw(std::int32_t limit) {
        c.set(27, std::uint32_t(limit));
        c.s.wr<1>(guest::reg::xer_ca, 1);
        call.advance<31>(0x10200aa8);
        c.set(3, c.u32(c.r(31)));
        c.compare(0, limit, 0);
        c.set(0, c.u32(c.r(28)));
        const auto sum = c.u16(c.r(3)) + c.r(0);
        c.set(3, sum);
        const auto value = engine::match::draw::bounded(sum, limit);
        c.set(0, std::uint32_t(value));
        c.set(26, c.r(0));
        c.compare(0, value, 0);
        return value;
    }

    std::int16_t apply(events::Transition result) {
        using enum events::Update;
        const auto [previous, current, last_player, direction] = seq;
        const auto code = result.code;
        if (result.update == amend || result.update == amend_variant) {
            c.compare(0, 0, 0);
            c.set(0, std::uint32_t(code));
            c.put16(last, c.r(0));
            if (result.update == amend_variant) choose_variant();
            return 0;
        }

        // Keep the final comparison at this boundary. A successful call,
        // signed remainder or changed player has already set it.
        if (!code) {
            if (events::retain_previous(previous)) c.compare(0, current, 0x1f47);
            else c.compare(0, previous, 0x1f80);
        } else if (result.update == pair) {
            c.set(0, std::uint32_t(direction));
            call.record(c.r(0));
        } else if (previous == 0x2021 && current == 0x1f62) {
            c.compare_logical(0, 0, 1);
        } else if (!matched && code != -0x2169 && code != 0x2144 && code != 0x2145 &&
                   code != 0x2146 && code != 0x2165 && !(previous == 0x1f43 && current == 0x1f9d)) {
            c.compare(0, 0, 0);
        }

        if (result.update == none) return code;
        if (result.update == pair || result.update == pair_with_detail) {
            copy(now + 7, now + 5);
            copy(now + 8, now + 6);
            copy(now + 5, last + 5);
            copy(now + 6, last + 6);
            if (result.update == pair_with_detail) copy_detail();
        } else {
            // A reversed pair reuses the byte just compared, even if the
            // backing packet changes during this sequence of stores.
            if (result.update == exchange) c.put8(now + 5, c.r(4));
            else copy(now + 5, last + 5);
            for (unsigned field = 6; field <= 8; ++field) copy(now + field, last + field);
            copy_detail();
        }
        return code;
    }
};

inline std::int16_t transition(EventCall& call) {
    auto& c = call.cpu;
    c.set(23, std::uint32_t(c.i16(c.r(4))));
    if (const auto match = c.r(24)) {
        c.set(27, c.u8(match + 0x7921));
        c.set(3, match);
        call.engine(0x101fea10, 0x101ffbb0);
        c.set(5, c.u8(match + 0x792f));
        c.set(26, c.r(3));
        c.set(6, c.u8(match + 0x791c));
        c.set(3, match);
        c.set(4, 0);
        call.engine(0x101eea30, 0x101ffbc8);
        c.set(5, c.u8(match + 0x792f));
        c.set(3, match);
        c.set(6, c.u8(match + 0x791c));
        c.set(4, 1);
        call.engine(0x101eea30, 0x101ffbdc);
    } else {
        // Without a match the caller's r27 still supplies the player.
        c.set(26, 0);
    }
    const auto next = c.i16(c.r(21) + 8);
    c.set(3, std::uint32_t(next));
    const auto first = c.i16(c.r(21) + 6);
    c.set(0, std::uint32_t(first));
    c.compare(0, next, first);
    if (next == first) return 0;
    const auto slot = events::previous_slot(next);
    c.set(0, std::uint32_t(slot));
    c.set(3, std::uint32_t(slot * 20));
    c.compare(0, std::int16_t(c.r(23)), 0x1f6f);
    c.set(25, c.r(21) + 0x30 + c.r(3));
    c.set(24, std::uint32_t(c.i16(c.r(25))));
    const events::Sequence seq{std::int16_t(c.r(24)), std::int16_t(c.r(23)), std::int8_t(c.r(27)), std::int8_t(c.r(26))};
    TransitionContext context(call, seq);
    return context.apply(events::select_transition(seq, context));
}
} // namespace detail

inline void select_transition(State& s, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(s, 0x101ffb70, dependencies);
    auto& c = call.cpu;
    call.save<21>();
    c.set(24, c.r(5));
    call.record(c.r(24));
    c.set(28, c.toc(-0x7b90));
    c.set(29, c.toc(-0x7b8c));
    c.set(22, c.r(4));
    c.set(30, c.toc(-0x7b88));
    c.set(21, c.r(3));
    c.set(31, c.toc(-0x7b84));
    call.push(0x80);
    call.finish<21>(0x80, std::uint32_t(detail::transition(call)));
}
} // namespace cm::aot::match_event::native
