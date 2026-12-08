// COMP_STATS.CPP block 4a, the text of a record's news item (0x1045c9e0, tools/comp_stats_audit.py): NEWS 0x102be040 asks for it to
// show a news item that 0x10461800 (fill_record_news) wrote for a broken record. The item is read back into a record block of the
// frame (read_record_news), and each of the 22 kinds is told as sentences that the text object takes: a sentence formatted with
// the original's format strings (the unit's pool), then a link from a name in it to the object it names (a club, a competition,
// a person, a match). The text bytes and the buffers' leftovers are what the news item keeps, so every sentence is built through
// the same calls as the original (the formatter, the name routines of the club, competition and person records, the date text),
// in the original's frame at its offsets and with the non-volatile registers it holds at each call (the callees save them).
//
// The frame is 0x2ee0 bytes: the outgoing arguments (the formatter's ninth argument on, from +0x38), the record block (+0x2bf0),
// the formatted sentence (+0x2808) and a buffer for each name; a kind uses its own buffers. Registers: r21 the news item, r22 the
// buffer cell (the club's flag byte in the kinds that take one into it), r23 the object (a second flag byte in kinds 6 and 7),
// r24 the flag cell, r25 the cell of 0x1029eb20's first argument, r26 the competitions' cell, r27 the persons' cell (the second
// club's flag in kinds 9 and 10), r28 the record block, r29 the pool, r30 the clubs' cell, r31 the text. Each call below is
// `bl(address of the original's bl, routine)`; tools in .local/rewrites/comp_stats/work/4a check each pair against the listing.
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"
#include "comp_util.hpp"
#include <initializer_list>

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;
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
constexpr u32 record_at = 0x2bf0, sentence_at = 0x2808, kind_at = 0x50, competition_at = 0x54;
constexpr u32 competition_record_size = 0x6c;
constexpr u32 club_flag = 0x23b, club_name = 0x221;
constexpr u32 name_size = 0xc8;

// A byte as `extsb` makes it of a register.
u32 ext(std::uint8_t byte) { return u32(std::int32_t(std::int8_t(byte))); }

class News {
public:
    News(Cpu& cpu, const Frame& frame, u32 stats, u32 item, u32 text) : c(cpu), f(frame), stats(stats), item(item), text(text) {
        r22 = buffer(c);
        r23 = stats;
        r24 = flag(c);
        r25 = c.toc(cell_match);
        r27 = c.toc(cell_persons);
    }
    // The registers the original holds at every call.
    void hold() {
        c.set({{21, item}, {22, r22}, {23, r23}, {24, r24}, {25, r25}, {26, c.toc(cell_competitions)}, {27, r27},
               {28, f.at(record_at)}, {29, pool(c)}, {30, c.toc(toc::clubs)}, {31, text}});
    }
    void bl(u32 at, u32 target) {
        hold();
        c.call(target, at + 4);
    }
    u32 local(u32 offset) const { return f.at(std::int32_t(offset)); }
    // The record block's fields, by their offset in it (the frame's +0x2bf0).
    u32 u8(u32 offset) const { return c.u8(local(record_at + offset)); }
    std::int32_t s8(u32 offset) const { return std::int8_t(u8(offset)); }
    std::int32_t s16(u32 offset) const { return c.i16(local(record_at + offset)); }
    u32 u16(u32 offset) const { return c.u16(local(record_at + offset)); }
    std::int32_t word(u32 offset) const { return c.i32(local(record_at + offset)); }
    u32 date(u32 offset) const { return local(record_at + offset); }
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
    void format(u32 at, u32 format, std::initializer_list<u32> registers) {
        c.set({{3, local(sentence_at)}, {4, pool(c) + format}});
        unsigned n = 5;
        for (const auto value : registers) c.set(n++, value);
        bl(at, fn::format);
    }

    // The sentence into the text, and a link from a name to its object.
    void append(u32 at) {
        c.set({{3, text}, {4, local(sentence_at)}});
        bl(at, fn::text_append);
    }
    void link(u32 at, u32 buffer, u32 kind, u32 object) {
        c.set({{3, text}, {4, local(buffer)}, {5, kind}, {6, object}});
        bl(at, fn::text_link);
    }
    // The competition's name of two halfwords at `at_record` into `buffer`; the number it counts (0x10476ec0) comes back.
    u32 competition_name(u32 name_call, u32 count_call, u32 at_record, u32 buffer, u32 count_flag) {
        const auto first = s16(at_record), second = s16(at_record + 2);
        c.set({{3, u32(first)}, {4, u32(second)}, {5, local(buffer)}, {6, name_size}, {7, 0}});
        bl(name_call, fn::competition_name);
        c.set({{3, 0}, {4, u32(first)}, {5, u32(second)}, {6, count_flag}});
        bl(count_call, fn::competition_count);
        return c.r(3);
    }
    // A person's name (three words and the person's index) into `buffer`.
    void person_name(u32 at, u32 first, u32 buffer, u32 index_at) {
        c.set({{3, u32(word(first))}, {4, u32(word(first + 4))}, {5, u32(word(first + 8))}, {6, local(buffer)}, {7, name_size},
               {8, 1}, {9, u32(word(index_at))}});
        bl(at, fn::person_name);
    }
    // The link to the person, when the person is known (0x100cbde0 with the name's three words and a date).
    void link_person_known(u32 call_at, u32 link_at, u32 first, u32 index_at, u32 date_at, u32 buffer) {
        const auto index = u32(word(index_at));
        c.set({{3, person(index)}, {4, u32(word(first))}, {5, u32(word(first + 4))}, {6, u32(word(first + 8))}, {7, date(date_at)}});
        bl(call_at, fn::person_known);
        if (std::int8_t(c.r(3)) != 0) link(link_at, buffer, link_person, person(index));
    }
    // The sentence of a kind 1..22 (0 and above 22: false, nothing told).
    bool tell(std::int8_t kind);

    Cpu& c;
    const Frame& f;
    u32 stats, item, text;
    u32 r22 = 0, r23 = 0, r24 = 0, r25 = 0, r27 = 0;

private:
    void kind1();
    void club_halfword(u32 value, u32 club_field, u32 buffer, u32 format_pool, const u32 (&sites)[4]);
    void kind5();
    void kind6_or_7(bool seven);
    void kind8();
    void kind9();
    void kind10();
    void dated_club(u32 value, u32 club_field, u32 first_date, u32 second_date, u32 club_buffer, u32 first_buffer, u32 second_buffer,
                    u32 format_pool, const u32 (&sites)[6]);
    void kind15();
    void kind16();
    void kind17();
    void kind18();
    void kind19();
    void kind20();
    void kind21_or_22(bool twenty_two);
};

// Kind 1: a club's count (a byte).
void News::kind1() {
    if (s8(0x0) <= -1) return;
    const auto at_club = u32(word(0x4));
    copy_club_name(0x1045cc20, 0x2740, at_club);
    r22 = flag_of(at_club);
    hold();
    c.link(0x1045cc48);
    const auto active = comp_util::competition_is_active(c, std::int32_t(competition_id(c, c.u32(stats + stats::competition))));
    format(active ? 0x1045cc6c : 0x1045cc90, active ? 0x1298 : 0x12cd, {ext(r22), ext(r22), local(0x2740), ext(u8(0x0))});
    append(0x1045cc9c);
    link(0x1045ccbc, 0x2740, link_club, club(at_club));
}

// Kinds 2, 3 and 4: a club's halfword value (the copy, the sentence, the text and the link at `sites`).
void News::club_halfword(u32 value, u32 club_field, u32 buffer, u32 format_pool, const u32 (&sites)[4]) {
    if (s16(value) <= -1) return;
    const auto at_club = u32(word(club_field));
    copy_club_name(sites[0], buffer, at_club);
    format(sites[1], format_pool, {ext(flag_of(at_club)), ext(flag_of(at_club)), u32(s16(value)), local(buffer)});
    append(sites[2]);
    link(sites[3], buffer, link_club, club(at_club));
}

// Kind 5: a club's two bytes.
void News::kind5() {
    if (s8(0x2c) <= -1) return;
    const auto at_club = u32(word(0x30));
    copy_club_name(0x1045ce94, 0x2420, at_club);
    format(0x1045ced0, 0x13ce, {ext(flag_of(at_club)), ext(flag_of(at_club)), local(0x2420), ext(u8(0x2c)), ext(u8(0x2d))});
    append(0x1045cedc);
    link(0x1045cefc, 0x2420, link_club, club(at_club));
}

// Kinds 6 and 7: two clubs, a competition's name with its number, and a value. Both clubs' flags go into r22 and r23.
void News::kind6_or_7(bool seven) {
    struct Sites {
        u32 value, comp_index, halfwords, first_club, second_club, first_buffer, second_buffer, name_buffer;
        u32 copy_a, copy_b, name_call, count_call, named, unnamed, append_call, link_a, link_b, link_c;
        u32 format_named, format_unnamed;
    };
    constexpr Sites six{0x38, 0x44, 0x48, 0x50, 0x54, 0x2358, 0x2290, 0x21c8, 0x1045cf2c, 0x1045cf58, 0x1045cf84, 0x1045cf98,
                        0x1045cfe4, 0x1045d014, 0x1045d020, 0x1045d040, 0x1045d060, 0x1045d08c, 0x1430, 0x14c3};
    constexpr Sites sev{0x60, 0x6c, 0x70, 0x78, 0x7c, 0x2100, 0x2038, 0x1f70, 0x1045d0bc, 0x1045d0e8, 0x1045d114, 0x1045d128,
                        0x1045d174, 0x1045d1a4, 0x1045d1b0, 0x1045d1d0, 0x1045d1f0, 0x1045d21c, 0x1538, 0x15ca};
    const auto& s = seven ? sev : six;
    if (word(s.value) <= -1) return;
    const auto first = u32(word(s.first_club)), second = u32(word(s.second_club));
    copy_club_name(s.copy_a, s.first_buffer, first);
    r22 = flag_of(first);
    copy_club_name(s.copy_b, s.second_buffer, second);
    r23 = flag_of(second);
    const auto count = competition_name(s.name_call, s.count_call, s.halfwords, s.name_buffer, 1);
    const bool named = std::int8_t(c.u8(local(s.name_buffer))) != 0;
    if (named) {
        argument(0, local(s.first_buffer));
        argument(1, local(s.second_buffer));
        argument(2, local(s.name_buffer));
        format(s.named, s.format_named, {ext(r22), ext(r22), ext(r23), ext(r23), ext(count), u32(word(s.value))});
    } else {
        argument(0, local(s.second_buffer));
        format(s.unnamed, s.format_unnamed, {ext(r22), ext(r22), ext(r23), ext(r23), u32(word(s.value)), local(s.first_buffer)});
    }
    append(s.append_call);
    link(s.link_a, s.first_buffer, link_club, club(first));
    link(s.link_b, s.second_buffer, link_club, club(second));
    if (named) link(s.link_c, s.name_buffer, link_competition, competition(u32(word(s.comp_index))));
}

// Kind 8: a club's word value.
void News::kind8() {
    if (word(0x88) <= -1) return;
    const auto at_club = u32(word(0x8c));
    copy_club_name(0x1045d24c, 0x1ea8, at_club);
    format(0x1045d27c, 0x163e, {ext(flag_of(at_club)), ext(flag_of(at_club)), local(0x1ea8), u32(word(0x88))});
    append(0x1045d288);
    link(0x1045d2a8, 0x1ea8, link_club, club(at_club));
}

// Kind 9: a match: two clubs, a score, the competition it belongs to and (when the match is known) a link to it.
void News::kind9() {
    if (word(0x9c) <= -1) return;
    c.set({{3, local(0x8c)}, {4, pool(c) + 0xabf}, {5, ext(u8(0xb0))}, {6, ext(u8(0xb1))}});
    bl(0x1045d2d8, fn::plain_format);
    const auto first = u32(word(0xa8)), second = u32(word(0xac));
    copy_club_name(0x1045d2f4, 0x1de0, first);
    r24 = flag_of(first);
    copy_club_name(0x1045d320, 0x1d18, second);
    r27 = flag_of(second);
    const auto count = competition_name(0x1045d34c, 0x1045d360, 0xa0, 0x1c50, 0);
    const auto mode = s8(0xa4);
    const bool named = std::int8_t(c.u8(local(0x1c50))) != 0;
    if (named) {
        argument(0, local(0x8c));
        argument(1, local(0x1d18));
        argument(2, local(0x1c50));
        format(mode == 1 ? 0x1045d3bc : mode == 2 ? 0x1045d404 : 0x1045d444, mode == 1 ? 0x1696 : mode == 2 ? 0x1718 : 0x1797,
               {ext(r24), ext(r24), ext(r27), ext(r27), ext(count), local(0x1de0)});
    } else {
        argument(0, local(0x1d18));
        format(mode == 1 ? 0x1045d484 : mode == 2 ? 0x1045d4bc : 0x1045d4ec, mode == 1 ? 0x1816 : mode == 2 ? 0x1873 : 0x18cd,
               {ext(r24), ext(r24), ext(r27), ext(r27), local(0x1de0), local(0x8c)});
    }
    append(0x1045d4f8);
    link(0x1045d518, 0x1de0, link_club, club(first));
    link(0x1045d538, 0x1d18, link_club, club(second));
    if (named) link(0x1045d564, 0x1c50, link_competition, competition(u32(word(0x9c))));
    c.set({{3, c.u32(r25)}, {4, u32(word(0xb4))}, {5, u32(word(0xa8))}, {6, u32(word(0xac))}, {7, u16(0x94)}, {8, u16(0x96)}});
    bl(0x1045d584, fn::match_known);
    if (std::int8_t(c.r(3)) != 0) link(0x1045d5a0, 0x8c, link_match, u32(word(0xb4)));
}

// Kind 10: the same with two scores, the higher first, and the clubs in the order of the score.
void News::kind10() {
    if (word(0xc0) <= -1) return;
    const auto first_score = s8(0xd4), second_score = s8(0xd5);
    c.set({{3, local(0x80)}, {4, pool(c) + 0xabf}});
    if (first_score < second_score) {
        c.set({{5, u32(second_score)}, {6, u32(first_score)}});
        bl(0x1045d5dc, fn::plain_format);
    } else {
        c.set({{5, u32(first_score)}, {6, u32(second_score)}});
        bl(0x1045d5f4, fn::plain_format);
    }
    const auto first = u32(word(0xcc)), second = u32(word(0xd0));
    copy_club_name(0x1045d610, 0x1b88, first);
    r24 = flag_of(first);
    copy_club_name(0x1045d63c, 0x1ac0, second);
    r27 = flag_of(second);
    const auto count = competition_name(0x1045d668, 0x1045d67c, 0xc4, 0x19f8, 0);
    const bool named = std::int8_t(c.u8(local(0x19f8))) != 0;
    const auto say = [&](u32 at, u32 format_pool, u32 ninth, u32 tenth) {
        format(at, format_pool, {ext(r24), ext(r24), ext(r27), ext(r27), ninth, tenth});
    };
    if (named) {
        argument(0, local(0x80));
        argument(2, local(0x19f8));
        if (first_score > second_score) {
            argument(1, local(0x1ac0));
            say(0x1045d6e0, 0x1927, ext(count), local(0x1b88));
        } else if (first_score < second_score) {
            argument(1, local(0x1b88));
            say(0x1045d724, 0x1927, ext(count), local(0x1ac0));
        } else {
            argument(1, local(0x1ac0));
            say(0x1045d764, 0x19b4, ext(count), local(0x1b88));
        }
    } else if (first_score > second_score) {
        argument(0, local(0x1ac0));
        say(0x1045d7ac, 0x1a3f, local(0x1b88), local(0x80));
    } else if (first_score < second_score) {
        argument(0, local(0x1b88));
        say(0x1045d7e0, 0x1a3f, local(0x1ac0), local(0x80));
    } else {
        argument(0, local(0x1ac0));
        say(0x1045d810, 0x1aa7, local(0x1b88), local(0x80));
    }
    append(0x1045d81c);
    link(0x1045d83c, 0x1b88, link_club, club(first));
    link(0x1045d85c, 0x1ac0, link_club, club(second));
    if (named) link(0x1045d888, 0x19f8, link_competition, competition(u32(word(0xc0))));
    c.set({{3, c.u32(r25)}, {4, u32(word(0xd8))}, {5, u32(word(0xcc))}, {6, u32(word(0xd0))}, {7, u16(0xb8)}, {8, u16(0xba)}});
    bl(0x1045d8a8, fn::match_known);
    if (std::int8_t(c.r(3)) != 0) link(0x1045d8c4, 0x80, link_match, u32(word(0xd8)));
}

// Kinds 11 to 14: a club's count above 1 (a word) and one or two dates.
void News::dated_club(u32 value, u32 club_field, u32 first_date, u32 second_date, u32 club_buffer, u32 first_buffer, u32 second_buffer,
                      u32 format_pool, const u32 (&sites)[6]) {
    const auto count = word(value);
    if (count <= 1) return;
    const auto at_club = u32(word(club_field));
    copy_club_name(sites[0], club_buffer, at_club);
    r22 = flag_of(at_club);
    const auto text_of = [&](u32 call, u32 date_offset, u32 buffer) {
        c.set({{3, date(date_offset)}, {4, local(buffer)}, {5, name_size}, {6, 0xff}});
        bl(call, fn::date_text);
    };
    text_of(sites[1], first_date, first_buffer);
    if (second_date != 0) {
        text_of(sites[2], second_date, second_buffer);
        argument(0, local(first_buffer));
        argument(1, local(second_buffer));
        format(sites[3], format_pool, {ext(r22), ext(r22), 0x64, 0x64, local(club_buffer), u32(count)});
    } else {
        format(sites[3], format_pool, {ext(r22), ext(r22), 0x64, local(club_buffer), u32(count), local(first_buffer)});
    }
    append(sites[4]);
    link(sites[5], club_buffer, link_club, club(at_club));
}

// Kind 15: a person of a club.
void News::kind15() {
    if (s8(0x13c) <= -1) return;
    person_name(0x1045dc04, 0x140, 0x1160, 0x14c);
    const auto at_club = u32(word(0x158));
    copy_club_name(0x1045dc20, 0x1098, at_club);
    format(0x1045dc5c, 0x1ce5, {ext(flag_of(at_club)), ext(flag_of(at_club)), 0x64, ext(u8(0x13c)), local(0x1098), local(0x1160)});
    append(0x1045dc68);
    link(0x1045dc88, 0x1098, link_club, club(at_club));
    link_person_known(0x1045dcac, 0x1045dcd4, 0x140, 0x14c, 0x150, 0x1160);
}

// Kind 16: a person, two clubs and a competition.
void News::kind16() {
    if (s8(0x160) <= -1) return;
    person_name(0x1045dd0c, 0x164, 0xfd0, 0x170);
    const auto first = u32(word(0x190)), second = u32(word(0x194));
    copy_club_name(0x1045dd28, 0xf08, first);
    r24 = flag_of(first);
    copy_club_name(0x1045dd54, 0xe40, second);
    r25 = flag_of(second);
    const auto count = competition_name(0x1045dd80, 0x1045dd94, 0x188, 0xd78, 0);
    const auto mode = s8(0x18c);
    const bool named = std::int8_t(c.u8(local(0xd78))) != 0;
    if (named) {
        argument(0, ext(u8(0x160)));
        argument(1, local(0xfd0));
        argument(2, local(0xf08));
        argument(3, local(0xe40));
        argument(4, local(0xd78));
        format(mode == 1 ? 0x1045de04 : mode == 2 ? 0x1045de60 : 0x1045deb4, mode == 1 ? 0x1d3d : mode == 2 ? 0x1de3 : 0x1e86,
               {0x64, ext(r24), ext(r24), ext(r25), ext(r25), ext(count)});
    } else {
        argument(0, local(0xfd0));
        argument(1, local(0xf08));
        argument(2, local(0xe40));
        format(mode == 1 ? 0x1045df08 : mode == 2 ? 0x1045df54 : 0x1045df98, mode == 1 ? 0x1f29 : mode == 2 ? 0x1faa : 0x2028,
               {0x64, ext(r24), ext(r24), ext(r25), ext(r25), ext(u8(0x160))});
    }
    append(0x1045dfa4);
    link(0x1045dfc4, 0xf08, link_club, club(first));
    link(0x1045dfe4, 0xe40, link_club, club(second));
    if (named) link(0x1045e010, 0xd78, link_competition, competition(u32(word(0x184))));
    link_person_known(0x1045e034, 0x1045e05c, 0x164, 0x170, 0x174, 0xfd0);
}

// Kind 17: a person of a club with a count (a byte).
void News::kind17() {
    if (s8(0x1a0) <= -1) return;
    person_name(0x1045e094, 0x1a4, 0xcb0, 0x1b0);
    const auto at_club = u32(word(0x1bc));
    copy_club_name(0x1045e0b0, 0xbe8, at_club);
    format(0x1045e0ec, 0x20a6, {ext(flag_of(at_club)), ext(flag_of(at_club)), 0x64, ext(u8(0x1a0)), local(0xbe8), local(0xcb0)});
    append(0x1045e0f8);
    link(0x1045e118, 0xbe8, link_club, club(at_club));
    link_person_known(0x1045e13c, 0x1045e164, 0x1a4, 0x1b0, 0x1b4, 0xcb0);
}

// Kind 18: the same with a fraction (a single, passed to the formatter as a double in r8 and r9).
void News::kind18() {
    const auto fraction = c.f32(local(record_at + 0x1c4));
    if (!(double(fraction) > -1.0)) return;
    person_name(0x1045e1a0, 0x1c8, 0xb20, 0x1d4);
    const auto at_club = u32(word(0x1e4));
    copy_club_name(0x1045e1bc, 0xa58, at_club);
    argument(0, local(0xb20));
    argument(1, ext(u8(0x1e0)));
    c.put_f64(local(0x2c), double(fraction));
    format(0x1045e210, 0x2100, {ext(flag_of(at_club)), ext(flag_of(at_club)), 0x64, c.u32(local(0x2c)), c.u32(local(0x30)), local(0xa58)});
    append(0x1045e21c);
    link(0x1045e23c, 0xa58, link_club, club(at_club));
    link_person_known(0x1045e260, 0x1045e288, 0x1c8, 0x1d4, 0x1d8, 0xb20);
}

// Kind 19: a person of a club with a count (a byte).
void News::kind19() {
    if (s8(0x1ec) <= -1) return;
    person_name(0x1045e2c0, 0x1f0, 0x990, 0x1fc);
    const auto at_club = u32(word(0x208));
    copy_club_name(0x1045e2dc, 0x8c8, at_club);
    format(0x1045e314, 0x218d, {ext(flag_of(at_club)), ext(flag_of(at_club)), ext(u8(0x1ec)), local(0x8c8), local(0x990)});
    append(0x1045e320);
    link(0x1045e340, 0x8c8, link_club, club(at_club));
    link_person_known(0x1045e364, 0x1045e38c, 0x1f0, 0x1fc, 0x200, 0x990);
}

// Kind 20: the same with two bytes.
void News::kind20() {
    if (s8(0x210) <= -1) return;
    person_name(0x1045e3c4, 0x214, 0x800, 0x220);
    const auto at_club = u32(word(0x22c));
    copy_club_name(0x1045e3e0, 0x738, at_club);
    format(0x1045e420, 0x21fe, {ext(flag_of(at_club)), ext(flag_of(at_club)), ext(u8(0x210)), ext(u8(0x211)), local(0x738), local(0x800)});
    append(0x1045e42c);
    link(0x1045e44c, 0x738, link_club, club(at_club));
    link_person_known(0x1045e470, 0x1045e498, 0x214, 0x220, 0x224, 0x800);
}

// Kinds 21 and 22: a person's move between two clubs, with the dates of the contract (0x100cd7c0) and the competition.
void News::kind21_or_22(bool twenty_two) {
    struct Sites {
        u32 value, names, index, person_date, range_to, range_from, range_buffer, club_a, club_b, halfwords, mode;
        u32 person_buffer, buffer_a, buffer_b, name_buffer;
        u32 person_call, range_call, copy_a, copy_b, name_call, count_call, named[3], unnamed[3], append_call, link_a, link_b, link_c,
            known_call, link_d;
    };
    constexpr Sites s21{0x25c, 0x23c, 0x248, 0x24c, 0x254, 0x234, 0x68, 0x268, 0x26c, 0x260, 0x264, 0x670, 0x5a8, 0x4e0, 0x418,
                        0x1045e4cc, 0x1045e4e0, 0x1045e4fc, 0x1045e528, 0x1045e554, 0x1045e568, {0x1045e5d4, 0x1045e62c, 0x1045e67c},
                        {0x1045e6cc, 0x1045e714, 0x1045e754}, 0x1045e760, 0x1045e780, 0x1045e7a0, 0x1045e7cc, 0x1045e7f0, 0x1045e818};
    constexpr Sites s22{0x2a0, 0x280, 0x28c, 0x290, 0x298, 0x278, 0x60, 0x2ac, 0x2b0, 0x2a4, 0x2a8, 0x350, 0x288, 0x1c0, 0xf8,
                        0x1045e84c, 0x1045e860, 0x1045e87c, 0x1045e8a8, 0x1045e8d4, 0x1045e8e8, {0x1045e954, 0x1045e9ac, 0x1045e9fc},
                        {0x1045ea4c, 0x1045ea94, 0x1045ead4}, 0x1045eae0, 0x1045eb00, 0x1045eb20, 0x1045eb4c, 0x1045eb70, 0x1045eb98};
    const auto& s = twenty_two ? s22 : s21;
    if (word(s.value) <= -1) return;
    person_name(s.person_call, s.names, s.person_buffer, s.index);
    c.set({{3, date(s.range_to)}, {4, date(s.range_from)}, {5, local(s.range_buffer)}, {6, 5}});
    bl(s.range_call, fn::date_range);
    const auto first = u32(word(s.club_a)), second = u32(word(s.club_b));
    copy_club_name(s.copy_a, s.buffer_a, first);
    r24 = flag_of(first);
    copy_club_name(s.copy_b, s.buffer_b, second);
    r25 = flag_of(second);
    const auto count = competition_name(s.name_call, s.count_call, s.halfwords, s.name_buffer, 0);
    const auto mode = s8(s.mode);
    const auto which = mode == 1 ? 0 : mode == 2 ? 1 : 2;
    const bool named = std::int8_t(c.u8(local(s.name_buffer))) != 0;
    constexpr u32 formats_named[] = {0x2283, 0x232d, 0x23d4}, formats_unnamed[] = {0x247b, 0x2500, 0x2582};
    if (named) {
        argument(0, local(s.person_buffer));
        argument(1, local(s.range_buffer));
        argument(2, local(s.buffer_a));
        argument(3, local(s.buffer_b));
        argument(4, local(s.name_buffer));
        format(s.named[which], formats_named[which], {0x64, ext(r24), ext(r24), ext(r25), ext(r25), ext(count)});
    } else {
        argument(0, local(s.range_buffer));
        argument(1, local(s.buffer_a));
        argument(2, local(s.buffer_b));
        format(s.unnamed[which], formats_unnamed[which], {0x64, ext(r24), ext(r24), ext(r25), ext(r25), local(s.person_buffer)});
    }
    append(s.append_call);
    link(s.link_a, s.buffer_a, link_club, club(first));
    link(s.link_b, s.buffer_b, link_club, club(second));
    if (named) link(s.link_c, s.name_buffer, link_competition, competition(u32(word(s.value))));
    link_person_known(s.known_call, s.link_d, s.names, s.index, s.person_date, s.person_buffer);
}

bool News::tell(std::int8_t kind) {
    switch (kind) {
    case 1: kind1(); break;
    case 2: club_halfword(0x8, 0xc, 0x2678, 0x1304, {0x1045ccec, 0x1045cd1c, 0x1045cd28, 0x1045cd48}); break;
    case 3: club_halfword(0x14, 0x18, 0x25b0, 0x1348, {0x1045cd78, 0x1045cda8, 0x1045cdb4, 0x1045cdd4}); break;
    case 4: club_halfword(0x20, 0x24, 0x24e8, 0x138a, {0x1045ce04, 0x1045ce34, 0x1045ce40, 0x1045ce60}); break;
    case 5: kind5(); break;
    case 6: kind6_or_7(false); break;
    case 7: kind6_or_7(true); break;
    case 8: kind8(); break;
    case 9: kind9(); break;
    case 10: kind10(); break;
    case 11: dated_club(0xdc, 0xf0, 0xe0, 0xe8, 0x1930, 0x1868, 0x17a0, 0x1b0d, {0x1045d8fc, 0x1045d924, 0x1045d938, 0x1045d96c, 0x1045d978, 0x1045d998}); break;
    case 12: dated_club(0xf4, 0x108, 0xf8, 0x100, 0x16d8, 0x1610, 0x1548, 0x1b8d, {0x1045d9d0, 0x1045d9f8, 0x1045da0c, 0x1045da40, 0x1045da4c, 0x1045da6c}); break;
    case 13: dated_club(0x10c, 0x120, 0x110, 0, 0x1480, 0x13b8, 0, 0x1c0f, {0x1045daa4, 0x1045dacc, 0, 0x1045daf0, 0x1045dafc, 0x1045db1c}); break;
    case 14: dated_club(0x124, 0x138, 0x128, 0, 0x12f0, 0x1228, 0, 0x1c76, {0x1045db54, 0x1045db7c, 0, 0x1045dba0, 0x1045dbac, 0x1045dbcc}); break;
    case 15: kind15(); break;
    case 16: kind16(); break;
    case 17: kind17(); break;
    case 18: kind18(); break;
    case 19: kind19(); break;
    case 20: kind20(); break;
    case 21: kind21_or_22(false); break;
    case 22: kind21_or_22(true); break;
    default: return false;
    }
    return true;
}
}

std::uint32_t news_text(Cpu& c, std::uint32_t stats, std::uint32_t item, std::uint32_t text) {
    Frame frame(c, 0x1045c9e0, 0x2ee0, {.first_gpr = 21});
    News news(c, frame, stats, item, text);
    // The 25 dates of the record block start as the default date (the leaf 0x10715880).
    for (const auto offset : record_date_offsets) put_default_date(c, frame.at(std::int32_t(record_at + offset)));
    news.hold();
    if (text == 0) {
        assertion(c, frame, 0x1045cb08, 0xd8, 0x78, 0x1383, {});
        return 0;
    }
    c.set(3, text);
    news.bl(0x1045cb50, fn::text_reset);
    c.set({{3, text}, {4, pool(c) + 0x5d9}});
    news.bl(0x1045cb5c, fn::text_append);
    if (item == 0) {
        assertion(c, frame, 0x1045cb7c, 0xb8, 0x70, 0x138f, {});
        return 0;
    }
    c.link(0x1045cbd4);
    read_record_news(c, item, frame.at(std::int32_t(competition_at)), frame.at(std::int32_t(record_at)), frame.at(std::int32_t(kind_at)));
    const auto kind = std::int8_t(c.u8(frame.at(std::int32_t(kind_at))));
    // kind 0 and kinds outside 1..22 (the byte compared unsigned against 0x16) are the original's last assertion.
    if (kind == 0 || std::uint8_t(kind) > 22) {
        assertion(c, frame, 0x1045ebb8, 0x98, 0x58, 0x16fe, {});
        return 0;
    }
    news.tell(kind);
    return 1;
}
}
