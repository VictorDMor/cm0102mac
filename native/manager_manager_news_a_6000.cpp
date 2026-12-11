// MANAGER_MANAGER.CPP news_a block (manager_manager_news_a.hpp): 0x101b3c90, the text of message 6000.
//
// The original is one routine with two bodies (the headline, the full text) and the jump tables of its inner cases
// folded in (0x101b46f8..0x101b4e54, the tables at TOC -0x53fc and -0x5400: static data of the executable, written
// here as arrays by case number). Its frame buffers: the first person's name (sp+0x5c0), the club's text (sp+0x430),
// the nation's name (sp+0x110) and a second name (sp+0x2a0); each sentence is one formatter call of the table below
// (the argument registers and stack words the original sets for it), picked by the same tests in the same order.
#include "manager_manager_news_a.hpp"
#include "manager_manager_news_a_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace news_a;
namespace {
// What a formatter argument is: nothing set, 100, the club's class (0x242 or 0x23b), or a frame buffer.
enum class V : std::uint8_t { none, hundred, cls, short_cls, a, b, n, d };
struct Leaf {
    std::uint32_t bl, format;
    V arg[6];    // r5..r10
    V stack[2];  // sp+0x38, sp+0x3c
};
#include "manager_manager_news_a_6000_leaves.inc"

namespace slot {
constexpr std::uint32_t first = 0x5c0, club_text = 0x430, nation = 0x110, second = 0x2a0;
}
namespace callee_6000 {
constexpr std::uint32_t name_record = 0x102cb7f0, join_names = 0x100cb750, national = 0x100ce250;
}
// The full text's cases by the jump tables: with a second name (table at TOC -0x53fc) and without (-0x5400).
// Entry 13 of the second table is the end of the sentences (no text).
constexpr const Leaf* with_second[16] = {&l489c, &l48e0, &l4968, &l49ac, &l49f0, &l4a78, &l4b00, &l4924,
                                         &l4abc, &l4814, &l4a34, &l4858, &l4764, &l47a0, &l47d8, &l4728};
constexpr const Leaf* without_second[16] = {&l4c64, &l4ca0, &l4d18, &l4d98, &l4dd4, &l4e10, &l4e88, &l4cdc,
                                            &l4e4c, &l4bec, &l4d5c, &l4c28, &l4b80, nullptr, &l4bb4, &l4b50};
}

void news_text_6000(Cpu& c, std::uint32_t message, std::uint32_t flag, std::uint32_t out) {
    guest::Frame frame(c, 0x101b3c90, 0x7a0, {.first_gpr = 15});
    Text n(c, message, out);
    const auto first = frame.at(slot::first), club_text = frame.at(slot::club_text), nation = frame.at(slot::nation),
               second = frame.at(slot::second);
    const auto count_cell = c.toc(toc_cell::person_count);
    c.set({{15, n.people_cell}, {17, count_cell}, {23, message}, {27, out}, {28, n.clubs_cell}, {29, n.text}, {31, n.pool}});
    const bool full = std::int8_t(flag) != 0;
    std::uint32_t club = 0;
    const auto emit = [&](const Leaf& leaf) {
        const auto resolve = [&](V v) -> std::uint32_t {
            switch (v) {
                case V::hundred: return 100;
                case V::cls: return sext8(c.u8(club + club::name_class));
                case V::short_cls: return sext8(c.u8(club + club::short_class));
                case V::a: return first;
                case V::b: return club_text;
                case V::n: return nation;
                case V::d: return second;
                case V::none: break;
            }
            return 0;
        };
        for (unsigned i = 0; i < 2; ++i)
            if (leaf.stack[i] != V::none) c.put32(frame.at(0x38 + 4 * i), resolve(leaf.stack[i]));
        c.set({{3, n.text}, {4, n.pool + leaf.format}});
        for (unsigned i = 0; i < 6; ++i)
            if (leaf.arg[i] != V::none) c.set(5 + i, resolve(leaf.arg[i]));
        n.call(callee::formatter, leaf.bl + 4);
    };
    // ---- the headline ----
    if (!full) {
        const auto person = n.field(0x101b3ccc, 0);
        c.set(24, person);
        const auto first_id = n.field(0x101b3ce0, 1);
        c.set(25, first_id);
        const auto middle_id = n.field(0x101b3cf4, 2);
        c.set(26, middle_id);
        const auto last_id = n.field(0x101b3d08, 3);
        c.set(30, last_id);
        const auto kind = std::int32_t(sext8(n.field(0x101b3d1c, 4)));
        c.set(18, word(kind));
        const auto home = n.field(0x101b3d2c, 5);
        c.set(16, home);
        const auto side = std::int32_t(sext8(n.field(0x101b3d3c, 7)));
        c.set(19, word(side));
        const auto other_first = n.field(0x101b3d4c, 8);
        c.set(20, other_first);
        const auto other_middle = n.field(0x101b3d60, 9);
        c.set(21, other_middle);
        const auto other_last = n.field(0x101b3d74, 10);
        const auto count = c.u32(count_cell);
        c.set(17, other_last);
        if (std::int32_t(person) < std::int32_t(count - 0x10)) {
            n.person_name(0x101b3e00, first_id, middle_id, last_id, first, 5, person);
        } else {
            const auto left = frame.at(0xdc), right = frame.at(0xa8);
            c.set({{3, message}, {4, 0xd}, {5, left}, {6, 0x33}});
            n.call(callee_6000::name_record, 0x101b3da0);
            const auto index = sext8(n.field(0x101b3da8, 0xc));
            c.set({{3, message}, {4, index}, {5, right}, {6, 0x33}});
            n.call(callee_6000::name_record, 0x101b3dc0);
            c.set({{3, left}, {4, right}, {5, 0}, {6, first}, {7, 0x190}, {8, 1}, {9, 0xffffffffu}});
            n.call(callee_6000::join_names, 0x101b3de0);
        }
        if (other_first == 0xffffffffu) c.put8(second, 0);
        else n.person_name(0x101b3e28, other_first, other_middle, other_last, second, 5, 0xffffffffu);
        c.set(16, home * club_stride);
        club = n.club_at(home);
        c.set({{3, club_text}, {4, n.pool + 0xffc0}, {5, club + club::short_name}});
        n.call(callee::copy_text, 0x101b3e58);
        // The sentence by the kind (1, 2, 3, else) and the side (1, 2, 3, else): none when the side is 0 or above 3 and
        // the kind is 1 or 2.
        const Leaf* sentence = nullptr;
        if (kind == 2) sentence = side == 2 ? &l3ef4 : side == 3 ? &l3f24 : side == 1 ? &l3f54 : nullptr;
        else if (kind == 1) sentence = side == 2 ? &l3fd4 : side == 1 ? &l4004 : side == 3 ? &l3fa4 : nullptr;
        else if (kind == 3) sentence = &l3ea0;
        else sentence = &l4034;
        if (sentence) emit(*sentence);
        n.to_object(0x101b4040);
        c.set(17, person * person_stride);
        const auto row = n.person_at(person);
        if (n.person_shown(0x101b4060, row, first_id, middle_id, last_id)) n.name_to_object(0x101b4080, first, tag_person_alt, row);
        n.name_to_object(0x101b4098, club_text, tag_club, club);
        return;
    }
    // ---- the full text ----
    const auto person = n.field(0x101b40a8, 0);
    c.set(26, person);
    const auto first_id = n.field(0x101b40bc, 1);
    c.set(16, first_id);
    const auto middle_id = n.field(0x101b40d0, 2);
    c.set(24, middle_id);
    const auto last_id = n.field(0x101b40e4, 3);
    c.set(25, last_id);
    const auto kind = std::int32_t(sext8(n.field(0x101b40f8, 4)));
    c.set(22, word(kind));
    const auto home = n.field(0x101b4108, 5);
    c.set(30, home);
    const auto side = std::int32_t(sext8(n.field(0x101b4118, 7)));
    c.set(21, word(side));
    const auto other_first = n.field(0x101b4128, 8);
    c.set(20, other_first);
    const auto other_middle = n.field(0x101b413c, 9);
    c.set(19, other_middle);
    const auto other_last = n.field(0x101b4150, 10);
    c.set(18, other_last);
    const auto raw_group = n.field(0x101b4164, 11);
    const auto count = c.u32(count_cell);
    const auto group = std::int32_t(sext8(raw_group));
    c.set(17, word(group));
    if (std::int32_t(person) < std::int32_t(count - 0x10)) {
        n.person_name(0x101b41f0, first_id, middle_id, last_id, first, 1, person);
    } else {
        const auto left = frame.at(0x74), right = frame.at(0x40);
        c.set({{3, message}, {4, 0xd}, {5, left}, {6, 0x33}});
        n.call(callee_6000::name_record, 0x101b4190);
        const auto index = sext8(n.field(0x101b4198, 0xc));
        c.set({{3, message}, {4, index}, {5, right}, {6, 0x33}});
        n.call(callee_6000::name_record, 0x101b41b0);
        c.set({{3, left}, {4, right}, {5, 0}, {6, first}, {7, 0x190}, {8, 1}, {9, 0xffffffffu}});
        n.call(callee_6000::join_names, 0x101b41d0);
    }
    c.set(30, home * club_stride);
    club = n.club_at(home);
    c.set({{3, club_text}, {4, n.pool + 0xffc0}, {5, club + club::name}});
    n.call(callee::copy_text, 0x101b4214);
    const auto nation_record = c.u32(club + club::nation);
    if (nation_record != 0) {
        c.set({{3, nation_record}, {4, nation}, {5, 0x190}, {6, 9}});
        n.call(callee::nation_name, 0x101b4238);
    } else {
        c.set({{3, nation}, {4, n.pool + 0xffc0}, {5, n.pool + 0x158f7}});
        n.call(callee::copy_text, 0x101b4254);
    }
    if (other_first == 0xffffffffu) c.put8(second, 0);
    else n.person_name(0x101b4278, other_first, other_middle, other_last, second, 1, 0xffffffffu);
    const bool second_present = std::int8_t(c.u8(second)) != 0;
    if (n.club_flagged(0x101b4290, club)) {
        c.set(3, club);
        n.call(callee_6000::national, 0x101b42a8);
        const bool national = std::int8_t(c.r(3)) != 0;
        if (national) {
            if (kind == 3) emit(l4308);
            else if (kind == 1) emit(group == 2 ? l4350 : group == 4 ? l4374 : group == 6 ? l43b4 : l43d8);
            else emit(l4418);
        } else {
            if (kind == 3) emit(l4478);
            else if (kind == 1) emit(group == 4 ? l44e4 : group == 2 ? l44c0 : group == 6 ? l4524 : l4548);
            else emit(l4588);
        }
    } else if (kind == 3) {
        emit(l45d8);
    } else if (kind == 2) {
        emit(side == 2 ? l4630 : side == 1 ? l466c : l46a8);
    } else if (kind == 1) {
        if (side == 2) emit(second_present ? l4f64 : l4fa0);
        else if (side == 1) emit(second_present ? l4ed8 : l4f14);
        else if (side == 3) {
            // The jump tables by the group (unsigned: above 15 the table's last-but-one case).
            const std::uint32_t index = word(group) > 0xf ? 6 : word(group);
            const Leaf* sentence = second_present ? with_second[index] : without_second[index];
            if (sentence) emit(*sentence);
        }
    } else {
        emit(l4fd0);
    }
    n.to_object(0x101b4fdc);
    c.set(17, person * person_stride);
    const auto row = n.person_at(person);
    if (n.person_shown(0x101b4ffc, row, first_id, middle_id, last_id)) n.name_to_object(0x101b501c, first, tag_person_alt, row);
    c.set({{3, n.text}, {4, club_text}});
    n.call(0x1077dda0, 0x101b502c);
    if (c.r(3) != 0) n.name_to_object(0x101b5048, club_text, tag_club, club);
    c.set({{3, n.text}, {4, nation}});
    n.call(0x1077dda0, 0x101b5058);
    if (c.r(3) != 0) n.name_to_object(0x101b5074, nation, tag_club, club);
}
}
