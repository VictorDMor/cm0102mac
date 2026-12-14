#pragma once
#include "guest_abi.hpp"
#include "engine/match/emission.hpp"
#include <bit>

namespace cm::aot::match_event::native::detail {
namespace events = cm::engine::match::events;

// Addresses and field widths are confined to the live queue view. The
// producer, history cursor and oldest packet can alias the writer's data.
// Re-resolve the destination of each write as the original does.
class EventQueue {
    guest::Cpu& c;
    const std::uint32_t queue, catalog;
    static std::uint32_t offset(int pos) { return std::uint32_t(pos) * 20; }
    static std::uint32_t packet(int pos) { return 0x30 + offset(pos); }
    static std::uint32_t archive(int pos) { return 0x978 + offset(pos); }

    void append(std::uint32_t source, int size) {
        c.set(5, 0xffffffff);
        c.put8(queue + archive(size) + 4, c.u8(source + 4));
        const auto description = queue + archive(history_size());
        c.put16(description, c.u16(source));
        for (unsigned i = 5; i <= 8; ++i) {
            const auto destination = queue + archive(history_size());
            c.put8(destination + i, c.u8(source + i));
        }
        const auto detail = queue + archive(history_size()) + 12;
        c.put32(detail, c.u32(source + 12));
        const auto variant = history_size();
        c.set(6, std::uint32_t(variant));
        c.set(7, std::uint32_t(c.i16(source + 2)));
        c.put16(queue + archive(variant) + 2, c.r(7));
        c.put8(queue + archive(history_size()) + 16, 0xff);
        c.put16(queue + 6, std::uint32_t(history_size() + 1));
    }

    bool protected_packet(std::int16_t code) {
        const auto index = events::catalog_index(code);
        c.set(5, std::uint32_t(index));
        const auto type = [&] {
            c.set(4, events::known_index(index) ? std::uint32_t(c.i8(catalog + offset(index))) : 0);
            return c.r(4);
        };
        if (type() == 1 || type() == 2) return true;
        c.set(4, std::uint32_t(c.i8(queue)));
        return !c.r(4);
    }

    bool increment(unsigned field, int pos) {
        c.put16(queue + field, std::uint32_t(pos + 1));
        if (std::int16_t(pos + 1) < events::queue_size) return false;
        c.put16(queue + field, 0);
        return true;
    }

public:
    EventQueue(guest::Cpu& c) : c(c), queue(c.r(31)), catalog(c.r(23)) {}
    std::uint32_t row() const { return catalog + c.r(19) - 20 * events::first_code; }
    std::uint32_t next_address() const { return queue + packet(next()); }
    std::int16_t next() const { return c.i16(queue + 8); }
    std::int16_t history_size() const { return c.i16(queue + 6); }
    std::int16_t oldest() const { return c.i16(queue + 14); }
    std::int8_t depth() const { return c.i8(row() + 4); }
    std::int16_t count() const { return c.i16(row() + 12); }

    std::int16_t weight(std::uint32_t n) {
        const auto weights = c.u32(row() + 8);
        const auto value = c.i16(weights + n * 0x10c);
        c.set(7, c.r(7) + std::uint32_t(value));
        c.set(5, (n + 1) * 0x10c);
        c.set(6, n + 1);
        return value;
    }
    void use(std::uint32_t n) {
        c.set(5, n * 0x10c);
        c.set(6, n);
        c.put16(next_address() + 2, n);
    }
    void reset_period(std::int16_t stamp) {
        if (c.i32(queue + 0x4028) == stamp) return;
        for (unsigned field : {8, 12, 14}) c.put16(queue + field, 0);
        c.put8(queue + 5, 0);
        c.put8(queue + 2, 0);
        c.put32(queue + 0x4028, std::uint32_t(stamp));
    }
    void publish() {
        c.set(4, 0xffffffff);
        c.put16(next_address(), c.r(24));
        for (unsigned n = 25; n <= 28; ++n) c.put8(next_address() + n - 20, c.r(n));
        c.put32(next_address() + 12, c.r(29));
        const auto position = next_address();
        c.set(0, position - queue - 0x30);
        c.set(3, position - 0x30);
        // MatchEventsCapture recognizes this one-byte store as the
        // commit of the complete packet. Later flag writes must not
        // produce duplicate events, even without an intervening call.
        c.s.pc = 0x10201704;
        c.put8(position + 16, 0xff);
        c.s.pc = 0x10201708;
    }

    // False means a nonzero invalid packet ends the entire emission. A
    // cleared packet, unlike an invalid one, is skipped in the ring.
    bool archive_packets() {
        if (depth() <= 0 && !c.i8(row() + 2) && c.i8(queue + 1) == -1) return true;
        const auto current = next();
        c.set(6, std::uint32_t(current));
        auto [pos, requested] = events::history_window(current, *this);
        c.set(7, std::uint32_t(requested));
        c.set(5, c.r(7));
        for (;;) {
            c.set(4, std::uint32_t(pos));
            const auto size = history_size();
            c.set(6, std::uint32_t(size));
            if (size >= events::history_capacity) break;
            const auto source = queue + packet(std::int16_t(pos));
            c.set(3, source - 0x30);
            const auto code = c.i16(source);
            c.set(5, std::uint32_t(code));
            if (events::valid_code(code)) {
                append(source, size);
                if (std::int16_t(pos) == next()) break;
            } else if (code) {
                c.set(0, std::uint32_t(code));
                c.compare(0, code, 0);
                return false;
            }
            pos = events::next_packet(pos);
        }
        c.put16(queue + 14, std::uint32_t(pos));
        return true;
    }

    void prune() {
        if (!c.i8(row() + 7)) return;
        const auto current = next();
        auto pos = events::previous_packet(current);
        c.set(5, std::uint32_t(current));
        c.set(4, c.u8(queue + 2));
        const auto first = c.i16(queue + 12);
        const auto boundary = c.r(4) ? first : 0;
        c.set(7, std::uint32_t(boundary));
        c.set(6, c.r(7));
        if (!c.r(4) && first == current) return;
        for (;;) {
            const auto at = queue + packet(std::int16_t(pos));
            const auto code = c.i16(at);
            c.set(7, std::uint32_t(code));
            if (protected_packet(code)) return;
            const auto distance = std::uint32_t(boundary - std::int16_t(pos));
            c.set(7, 0);
            c.set(5, std::countl_zero(distance));
            c.put16(at, 0);
            c.set(4, distance == 0);
            if (distance == 0) return;
            pos = events::previous_packet(pos);
        }
    }
    void advance() {
        const auto first = c.i16(queue + 12);
        if (first == next() && c.i8(queue + 2)) {
            increment(12, first);
            c.set(4, 0xffffffff);
            c.put8(queue + packet(c.i16(queue + 12)) + 16, 0xff);
            const auto at = queue + packet(c.i16(queue + 12));
            c.put16(at, c.u16(at) & 0x7fff);
        }
        if (increment(8, next())) c.put8(queue + 2, 1);
        const auto start = oldest();
        if (start == next()) increment(14, start);
    }
    void announce() {
        const auto mode = c.i8(queue);
        c.set(3, catalog + c.r(19) - 0x20000);
        if (events::announces(mode, std::int8_t(c.r(20))) || c.i8(row() + 2)) {
            c.put8(queue + 5, 1);
            c.put16(queue + 10, std::uint32_t(next()));
            if (c.i8(row() + 2)) {
                c.put8(queue + 1, c.r(26));
                c.put8(queue + 4, 0);
            }
        }
        if (c.i8(queue + 4)) {
            c.set(3, 0xffffffff);
            c.put8(queue + 1, 0xff);
            c.put8(queue + 4, 0);
        }
        if (c.i8(queue + 1) != -1) {
            c.set(4, 1);
            c.set(3, std::uint32_t(std::int8_t(c.r(26))));
            c.put8(queue + 5, 1);
            c.put16(queue + 10, std::uint32_t(next()));
            if (std::int8_t(c.r(3)) != c.i8(queue + 1)) c.put8(queue + 4, 1);
        }
    }
};
} // namespace cm::aot::match_event::native::detail
