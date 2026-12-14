#pragma once
#include "event_call.hpp"
#include "event_queue.hpp"
#include "engine/match/draw.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::match_event::native::detail {
class Emitter {
    EventCall& call;
    guest::Cpu& c;
    EventQueue queue;
    const std::uint32_t base, match, packet;

    std::int16_t code() const { return std::int16_t(c.r(24)); }
    std::int8_t side() const { return std::int8_t(c.r(26)); }
    void record(std::int32_t value) {
        c.set(0, std::uint32_t(value));
        call.record(c.r(0));
    }

    void report_side() {
        c.set(3, c.r(20) + 0x18);
        c.set(6, c.sp() + 0x54);
        c.set(7, c.sp() + 0x38);
        c.set(4, 0);
        c.set(5, 0);
        call.external(0x10739890, 0x10201204);
        call.external(0x10768810, 0x10201208);
        c.set(5, c.r(3));
        c.set(3, c.r(18));
        c.set(4, c.r(20) + 0x29);
        c.set(6, c.sp() + 0x54);
        c.set(7, c.sp() + 0x38);
        c.set(8, 0x48d);
        call.external(0x1077b720, 0x10201224);
        c.set(4, c.r(18));
        c.set(3, c.r(20) + 0x36);
        c.set(5, 0);
        call.external(0x10769b60, 0x10201234);
        c.set(3, c.toc(-0x7bac));
        c.set(0, 0);
        c.put8(c.r(3), 0);
    }

    void replace_last() {
        const auto slot = queue.next();
        c.set(3, std::uint32_t(slot));
        c.set(10, c.u32(packet + 12));
        record(slot);
        for (unsigned n = 9; n >= 6; --n) c.set(n, c.u8(packet + n - 1));
        c.set(0, slot ? std::uint32_t(slot - 1) : 11);
        c.put16(base + 8, c.r(0));
        const auto count = queue.history_size();
        c.set(11, std::uint32_t(count));
        record(count);
        if (count > 0) {
            const auto position = queue.next();
            const auto tail = c.i16(base + 0x964 + count * 20);
            const auto last = c.i16(base + 0x30 + position * 20);
            c.set(0, std::uint32_t(last));
            c.compare(0, tail, last);
            if (tail == last) {
                c.set(0, std::uint32_t(count - 1));
                c.put16(base + 6, c.r(0));
            }
        }
        c.set(3, base);
        c.set(5, match);
        call.event(0x10201180, 0x10201314);
    }

    bool transition() {
        c.set(0, 0xffffffff);
        c.put16(packet, c.r(24));
        for (unsigned n = 25; n <= 28; ++n) c.put8(packet + n - 20, c.r(n));
        c.put32(packet + 12, c.r(29));
        c.put8(packet + 16, 0xff);
        c.set(0, c.u8(match + 0x7929));
        c.compare(0, std::int32_t(c.r(0)), 2);
        if (c.r(0) == 2) return false;

        c.set(4, packet);
        call.event(0x101ffb70, 0x10201290);
        c.set(4, c.r(3));
        const auto replacement = std::int16_t(c.r(4));
        record(replacement);
        if (replacement > 0) {
            replace_last();
            return true;
        }
        if (replacement < 0) {
            c.set(0, 0u - c.r(4));
            c.set(24, std::uint32_t(std::int16_t(c.r(0))));
        }
        return false;
    }

    void qualify() {
        const auto club = c.u32(match + 0x3118);
        c.set(3, club);
        c.compare_logical(0, club, 0);
        if (!club) return;
        c.set(3, c.u32(club + 0x18));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            record(c.i8(c.r(3) + 0x4c));
            if (c.r(0)) return;
        }
        c.set(5, c.u32(match + 0x30d8));
        c.set(3, base);
        c.set(6, c.u8(match + 1));
        c.set(4, packet);
        call.event(0x101ff1d0, 0x10201360);
        c.set(24, c.r(3));
    }

    int clock_minute(std::int16_t ticks) {
        call.carry(call.high(0x2e8ba2e9, std::uint32_t(ticks)), 1);
        return events::clock_minute(ticks);
    }
    void stamp() {
        const auto index = events::catalog_index(code());
        const auto type = events::known_index(index) ? c.i8(c.r(23) + index * 20) : 0;
        c.set(20, std::uint32_t(type));
        c.put8(match + std::uint32_t(side() * 1000 + code() - 0x1d08), 1);
        const auto direct = c.i8(match);
        const auto period = c.i16(match + 0x794c);
        const auto ticks = c.i16(match + 0x7948);
        const auto minute = std::uint8_t(direct ? ticks : clock_minute(ticks));
        queue.reset_period(period);
        c.set(5, std::uint32_t(events::event_minute(period, minute, std::int8_t(c.r(19)))));
        const auto next = queue.next_address();
        c.set(19, std::uint32_t(code() * 20));
        c.set(17, 0);
        c.put8(next + 4, c.r(5));
        c.put16(queue.next_address() + 2, 0);
    }

    void advance_pool() {
        c.set(3, c.toc(-0x7b88));
        c.set(4, c.u32(c.r(22)));
        c.set(0, c.u32(c.r(3)));
        c.set(3, c.r(4) + 2);
        c.compare_logical(0, c.r(3), c.r(0));
        c.put32(c.r(22), c.r(3));
        if (c.r(3) <= c.r(0)) return;
        c.set(0, c.toc(-0x7b8c));
        c.put32(c.r(22), c.r(0));
        call.external(0x1077b770, 0x10201510);
        c.set(0, c.r(3) & 0xffff);
        c.put32(c.r(21), c.r(0));
    }

    // A description's first sample stages the signed conversions in this
    // caller's frame. Only the correction belongs to the jitter routine.
    std::int32_t scaled(std::int32_t limit) {
        namespace draw = engine::match::draw;
        guest::Fpu fp(c);
        c.compare(0, limit, limit > 65535 ? 65535 : -65535);
        c.set(4, 0x43300000);
        c.set(0, std::uint32_t(limit) ^ 0x80000000);
        c.set(3, c.toc(-0x52a4));
        c.set(6, 0x80010000);
        c.put32(c.sp() + 0x88, c.r(0));
        c.set(5, 0x10000);
        c.set_f(2, c.f64(c.r(3) + 8));
        c.set(6, 0x80008001);
        c.put32(c.sp() + 0x84, c.r(4));
        const auto tenfold = std::uint32_t(limit) * 10;
        c.set(0, tenfold);
        c.set(7, c.u32(c.r(22)));
        c.set(5, 65535);
        c.set_f(1, c.f64(c.sp() + 0x84));
        c.set_f(0, c.f64(c.r(3)));
        c.set(3, call.high(c.r(6), tenfold));
        c.set_f(1, fp.fsub(c.f(1), c.f(2)));
        c.set(8, c.u16(c.r(7)));
        c.set(7, c.u32(c.r(21)));
        c.put32(c.sp() + 0x7c, c.r(4));
        c.set_f(1, fp.fdiv(c.f(1), c.f(0)));
        const auto sum = c.r(8) + c.r(7);
        const auto residue = draw::residue(sum);
        c.set(7, sum);
        call.carry(tenfold + c.r(3), 15);
        c.set(4, sum - std::uint32_t(residue));
        c.set(3, std::uint32_t(draw::correction_limit(limit)));
        c.set(0, std::uint32_t(residue) ^ 0x80000000);
        c.put32(c.sp() + 0x80, c.r(0));
        c.set_f(0, fp.fsub(c.f64(c.sp() + 0x7c), c.f(2)));
        c.put64(c.sp() + 0x74, fp.fctiwz(0, fp.fmul(c.f(1), c.f(0))));
        c.set(17, c.u32(c.sp() + 0x78));
        call.event(0x101ff5f0, 0x102015dc);
        call.carry(call.high(0x66666667, c.r(3) + 5), 2);
        return draw::corrected(limit, c.r(17), std::int32_t(c.r(3)));
    }

    void variant() {
        if (queue.count() <= 1) return;
        const auto limit = c.i32(queue.row() + 16);
        c.set(18, std::uint32_t(limit));
        if (limit) {
            advance_pool();
            if (engine::match::draw::scaled(limit)) c.set(17, std::uint32_t(scaled(limit)));
            else {
                const auto cursor = c.u32(c.r(22));
                const auto salt = c.u32(c.r(21));
                c.set(17, std::uint32_t(engine::match::draw::bounded(c.u16(cursor) + salt, limit)));
            }
        }
        c.set(7, 0);
        c.set(6, 0);
        c.set(5, 0);
        events::pick_description(std::int32_t(c.r(17)), queue);
    }

    void follow(std::int16_t description, std::uint32_t back) {
        if (description == 0x21e3) {
            c.set(0, c.i8(match + 0x77c4) == 0);
            c.set(6, 0xffffffff);
            c.set(7, c.r(0));
        } else {
            c.set(6, c.u8(packet + 5));
            c.set(7, c.u8(packet + 6));
        }
        c.set(3, base);
        c.set(5, match);
        c.set(4, std::uint32_t(description));
        c.set(8, 0xffffffff);
        c.set(9, 0xffffffff);
        c.set(10, 0);
        call.event(0x10201180, back);
    }

    bool reaction(std::int16_t description, std::uint32_t actor_back,
                  std::uint32_t reaction_back, std::uint32_t emit_back) {
        c.set(4, c.u8(packet + 6));
        c.set(3, match);
        c.set(5, c.u8(packet + 5));
        call.engine(0x101e3180, actor_back);
        c.set(4, std::uint32_t(description));
        call.external(0x10289d50, reaction_back);
        record(std::int8_t(c.r(3)));
        if (!c.r(0)) return false;
        follow(description, emit_back);
        return true;
    }

    bool same_minute() {
        c.compare_logical(0, match, 0);
        if (!match) return false;
        const auto ticks = c.i16(match + 0x7948);
        const auto previous = c.i16(match + 0x77c2);
        const auto minute = clock_minute(ticks);
        c.set(0, std::uint32_t(minute));
        c.compare(0, previous, minute);
        return minute == previous;
    }
    void respond() {
        c.set(0, std::uint32_t(code()));
        c.compare(0, code(), 0x2153);
        if (code() == 0x2153 && !reaction(0x219f, 0x10201bec, 0x10201bf4, 0x10201c20))
            reaction(0x21a0, 0x10201c34, 0x10201c3c, 0x10201c68);

        c.set(0, std::uint32_t(code()));
        if (events::ends_sequence(code())) {
            c.compare(0, code(), code());
            return;
        }
        c.compare(0, code(), 0x21c0);
        record(c.i8(base + 5));
        if (!c.r(0)) return;
        record(c.i8(base + 4));
        if (!c.r(0)) return;
        const auto saved = c.i16(base + 10);
        c.set(3, std::uint32_t(saved));
        const auto next = queue.next();
        c.set(0, std::uint32_t(next));
        c.compare(0, saved, next);
        if (saved != next) return;
        c.set(3, base);
        c.set(4, c.r(24));
        call.event(0x10201e30, 0x10201cb0);
        const auto category = std::int8_t(c.r(3));
        record(category);
        if (!category) return;
        c.compare(0, category, category < 0 ? -2 : 2);
        if (category == -1) {
            follow(events::follow_up(category, false), 0x10201d8c);
        } else if (category == 1 || category == -2) {
            const bool recent = same_minute();
            const auto back = category == 1 ? (recent ? 0x10201df4u : 0x10201e1cu)
                                            : (recent ? 0x10201d3cu : 0x10201d64u);
            follow(events::follow_up(category, recent), back);
        }
    }

public:
    explicit Emitter(EventCall& call) : call(call), c(call.cpu), queue(c), base(c.r(31)), match(c.r(30)), packet(c.sp() + 0x40) {}

    void run() {
        const auto partner = std::int8_t(c.r(28));
        if (!events::valid_sides(side(), partner)) {
            if (side() >= 0) {
                if (side() > 1) c.compare(0, side(), 1);
                else {
                    c.set(0, std::uint32_t(partner));
                    c.compare(0, partner, partner < -1 ? -1 : 1);
                }
            }
            report_side();
            return;
        }
        if (!events::valid_code(code())) {
            c.compare(0, code(), code() < events::first_code ? events::first_code : events::past_last_code);
            return;
        }
        if (transition()) return;
        qualify();
        stamp();
        variant();
        queue.publish();
        record(c.i8(base + 3));
        if (c.r(0)) {
            const auto slot = queue.next();
            c.set(0, std::uint32_t(slot));
            c.set(3, match);
            c.set(4, base + 0x120 + slot * 0xb2);
            call.engine(0x101f7c10, 0x1020172c);
        }
        if (!queue.archive_packets()) return;
        queue.prune();
        queue.advance();
        queue.announce();
        respond();
    }
};
} // namespace cm::aot::match_event::native::detail

namespace cm::aot::match_event::native {
inline void emit_event(State& s, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(s, 0x10201180, dependencies);
    auto& c = call.cpu;
    call.save<17>();
    c.set(26, c.r(7));
    c.set(18, c.toc(-0x7ba8));
    c.set(21, c.toc(-0x7b90));
    c.set(30, c.r(5));
    c.set(22, c.toc(-0x7b84));
    c.set(31, c.r(3));
    c.set(20, c.toc(-0x52a0));
    c.set(24, c.r(4));
    c.set(23, c.toc(-0x5298));
    c.set(25, c.r(6));
    c.set(27, c.r(8));
    c.set(28, c.r(9));
    c.set(29, c.r(10));
    call.push(0xd0, true);
    detail::Emitter(call).run();
    call.finish<17>(0xd0, c.r(3));
}
} // namespace cm::aot::match_event::native
