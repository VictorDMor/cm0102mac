#pragma once
// COMP_STATS.CPP's record texts (tools/comp_stats_audit.py): what the news text (0x1045c9e0, comp_stats_news.cpp) and the screen text
// (0x1045a9d0, comp_stats_screens.cpp) share. Each tells a record block of 22 kinds as sentences that the text object (NEWS.CPP
// 0x102be040) takes: a sentence formatted with the original's format strings (the unit's pool), then a link from a name in it to
// the object it names (a club, a competition, a person, a match). The text bytes and the buffers' leftovers are what the news item
// keeps, so every sentence is built through the same calls as the original, in the original's frame at its offsets, with the
// non-volatile registers it holds at each call (the callees save them). Each call is `bl(address of the original's bl, routine)`.
// The derived class names the registers the original holds (`hold()`), which differ between the two routines.
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"
#include <initializer_list>

namespace cm::aot::comp_stats::text {
using guest::Cpu;
using guest::Frame;
using u32 = std::uint32_t;

namespace fn {
constexpr u32 text_reset = 0x1074c570, text_append = 0x1074b830, text_link = 0x1074bab0;  // the text object (a sentence at a time)
constexpr u32 format = 0x10727890, plain_format = 0x1077b720, copy_name = 0x1077dbf0;
constexpr u32 competition_name = 0x10476f40, competition_count = 0x10476ec0;
constexpr u32 person_name = 0x100cb590, person_known = 0x100cbde0, date_text = 0x10717270, date_range = 0x100cd7c0;
constexpr u32 match_known = 0x1029eb20;
}
// What 0x1074bab0 links a name to: the kind of object (0x7d5 a club, 0x7d0 a competition, 0x7d7 a person, 0x7d3 a match).
constexpr u32 link_club = 0x7d5, link_competition = 0x7d0, link_person = 0x7d7, link_match = 0x7d3;
constexpr std::int32_t cell_match = -0x7b4c, cell_competitions = -0x7bbc, cell_persons = -0x7be0;
constexpr u32 competition_record_size = 0x6c;
constexpr u32 club_flag = 0x23b, club_name = 0x221;
constexpr u32 name_size = 0xc8;

// A byte as `extsb` makes it of a register.
inline u32 ext(std::uint8_t byte) { return u32(std::int32_t(std::int8_t(byte))); }

// The helpers of a teller, which holds a record block (the fields of the 22 kinds, by their offset in it) at `block` and the text
// object `text`; `sentence` is the frame offset of the formatted sentence. `Derived::hold()` sets the registers held at a call.
template <class Derived>
class Teller {
public:
    Teller(Cpu& cpu, const Frame& frame, u32 stats_object, u32 text_object, u32 block_at, u32 sentence_offset)
        : c(cpu), f(frame), stats(stats_object), text(text_object), block(block_at), sentence(sentence_offset) {}

    void bl(u32 at, u32 target) {
        static_cast<Derived&>(*this).hold();
        c.call(target, at + 4);
    }
    u32 local(u32 offset) const { return f.at(std::int32_t(offset)); }
    // The record block's fields, by their offset in it.
    u32 u8(u32 offset) const { return c.u8(block + offset); }
    std::int32_t s8(u32 offset) const { return std::int8_t(u8(offset)); }
    std::int32_t s16(u32 offset) const { return c.i16(block + offset); }
    u32 u16(u32 offset) const { return c.u16(block + offset); }
    std::int32_t word(u32 offset) const { return c.i32(block + offset); }
    u32 date(u32 offset) const { return block + offset; }
    // The record of a club (index), a competition and a person in the game's tables.
    u32 club(u32 index) const { return c.u32(c.toc(toc::clubs)) + index * club_record_size; }
    u32 competition(u32 index) const { return c.u32(c.toc(cell_competitions)) + index * competition_record_size; }
    u32 person(u32 index) const { return c.u32(c.toc(cell_persons)) + index * person_record_size; }
    u32 flag_of(u32 index) const { return c.u8(club(index) + club_flag); }
    // The stack words the formatter reads past r10.
    void argument(u32 slot, u32 value) { c.put32(local(0x38 + 4 * slot), value); }

    // A club's name copied into the buffer at frame offset `buffer`.
    void copy_club_name(u32 at, u32 buffer, u32 index) {
        c.set({{3, local(buffer)}, {4, club(index) + club_name}});
        bl(at, fn::copy_name);
    }
    // The sentence: 0x10727890 with the format at pool+`format`; r5.. from `registers`.
    void format(u32 at, u32 format_pool, std::initializer_list<u32> registers) { say(at, fn::format, format_pool, registers); }
    // The same through the plain formatter 0x1077b720.
    void say(u32 at, u32 routine, u32 format_pool, std::initializer_list<u32> registers) {
        c.set({{3, local(sentence)}, {4, detail::pool(c) + format_pool}});
        unsigned n = 5;
        for (const auto value : registers) c.set(n++, value);
        bl(at, routine);
    }

    // The sentence into the text, and a link from a name to its object.
    void append(u32 at) {
        c.set({{3, text}, {4, local(sentence)}});
        bl(at, fn::text_append);
    }
    void link(u32 at, u32 buffer, u32 kind, u32 object) {
        c.set({{3, text}, {4, local(buffer)}, {5, kind}, {6, object}});
        bl(at, fn::text_link);
    }
    // A person's name (three words and the person's index) into `buffer`; `mode` is r8 (1, or 2 for the two clubs' kinds).
    void person_name(u32 at, u32 first, u32 buffer, u32 index_at, u32 mode = 1) {
        c.set({{3, u32(word(first))}, {4, u32(word(first + 4))}, {5, u32(word(first + 8))}, {6, local(buffer)}, {7, name_size},
               {8, mode}, {9, u32(word(index_at))}});
        bl(at, fn::person_name);
    }
    // The link to the person, when the person is known (0x100cbde0 with the name's three words and a date).
    void link_person_known(u32 call_at, u32 link_at, u32 first, u32 index_at, u32 date_at, u32 buffer) {
        const auto index = u32(word(index_at));
        c.set({{3, person(index)}, {4, u32(word(first))}, {5, u32(word(first + 4))}, {6, u32(word(first + 8))}, {7, date(date_at)}});
        bl(call_at, fn::person_known);
        c.compare(0, std::int8_t(c.r(3)), 0);  // extsb.
        if (std::int8_t(c.r(3)) != 0) link(link_at, buffer, link_person, person(index));
    }

    Cpu& c;
    const Frame& f;
    u32 stats, text, block, sentence;
};
}
