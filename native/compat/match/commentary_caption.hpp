#pragma once
#include "commentary_tokens.hpp"

namespace cm::aot::match_event::native::detail {

// The screen starts with the event side's colours. A tag may replace
// either colour and the table may move while the message is displayed.
class CommentaryCaption {
    using Word = std::uint32_t;
    EventCall& call;
    guest::Cpu& c;

    Word buffer() const { return c.sp() + 0x189c; }
    Word packet() const { return c.r(24); }
    Word offset() const { return c.sp() + 0x2070; }
    Word control() const { return Word(c.i16(c.sp() + 0x20fa)); }
    Word manager() const { return c.toc(-0x7bb0); }
    void colours() {
        c.set(4, c.u8(packet() + 6));
        c.set(0, Word(std::int8_t(c.r(4))));
        call.record(c.r(0));
        c.set(3, c.u32(c.r(27) + (c.r(0) ? 4 : 0)));
        c.set(0, Word(std::int8_t(c.r(4))));
        c.set(8, c.u32(c.r(13)));
        c.set({{0, c.r(0) * 0x664}, {28, c.r(3)}, {5, c.sp() + 0x38}, {6, c.sp() + 0x3a},
               {7, c.r(3) * 0x248}});
        c.set(3, c.r(27) + c.r(0));
        c.set(4, c.u8(c.r(3) + 0x154));
        c.set(3, c.r(8) + c.r(7));
        call.external(0x100c7a50, 0x102023b8);
    }
    void fit() {
        call.external(0x1076d1e0, 0x102033b8);
        c.set(4, c.u32(c.sp() + 0x20fc));
        c.set(0, c.r(4) - 16);
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        if (std::int32_t(c.r(3)) <= std::int32_t(c.r(0))) return;
        c.set(3, buffer());
        auto& s = c.s;
        call.service<0x1077dbd0, try_modern_string_core, string_core_entries>(
            0x102033d0, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        c.set(0, c.u8(c.sp() + 0x2103));
        c.set(13, Word(std::int16_t(c.r(3))));
        c.set(0, Word(std::int8_t(c.r(0))));
        call.record(c.r(0));
        if (c.r(0)) {
            const Word high = EventCall::high(0x66666667, c.r(13));
            call.carry(high, 1);
            const Word fifth = Word(std::int32_t(c.r(13)) / 5);
            c.set({{0, fifth}, {3, buffer() + fifth}, {4, 0}, {5, 1}, {6, high >> 31}});
            return call.external(0x10746e80, 0x1020340c);
        }
        c.set(3, c.u32(c.sp() + 0x20fc));
        c.set({{15, buffer()}, {16, 0}, {14, c.r(3) - 16}});
        markup::shorten(*this);
    }
    void display() {
        c.set(5, c.u16(c.sp() + 0x3a));
        c.set(3, manager());
        c.set(4, control());
        call.external(0x10741130, 0x102034d0);
        c.set(3, manager());
        c.set(5, c.r(26));
        c.set(4, control());
        call.external(0x10741770, 0x102034e0);
        c.set(5, c.u16(c.sp() + 0x38));
        c.set(3, manager());
        c.set(4, control());
        call.external(0x10741a80, 0x102034f0);
        c.set(3, manager());
        c.set(5, buffer());
        c.set(4, control());
        call.external(0x10741da0, 0x10203500);
        c.set(3, manager());
        c.set(5, 0x30);
        c.set(4, control());
        call.external(0x10740e10, 0x10203510);
        c.set(3, buffer());
        call.external(0x10770d20, 0x10203518);
        c.set(3, c.toc(-0x5298));
        c.set(0, c.u32(offset()));
        c.set(3, c.r(3) + c.r(0));
        c.set(0, Word(c.i8(c.r(3) + 3)));
        call.record(c.r(0));
        const bool announce = c.r(0);
        c.set(3, manager());
        c.set(5, announce ? 0x1001 : 1);
        c.set(4, control());
        call.external(0x10740620, announce ? 0x10203540 : 0x10203554);
    }
    Word index() const { return Word(std::int16_t(c.r(13))); }

public:
    explicit CommentaryCaption(EventCall& call) : call(call), c(call.cpu) {}

    // An absent text pointer ends the whole event, including its sample.
    // Look up the table again after the colour callback.
    bool render() {
        c.set(0, Word(c.i16(c.sp() + 0x206c)));
        c.set(3, c.toc(-0x5298));
        c.set(0, EventLayout::offset(std::int32_t(c.r(0))));
        c.set(15, c.r(3) + c.r(0));
        c.put32(offset(), c.r(0));
        c.set(3, c.u32(c.r(15) + 8));
        c.set(15, c.r(15) + 8);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return false;
        c.set(0, EventLayout::line(c.i16(packet() + 2)));
        c.set(3, c.r(3) + c.r(0));
        c.set(0, c.u32(c.r(3) + 0x104));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return false;
        colours();
        c.set(0, Word(c.i16(packet() + 2)));
        c.set(5, c.u8(packet() + 16));
        c.set(3, EventLayout::line(std::int32_t(c.r(0))));
        c.set(4, c.u32(c.r(15)));
        c.set(0, Word(std::int8_t(c.r(5))));
        call.record(c.r(0));
        c.set(3, c.r(4) + c.r(3));
        c.set(29, c.u32(c.r(3) + 0x104));
        CommentaryTokens<true> text(call);
        if (!markup::select_part(text)) return false;
        markup::expand(text);
        fit();
        display();
        return true;
    }

    void remove() {
        c.set(13, c.r(13) - 1);
        c.set({{3, c.r(26)}, {0, index()}, {4, c.r(15)}});
        c.put8(c.r(15) + c.r(0), c.r(16));
    }
    bool too_wide() {
        call.external(0x1076d1e0, 0x10203438);
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(14)));
        return std::int32_t(c.r(3)) > std::int32_t(c.r(14));
    }
    bool remaining() {
        c.set(0, index());
        call.record(c.r(0));
        return std::int32_t(c.r(0)) > 0;
    }
    void seek_word() { c.set({{3, buffer()}, {5, 0}}); }
    bool ends_in_space() {
        c.set(4, index());
        c.set(0, c.r(4) - 1);
        return space();
    }
    void erase() {
        c.set(13, c.r(13) - 1);
        c.set(0, index());
        c.put8(c.r(3) + c.r(0), c.r(5));
    }
    bool still_ends_in_space() {
        c.set({{0, index()}, {3, buffer() - 1}});
        return space();
    }
    bool space() {
        c.set(0, Word(c.i8(c.r(3) + c.r(0))));
        c.compare(0, std::int32_t(c.r(0)), ' ');
        return c.r(0) == ' ';
    }
    void remove_space() {
        c.set(13, c.r(13) - 1);
        c.set({{3, buffer()}, {0, index()}, {4, 0}});
        c.put8(c.r(3) + c.r(0), 0);
    }
    void ellipsis() {
        c.set({{3, buffer()}, {4, c.r(22) + 0x5a}});
        auto& s = c.s;
        call.service<0x1077dc60, try_modern_string_core, string_core_entries>(
            0x102034c0, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
    }
};
} // namespace cm::aot::match_event::native::detail
