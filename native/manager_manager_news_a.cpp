// MANAGER_MANAGER.CPP news_a block (manager_manager_news_a.hpp): the texts of messages 6003, 5008, 6005, 6008,
// 6006 and 6007 (message 6000, 0x101b3c90, is in manager_manager_news_a_6000.cpp).
//
// Each keeps the frame size of the original (the callees below see the same stack pointer) and, at each call, the
// registers the original holds in its saved range and sets for the callee: 0x1074bab0's link row copies the stale
// register save area of the callees below it, and the formatter spills r3-r10. Locals the original keeps in
// registers are native here; the registers are set where the original assigns them.
#include "manager_manager_news_a.hpp"
#include "manager_manager_news_a_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace news_a;

// ---- 0x101abf90: message 6003 ----
void news_text_6003(Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out) {
    guest::Frame frame(c, 0x101abf90, 0x13e0, {.first_gpr = 27});
    constexpr std::uint32_t buffer_at = 0x38;
    Text n(c, message, out);
    c.set({{27, message}, {28, n.clubs_cell}, {29, n.pool}, {31, out}});
    const bool full = std::int8_t(flag) != 0;
    const auto buffer = frame.at(buffer_at);
    const auto id = n.field(full ? 0x101ac068 : 0x101abfc0, 0);
    c.set(30, id);
    const bool second = std::int8_t(n.field(full ? 0x101ac078 : 0x101abfd0, 1)) != 0;
    const auto club = n.club_at(id);
    const auto standing = sext8(c.u8(club + club::name_class));
    const std::uint32_t offsets[2][2] = {{0x1346f, 0x1342f}, {0x13545, 0x134b3}};
    const std::uint32_t calls[2][2] = {{0x101ac03c, 0x101ac008}, {0x101ac0e4, 0x101ac0b0}};
    n.say_into(buffer, calls[full][second], offsets[full][second],
               {{5, standing}, {6, standing}, {7, club + club::name}});
    n.name_to_object(full ? 0x101ac100 : 0x101ac058, club + club::name, tag_club, club);
    c.set({{3, out}, {4, buffer}});
    n.call(callee::to_object, 0x101ac110);
}

// ---- 0x101ac130: message 5008 ----
void news_text_5008(Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out) {
    guest::Frame frame(c, 0x101ac130, 0x60, {.first_gpr = 25});
    Text n(c, message, out);
    c.set({{25, message}, {26, flag}, {29, out}, {30, n.text}, {31, n.pool}});
    const auto first = n.field(0x101ac15c, 0);
    c.set(27, first);
    const auto id = n.field(0x101ac16c, 1);
    c.set(28, id);
    const auto third = n.field(0x101ac17c, 2);
    const auto club = n.club_at(id);
    c.set({{28, club}, {5, n.clubs_cell}});
    if (std::int8_t(flag) == 0) {
        n.say(0x101ac248, 0x138b2);
    } else {
        // (first + third) % 3 with the sign of the sum: 0 is the first sentence, 1 the second, the rest (-1, -2, 2) the third.
        const auto rest = std::int32_t(first + third) % 3;
        const auto standing = sext8(c.u8(club + club::short_class));
        const std::uint32_t call = rest == 1 ? 0x101ac210 : rest == 0 ? 0x101ac1ec : 0x101ac234;
        const std::uint32_t format = rest == 1 ? 0x136ca : rest == 0 ? 0x135bf : 0x137ba;
        n.say(call, format, {{5, standing}, {6, standing}, {7, club + club::short_name}});
    }
    c.set({{3, out}, {4, n.text}});
    n.call(callee::to_object, 0x101ac258);
    n.name_to_object(0x101ac268, club + club::short_name, tag_club, club);
}

// ---- 0x101b2190: message 6005 ----
void news_text_6005(Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out) {
    guest::Frame frame(c, 0x101b2190, 0x200, {.first_gpr = 20});
    constexpr std::uint32_t name_at = 0x40;
    Text n(c, message, out);
    const auto name = frame.at(name_at);
    c.set({{20, message}, {21, out}, {26, n.text}, {27, n.clubs_cell}, {28, n.people_cell}, {29, n.pool}});
    if (std::int8_t(flag) == 0) {
        const auto person = n.field(0x101b21c8, 0);
        c.set(22, person);
        const auto first = n.field(0x101b21dc, 1);
        c.set(23, first);
        const auto middle = n.field(0x101b21f0, 2);
        c.set(24, middle);
        const auto last = n.field(0x101b2204, 3);
        c.set(25, last);
        const auto home = n.field(0x101b2218, 5);
        c.set(20, home);
        n.person_name(0x101b223c, first, middle, last, name, 5, person);
        c.set(20, home * club_stride);
        const auto club = n.club_at(home);
        const auto standing = sext8(c.u8(club + club::name_class));
        n.say(0x101b2270, 0x13f26, {{5, standing}, {6, standing}, {7, club + club::short_name}, {8, name}});
        n.to_object(0x101b227c);
        const auto row_offset = person * person_stride;
        c.set(22, row_offset);
        const auto row = n.person_at(person);
        if (n.person_shown(0x101b229c, row, first, middle, last)) n.name_to_object(0x101b22bc, name, tag_person, row);
        n.name_to_object(0x101b22d4, club + club::name, tag_club, club);
        return;
    }
    const auto person = n.field(0x101b22e4, 0);
    c.set(25, person);
    const auto first = n.field(0x101b22f8, 1);
    c.set(24, first);
    const auto middle = n.field(0x101b230c, 2);
    c.set(23, middle);
    const auto last = n.field(0x101b2320, 3);
    c.set(22, last);
    const auto away = n.field(0x101b2334, 4);
    c.set(30, away);
    const auto home = n.field(0x101b2344, 5);
    c.set(31, home);
    const auto kind = n.field(0x101b2354, 6);
    c.set(20, kind);
    n.person_name(0x101b2378, first, middle, last, name, 1, person);
    const auto away_club = n.club_at(away), home_club = n.club_at(home);
    const auto away_standing = sext8(c.u8(away_club + club::name_class)), home_standing = sext8(c.u8(home_club + club::name_class));
    c.put32(frame.at(0x38), name);
    const bool cup = std::int32_t(kind) == 0xb || std::int32_t(kind) == 0xf || std::int32_t(kind) == 0xd;
    n.say(cup ? 0x101b23e0 : 0x101b2434, cup ? 0x13f87 : 0x1406f,
          {{5, home_standing}, {6, home_standing}, {7, away_standing}, {8, away_standing}, {9, home_club + club::name},
           {10, away_club + club::name}});
    n.to_object(0x101b2440);
    c.set(20, person * person_stride);
    const auto row = n.person_at(person);
    if (n.person_shown(0x101b2460, row, first, middle, last)) n.name_to_object(0x101b2480, name, tag_person, row);
    n.name_to_object(0x101b249c, away_club + club::name, tag_club, away_club);
    n.name_to_object(0x101b24b8, home_club + club::name, tag_club, home_club);
}

// ---- 0x101b2620: message 6008 ----
void news_text_6008(Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out) {
    guest::Frame frame(c, 0x101b2620, 0x200, {.first_gpr = 21});
    constexpr std::uint32_t name_at = 0x38;
    Text n(c, message, out);
    const auto name = frame.at(name_at);
    c.set({{21, message}, {22, out}, {27, n.text}, {28, n.clubs_cell}, {29, n.people_cell}, {30, n.pool}});
    if (std::int8_t(flag) == 0) {
        const auto person = n.field(0x101b2658, 0);
        c.set(23, person);
        const auto first = n.field(0x101b266c, 1);
        c.set(24, first);
        const auto middle = n.field(0x101b2680, 2);
        c.set(25, middle);
        const auto last = n.field(0x101b2694, 3);
        c.set(26, last);
        const auto kinds = sext16(n.field(0x101b26a8, 5));
        c.set(21, kinds);
        n.person_name(0x101b26cc, first, middle, last, name, 5, person);
        // The first bit set of 0x800, 0x400, 1 picks the sentence.
        std::uint32_t call = 0x101b2750, format = 0x141fb;
        if (kinds & 0x800) call = 0x101b26ec, format = 0x14149;
        else if (kinds & 0x400) call = 0x101b2710, format = 0x14181;
        else if (kinds & 1) call = 0x101b2734, format = 0x141bf;
        n.say(call, format, {{5, 0x64}, {6, name}});
        c.set({{3, out}, {4, n.text}});
        n.call(callee::to_object, 0x101b2760);
        c.set(21, person * person_stride);
        const auto row = n.person_at(person);
        if (n.person_shown(0x101b277c, row, first, middle, last)) n.name_to_object(0x101b279c, name, tag_person, row);
        return;
    }
    const auto person = n.field(0x101b27ac, 0);
    c.set(26, person);
    const auto first = n.field(0x101b27c0, 1);
    c.set(25, first);
    const auto middle = n.field(0x101b27d4, 2);
    c.set(24, middle);
    const auto last = n.field(0x101b27e8, 3);
    c.set(23, last);
    const auto home = n.field(0x101b27fc, 4);
    c.set(31, home);
    const auto kinds = sext16(n.field(0x101b280c, 5));
    c.set(21, kinds);
    n.person_name(0x101b2830, first, middle, last, name, 1, person);
    const auto club = n.club_at(home);
    const auto standing = sext8(c.u8(club + club::name_class));
    const auto club_name = club + club::name;
    if (kinds & 0x800) {
        const bool with_ten = (kinds & 0x200) != 0;
        n.say(with_ten ? 0x101b2878 : 0x101b28b4, with_ten ? 0x1423a : 0x142f2,
              {{5, 0x64}, {6, standing}, {7, standing}, {8, club_name}, {9, name}});
    } else {
        std::uint32_t call = 0x101b29ac, format = 0x145e5;
        if (kinds & 0x400) call = 0x101b28f4, format = 0x1439e;
        else if (kinds & 1) call = 0x101b2934, format = 0x14485;
        else if (kinds & 0x200) call = 0x101b2974, format = 0x14518;
        n.say(call, format, {{5, standing}, {6, standing}, {7, club_name}, {8, name}});
    }
    c.set({{3, out}, {4, n.text}});
    n.call(callee::to_object, 0x101b29bc);
    c.set(21, person * person_stride);
    const auto row = n.person_at(person);
    if (n.person_shown(0x101b29d8, row, first, middle, last)) n.name_to_object(0x101b29f8, name, tag_person, row);
    n.name_to_object(0x101b2a14, club_name, tag_club, club);
}

// ---- 0x101b1980: message 6006 ----
void news_text_6006(Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out) {
    guest::Frame frame(c, 0x101b1980, 0x220, {.first_gpr = 19});
    constexpr std::uint32_t name_at = 0x50;
    Text n(c, message, out);
    const auto name = frame.at(name_at);
    c.set({{20, message}, {21, n.pool}, {22, n.people_cell}, {27, n.text}, {28, n.clubs_cell}, {29, out}});
    if (std::int8_t(flag) == 0) {
        const auto person = n.field(0x101b19b8, 0);
        c.set(23, person);
        const auto first = n.field(0x101b19cc, 1);
        c.set(24, first);
        const auto middle = n.field(0x101b19e0, 2);
        c.set(25, middle);
        const auto last = n.field(0x101b19f4, 3);
        c.set(26, last);
        const auto home = n.field(0x101b1a08, 6);
        c.set(20, home);
        n.person_name(0x101b1a2c, first, middle, last, name, 5, person);
        c.set(20, home * club_stride);
        const auto club = n.club_at(home);
        const auto standing = sext8(c.u8(club + club::short_class));
        n.say(0x101b1a60, 0x13906, {{5, standing}, {6, standing}, {7, name}, {8, club + club::short_name}});
        n.to_object(0x101b1a6c);
        c.set(21, person * person_stride);
        const auto row = n.person_at(person);
        if (n.person_shown(0x101b1a8c, row, first, middle, last)) n.name_to_object(0x101b1aac, name, tag_person, row);
        n.name_to_object(0x101b1ac4, club + club::name, tag_club, club);
        return;
    }
    const auto person = n.field(0x101b1ad4, 0);
    c.set(23, person);
    const auto first = n.field(0x101b1ae8, 1);
    c.set(24, first);
    const auto middle = n.field(0x101b1afc, 2);
    c.set(25, middle);
    const auto last = n.field(0x101b1b10, 3);
    c.set(26, last);
    const auto side = sext8(n.field(0x101b1b24, 4));
    c.set(19, side);
    const auto from = n.field(0x101b1b34, 5);
    c.set(30, from);
    const auto to = n.field(0x101b1b44, 6);
    c.set(31, to);
    const auto group = sext16(n.field(0x101b1b54, 7));
    c.set(20, group);
    n.person_name(0x101b1b78, first, middle, last, name, 1, person);
    const auto from_club = n.club_at(from), to_club = n.club_at(to);
    const auto from_standing = sext8(c.u8(from_club + club::name_class)), to_standing = sext8(c.u8(to_club + club::name_class));
    // The groups by the halfword (0, 1, 2, anything else), each with a sentence for "with a side" (the byte is not 0:
    // 0x100c6bf0 turns it into a word and a byte the sentence names) and one without. Group 0 has a sentence for a
    // move within one club in both. The byte lands in the frame at `slot`, read back as the original does.
    const auto from_name = from_club + club::name, to_name = to_club + club::name;
    const auto side_word = [&](std::uint32_t bl, std::uint32_t slot) {
        c.set({{3, side}, {4, 0}, {5, 0}, {6, frame.at(slot)}});
        n.call(0x100c6bf0, bl + 4);
        return c.r(3);
    };
    const auto side_byte = [&](std::uint32_t slot) { return sext8(c.u8(frame.at(slot))); };
    // The sentence naming the club once (a move within it): the word, the byte and the club's name.
    const auto same_club = [&](std::uint32_t bl_word, std::uint32_t slot, std::uint32_t bl) {
        const auto word_back = side_word(bl_word, slot);
        const auto byte = side_byte(slot);
        c.put32(frame.at(0x38), name);
        n.say(bl, 0x13959, {{5, from_standing}, {6, from_standing}, {7, byte}, {8, byte}, {9, from_name}, {10, word_back}});
    };
    // The sentence naming both clubs: stack words from 0x38 (the name of the first, the word, the text, the second).
    const auto both_clubs = [&](std::uint32_t bl_word, std::uint32_t slot, std::uint32_t bl, std::uint32_t offset) {
        const auto word_back = side_word(bl_word, slot);
        const auto byte = side_byte(slot);
        c.put32(frame.at(0x38), from_name);
        c.put32(frame.at(0x3c), word_back);
        c.put32(frame.at(0x40), name);
        c.put32(frame.at(0x44), to_name);
        n.say(bl, offset, {{5, from_standing}, {6, from_standing}, {7, byte}, {8, byte}, {9, to_standing}, {10, to_standing}});
    };
    // The sentence of a move with no side: the destination's class and name (the text first or second).
    const auto to_only = [&](std::uint32_t bl, std::uint32_t offset) {
        n.say(bl, offset, {{5, to_standing}, {6, to_standing}, {7, name}, {8, to_name}});
    };
    const bool sided = side != 0;
    const auto g = std::int32_t(group);
    if (g == 0) {
        if (sided) {
            if (from == to) same_club(0x101b1bc0, 0x4d, 0x101b1c08);
            else both_clubs(0x101b1c20, 0x4c, 0x101b1c88, 0x13a08);
        } else if (from == to) {
            same_club(0x101b1ca8, 0x4b, 0x101b1cf0);
        } else {
            n.say(0x101b1d30, 0x13ac2, {{5, 0x64}, {6, 0x64}, {7, to_standing}, {8, to_standing}, {9, name}, {10, to_name}});
        }
    } else if (g == 1) {
        if (sided) both_clubs(0x101b1d50, 0x4a, 0x101b1db8, 0x13b3a);
        else to_only(0x101b1df0, 0x13c0e);
    } else if (g == 2) {
        if (sided) both_clubs(0x101b1e10, 0x49, 0x101b1e78, 0x13c9c);
        else to_only(0x101b1eb0, 0x13d56);
    } else {
        if (sided) both_clubs(0x101b1ed0, 0x48, 0x101b1f38, 0x13dca);
        else to_only(0x101b1f70, 0x13e9b);
    }
    n.to_object(0x101b1f7c);
    c.set(20, person * person_stride);
    const auto row = n.person_at(person);
    if (n.person_shown(0x101b1f9c, row, first, middle, last)) n.name_to_object(0x101b1fbc, name, tag_person, row);
    c.set(20, from * club_stride);
    c.set({{3, n.text}, {4, from_name}});
    n.call(0x1077dda0, 0x101b1fd8);
    if (c.r(3) != 0) n.name_to_object(0x101b1ff4, from_name, tag_club, from_club);
    n.name_to_object(0x101b2010, to_name, tag_club, to_club);
}

// ---- 0x101b2f40: message 6007 ----
namespace {
// What the sentences of message 6007 share: the club, the three buffers of the frame and the club's two forms (its
// own text, or its nation's name when the flag test singles it out and the nation exists).
struct Sentences {
    Text& n;
    Cpu& c;
    std::uint32_t club, nation_text, club_text, first_name, second_name;
    std::uint32_t standing() const { return sext8(c.u8(club + club::name_class)); }
    std::uint32_t short_standing() const { return sext8(c.u8(club + club::short_class)); }
    bool nation_stands(std::uint32_t bl) const { return n.club_flagged(bl, club) && c.u32(club + club::nation) != 0; }
    // "the nation's name for the club": three 100s, the nation's text and the first name.
    void by_nation(std::uint32_t bl, std::uint32_t offset) const {
        n.say(bl, offset, {{5, 100}, {6, 100}, {7, 100}, {8, nation_text}, {9, first_name}});
    }
    // "the club's text": its class, 100, its text and the first name.
    void by_text(std::uint32_t bl, std::uint32_t offset) const {
        const auto cls = standing();
        n.say(bl, offset, {{5, cls}, {6, cls}, {7, 100}, {8, club_text}, {9, first_name}});
    }
    // With the second name: its class, 100, the club's text, the second name and the first.
    void named(std::uint32_t bl, std::uint32_t offset) const {
        const auto cls = standing();
        n.say(bl, offset, {{5, cls}, {6, cls}, {7, 100}, {8, club_text}, {9, second_name}, {10, first_name}});
    }
};
}

void news_text_6007(Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out) {
    guest::Frame frame(c, 0x101b2f40, 0x5a0, {.first_gpr = 14});
    constexpr std::uint32_t nation_at = 0x38, second_at = 0x9c, club_text_at = 0x22c, first_at = 0x3bc;
    Text n(c, message, out);
    const auto nation_text = frame.at(nation_at), second_name = frame.at(second_at), club_text = frame.at(club_text_at),
               first_name = frame.at(first_at);
    c.set({{20, n.pool}, {23, n.people_cell}, {28, out}, {29, message}, {30, n.text}, {31, n.clubs_cell}});
    const auto copy_club_text = [&](std::uint32_t bl, std::uint32_t source) {
        c.set({{3, club_text}, {4, n.pool + 0xffc0}, {5, source}});
        n.call(callee::copy_text, bl + 4);
    };
    const auto nation_name = [&](std::uint32_t bl, std::uint32_t club) {
        c.set({{3, c.u32(club + club::nation)}, {4, nation_text}, {5, 0x64}, {6, 9}});
        n.call(callee::nation_name, bl + 4);
    };
    std::uint32_t person, first, middle, last, home, other_first, other_middle, other_last, other_person, count;
    std::int32_t kind, mode;
    std::uint32_t club;
    if (std::int8_t(flag) == 0) {
        person = n.field(0x101b2f78, 0);
        c.set(24, person);
        first = n.field(0x101b2f8c, 1);
        c.set(25, first);
        middle = n.field(0x101b2fa0, 2);
        c.set(26, middle);
        last = n.field(0x101b2fb4, 3);
        c.set(27, last);
        home = n.field(0x101b2fc8, 4);
        c.set(22, home);
        other_first = n.field(0x101b2fd8, 5);
        c.set(19, other_first);
        other_middle = n.field(0x101b2fec, 6);
        c.set(14, other_middle);
        other_last = n.field(0x101b3000, 7);
        c.set(15, other_last);
        kind = std::int32_t(sext8(n.field(0x101b3014, 8)));
        c.set(18, word(kind));
        mode = std::int32_t(sext8(n.field(0x101b3024, 9)));
        c.set(17, word(mode));
        other_person = n.field(0x101b3034, 10);
        c.set(16, other_person);
        count = n.field(0x101b3048, 11);
        c.set(21, count);
        n.person_name(0x101b306c, first, middle, last, first_name, 5, person);
        if (other_first == 0xffffffffu) c.put8(second_name, 0);
        else n.person_name(0x101b3094, other_first, other_middle, other_last, second_name, 5, other_person);
        c.set(22, home * club_stride);
        club = n.club_at(home);
        copy_club_text(0x101b30c0, club + club::short_name);
        nation_name(0x101b30dc, club);
        Sentences s{n, c, club, nation_text, club_text, first_name, second_name};
        if (mode == 1) {
            if (s.nation_stands(0x101b30f0)) {
                s.by_nation(0x101b3130, 0x14670);
            } else {
                const auto cls = s.short_standing();
                n.say(0x101b3164, 0x146cc, {{5, cls}, {6, cls}, {7, 100}, {8, club_text}, {9, first_name}});
            }
        } else {
            if (kind == 0 && std::int32_t(other_first) != 0 && std::int32_t(count) == 0) {
                const auto cls = s.short_standing();
                n.say(0x101b31ac, 0x14728, {{5, cls}, {6, cls}, {7, club_text}, {8, first_name}});
            }
            if (s.nation_stands(0x101b31b8)) {
                n.say(0x101b31f4, 0x14786, {{5, 100}, {6, 100}, {7, nation_text}, {8, first_name}});
            } else {
                const auto cls = s.short_standing();
                n.say(0x101b3224, 0x147e5, {{5, cls}, {6, cls}, {7, club_text}, {8, first_name}});
            }
        }
        n.to_object(0x101b3230);
        c.set(14, person * person_stride);
        const auto row = n.person_at(person);
        if (n.person_shown(0x101b3250, row, first, middle, last)) n.name_to_object(0x101b3270, first_name, tag_person_alt, row);
        n.name_to_object(0x101b3288, club_text, tag_club, club);
        return;
    }
    person = n.field(0x101b3298, 0);
    c.set(24, person);
    first = n.field(0x101b32ac, 1);
    c.set(25, first);
    middle = n.field(0x101b32c0, 2);
    c.set(26, middle);
    last = n.field(0x101b32d4, 3);
    c.set(27, last);
    home = n.field(0x101b32e8, 4);
    c.set(21, home);
    other_first = n.field(0x101b32f8, 5);
    c.set(17, other_first);
    other_middle = n.field(0x101b330c, 6);
    c.set(18, other_middle);
    other_last = n.field(0x101b3320, 7);
    c.set(19, other_last);
    kind = std::int32_t(sext8(n.field(0x101b3334, 8)));
    c.set(16, word(kind));
    mode = std::int32_t(sext8(n.field(0x101b3344, 9)));
    c.set(15, word(mode));
    other_person = n.field(0x101b3354, 10);
    c.set(14, other_person);
    count = n.field(0x101b3368, 11);
    c.set(22, count);
    n.person_name(0x101b338c, first, middle, last, first_name, 1, person);
    c.set(29, home * club_stride);
    club = n.club_at(home);
    copy_club_text(0x101b33ac, club + club::name);
    nation_name(0x101b33c8, club);
    const bool named = other_first != 0xffffffffu;
    if (!named) c.put8(second_name, 0);
    else n.person_name(0x101b33f0, other_first, other_middle, other_last, second_name, 1, other_person);
    Sentences s{n, c, club, nation_text, club_text, first_name, second_name};
    if (mode == 1) {
        if (s.nation_stands(0x101b3410)) {
            n.say(0x101b344c, 0x14844, {{5, 100}, {6, 100}, {7, nation_text}, {8, first_name}});
        } else {
            const auto cls = s.standing();
            const std::int32_t number = std::int32_t(count);
            if (number == 1) n.say(0x101b34c8, 0x149f5, {{5, cls}, {6, cls}, {7, club_text}, {8, first_name}});
            else if (number == 0)
                n.say(0x101b3498, 0x148cc, {{5, cls}, {6, cls}, {7, club_text}, {8, first_name}, {9, first_name}});
            else n.say(0x101b34f8, 0x14a9a, {{5, cls}, {6, cls}, {7, club_text}, {8, first_name}});
        }
    } else {
        // The group by the kind: 4, 3, 1, 2 have a sentence each way; anything else (0, below 0, above 4) the last.
        struct Group { std::uint32_t named_call, named_format, flag_call, nation_call, nation_format, text_call, text_format; };
        static constexpr Group groups[] = {
            {0x101b3564, 0x14b27, 0x101b3574, 0x101b35b4, 0x14be8, 0x101b35e8, 0x14ca5},  // 4
            {0x101b3628, 0x14d53, 0x101b3638, 0x101b3678, 0x14e18, 0x101b36ac, 0x14ed9},  // 3
            {0x101b36ec, 0x14f8b, 0x101b36fc, 0x101b373c, 0x15067, 0x101b3770, 0x1513f},  // 1
            {0x101b37b0, 0x15208, 0x101b37c0, 0x101b3800, 0x152ba, 0x101b3834, 0x15368},  // 2
        };
        const Group* group = kind == 4 ? &groups[0] : kind == 3 ? &groups[1] : kind == 1 ? &groups[2] : kind == 2 ? &groups[3] : nullptr;
        if (group) {
            if (named) {
                s.named(group->named_call, group->named_format);
            } else if (s.nation_stands(group->flag_call)) {
                s.by_nation(group->nation_call, group->nation_format);
            } else {
                s.by_text(group->text_call, group->text_format);
            }
        } else if (named) {
            const auto cls = s.standing();
            if (std::int32_t(count) == 0) n.say(0x101b3878, 0x15407, {{5, cls}, {6, cls}, {7, first_name}, {8, club_text}, {9, second_name}});
            else s.named(0x101b38b0, 0x15509);
        } else if (s.nation_stands(0x101b38c0)) {
            s.by_nation(0x101b3900, 0x15596);
        } else {
            s.by_text(0x101b3934, 0x1561f);
        }
    }
    n.to_object(0x101b3940);
    c.set(14, person * person_stride);
    const auto row = n.person_at(person);
    if (n.person_shown(0x101b3960, row, first, middle, last)) n.name_to_object(0x101b3980, first_name, tag_person_alt, row);
    if (s.nation_stands(0x101b398c)) n.name_to_object(0x101b39b8, nation_text, tag_club, club);
    else n.name_to_object(0x101b39d4, club_text, tag_club, club);
}
}
