#pragma once
#include "commentary_line.hpp"
#include "match_presentation.hpp"
#include <bit>

namespace cm::aot::match_event::native::detail {

class CommentarySample : private EventLayout {
    using Word = std::uint32_t;
    EventCall& call;
    guest::Cpu& c;
    Word queue() const { return c.r(23); }
    Word event() const { return c.r(24); }
    Word manager() const { return c.toc(-0x7bb0); }
    Word channel() const { return c.sp() + 0x2074; }
    Word row() const { return Word(c.i16(c.sp() + 0x206c)); }
    Word current(Word at) const { return Word(c.i16(at)); }
    Word speed() const { return match_simulation_speed(c.u8(queue() + EventLayout::speed)); }

    bool has_sample() {
        c.set(0, Word(c.i8(event() + 16)));
        call.record(c.r(0));
        const auto part = std::int8_t(c.r(0));
        if (part > 0) return false;
        c.set(0, speed());
        c.compare_logical(0, c.r(0), 101);
        if (!markup::play_sample(part, c.r(0)) || commentary_event_without_lines(c.s)) return false;
        c.set(0, row());
        c.set(3, Word(c.i16(event() + 2)));
        c.set(7, offset(std::int32_t(c.r(0))));
        c.set(0, c.toc(-0x5298));
        c.set(4, c.r(0) + c.r(7));
        c.set(5, c.u32(c.r(4) + 8));
        c.set(4, c.r(4) + 8);
        c.set(0, line(std::int32_t(c.r(3))));
        c.set(3, c.r(5) + c.r(0));
        c.set(0, Word(c.i8(c.r(3) + 4)));
        call.record(c.r(0));
        return c.r(0) != 0;
    }
    bool select_handle() {
        c.set(0, c.toc(-0x5298));
        c.set(5, 0);
        c.put32(c.r(2) - 0x3908, 0);
        c.set(3, c.r(0) + c.r(7));
        c.set(0, Word(c.i8(c.r(3) + 6)));
        call.record(c.r(0));
        if (c.r(0)) {
            c.set(3, c.u32(channel()));
            c.set(3, current(c.r(3)));
            c.set(6, queue() + handle(c.r(3)));
        } else c.set(6, c.r(2) - 0x3904);
        c.compare_logical(0, c.r(6), 0);
        c.put32(c.r(2) - 0x3908, c.r(6));
        return c.r(6) != 0;
    }
    void play() {
        c.set(5, Word(-2));
        c.set(0, c.toc(-0x5298));
        c.put8(c.r(6), c.r(5));
        c.set(3, c.r(0) + c.r(7));
        c.set(3, c.u8(c.r(3) + 5));
        const auto mode = std::int8_t(c.r(3));
        c.set(0, Word(mode));
        call.record(c.r(0));
        if (mode) c.compare(0, mode, 2);
        bool away = false;
        if (mode == 0) {
            c.set(3, Word(c.i8(event() + 6)));
            c.set(0, (0u - c.r(3)) | c.r(3));
            away = c.r(3) != 0;
        } else if (mode == 2) {
            c.set(0, Word(c.i8(event() + 6)));
            away = c.r(0) != 0;
            c.set(0, std::countl_zero(c.r(0)));
        }
        c.set(13, markup::sound_side(mode, away));
        c.set(0, Word(c.i16(event() + 2)));
        c.set(3, c.r(22) + 1);
        c.set(5, c.u32(c.r(4)));
        c.set(4, c.r(5) + line(std::int32_t(c.r(0))) + 4);
        call.external(0x10746280, 0x10203660);
        c.set(6, c.r(3));
        c.set(4, c.u32(c.r(2) - 0x3908));
        c.set(3, manager());
        c.set({{5, Word(std::int8_t(c.r(13)))}, {7, 0}});
        call.external(0x10742740, 0x10203678);
    }
    void timestamp() {
        c.set(3, c.u32(channel()));
        c.set(13, current(c.r(3)));
        call.external(0x10746a30, 0x10203684);
        c.set({{0, c.r(13) * 4}, {4, 0x51ec0000}, {5, queue() + c.r(13) * 4}});
        c.set(0, row());
        c.put32(c.r(5) + started(0), c.r(3));
        c.set({{6, 0x51eb851f}, {5, offset(std::int32_t(c.r(0)))}});
        c.set(0, c.toc(-0x5298));
        c.set(3, Word(c.i16(event() + 2)));
        c.set(4, c.r(0) + c.r(5));
        c.set(5, speed());
        c.set(0, line(std::int32_t(c.r(3))));
        c.set(3, c.u32(c.r(4) + 8));
        c.set(3, c.r(3) + c.r(0));
        // Keep the same empty-event recovery as the generated tail. It
        // still records the start and publishes a duration of zero.
        const auto pace = commentary_event_without_lines(c.s) ? std::int16_t(0) : c.i16(c.r(3) + 2);
        const auto product = Word(pace) * c.r(5);
        const auto high = EventCall::high(c.r(6), product);
        call.carry(high, 5);
        c.set(3, high >> 31);
        c.set(0, Word(markup::duration(c.r(5), pace)));
        c.put32(queue() + duration, c.r(0));
    }
public:
    explicit CommentarySample(EventCall& call) : call(call), c(call.cpu) {}

    // The sound engine can rotate the current slot on any of these calls.
    void prepare() {
        c.set(3, manager());
        c.set(0, c.r(3) + 0x2c58);
        c.set(3, c.r(0));
        c.put32(channel(), c.r(0));
        c.set(0, current(c.r(3)));
        c.set(3, queue() + c.r(0));
        c.set(4, c.u8(c.r(3) + sound(0)));
        c.set(0, Word(std::int8_t(c.r(4))));
        c.compare(0, std::int32_t(c.r(0)), -1);
        if (c.r(0) != UINT32_MAX) {
            c.set(3, manager());
            call.external(0x10742b00, 0x10202268);
            c.set(0, Word(std::int8_t(c.r(3))));
            call.record(c.r(0));
            if (!c.r(0)) {
                c.set(3, c.u32(channel()));
                c.set(0, current(c.r(3)));
                c.set(3, manager());
                c.set(4, queue() + c.r(0));
                c.set(4, c.u8(c.r(4) + sound(0)));
                call.external(0x10742b80, 0x10202288);
                c.set(3, c.u32(channel()));
                c.set(4, UINT32_MAX);
                c.set(0, current(c.r(3)));
                c.set(3, queue() + c.r(0));
                c.put8(c.r(3) + sound(0), c.r(4));
            }
        }
        c.set(3, c.u32(channel()));
        c.set(15, current(c.r(3)));
        c.set(3, queue() + c.r(15));
        c.set(0, Word(c.i8(c.r(3) + sound(0))));
        c.compare(0, std::int32_t(c.r(0)), -1);
        if (c.r(0) == UINT32_MAX) {
            c.set({{3, c.r(22) + 1}, {4, c.r(22) + 12}});
            call.external(0x10746280, 0x102022c4);
            c.set({{6, c.r(3)}, {4, sound(c.r(15))}});
            c.set(3, manager());
            c.set({{5, 2}, {4, queue() + c.r(4)}, {7, 1}});
            call.external(0x10742740, 0x102022e0);
        }
    }
    void finish() {
        c.set(3, c.u32(channel()));
        c.set(4, UINT32_MAX);
        c.set(0, current(c.r(3)));
        c.set(3, queue() + c.r(0));
        c.put8(c.r(3) + handle(0), c.r(4));
        if (has_sample() && select_handle()) play();
        timestamp();
    }
};
} // namespace cm::aot::match_event::native::detail
