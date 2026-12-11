// MANAGER_MANAGER.CPP news_b block (manager_manager_news_b.hpp), native-first: the text of the match result news
// item 0x101b94d0. The short text (flag clear) names one of two clubs by the bits of field 0; the full one (flag set)
// reads eighteen fields (the original counts them in a byte of its frame, which 0x1030dee0 then continues from), lets
// 0x1030dee0 read the rest into a record in the frame, formats the score line, hands the club's news item to
// 0x101b9b50 (its eight extra arguments are the words at sp + 0x38..0x54) and links the clubs, the competition and the
// people. As in the other texts, the non-volatile registers the original holds at each call are set the same way
// (0x1074bab0's row copies the register save area of the callees below it).
#include "manager_manager_detail.hpp"
#include "manager_manager_news.hpp"
#include "manager_manager_news_b.hpp"
#include <algorithm>
#include <initializer_list>
#include <utility>

namespace cm::aot::manager_manager {
using guest::Cpu;
using guest::Frame;
using guest::compare;
using guest::keep;
namespace {
namespace callee {
constexpr std::uint32_t formatter = 0x10727890, to_object = 0x1074b830, name_to_object = 0x1074bab0, field = 0x102cb570,
                        person_name = 0x100caeb0, date_object = 0x10715880, read_rest = 0x1030dee0, fixture_check = 0x1029eb20;
}
namespace cell {
constexpr std::int32_t clubs = -0x7be8, people = -0x7be0, competitions = -0x7bbc, news_line = -0x7bb8, fixtures = -0x7b4c;
}
constexpr std::uint32_t club_size = 0x248, person_size = 0x70, competition_size = 0x6c;
std::int32_t sbyte(std::uint32_t byte) { return std::int32_t(std::int8_t(byte)); }

// The formatter into `text` with its format at pool + `offset`; `bl` is the address of the original's `bl`.
void say(Cpu& c, std::uint32_t pool, std::uint32_t bl, std::uint32_t text, std::uint32_t offset,
         std::initializer_list<std::pair<unsigned, std::uint32_t>> args = {}) {
    c.set({{3, text}, {4, pool + offset}});
    c.set(args);
    c.call(callee::formatter, bl + 4);
}
void link(Cpu& c, std::uint32_t bl, std::uint32_t sink, std::uint32_t name, std::uint32_t kind, std::uint32_t record) {
    c.set({{3, sink}, {4, name}, {5, kind}, {6, record}});
    c.call(callee::name_to_object, bl + 4);
}
}  // namespace

// 0x101b94d0. Frame 0x220 (r13-r31 saved with stmw, LR at +8; the module object is also stored in the caller's
// parameter area at +0x18).
void match_news_text(Cpu& c, std::uint32_t object, std::uint32_t message, std::uint32_t flag, std::uint32_t sink) {
    Frame frame(c, 0x101b94d0, 0x220, {.first_gpr = 13});
    const auto news_line = c.toc(cell::news_line), clubs_cell = c.toc(cell::clubs), people_cell = c.toc(cell::people),
               pool = c.toc(slots::pool);
    keep(c, {{13, flag}, {15, message}, {16, sink}, {20, news_line}, {21, clubs_cell}, {22, people_cell}, {23, pool}});
    constexpr std::uint32_t counter = 0x58, record = 0x68, ids = 0x5c, score = 0x8c, name = 0xf0;
    c.put32(frame.caller() + 0x18, object);
    c.put8(frame.at(counter), 0);
    c.set(3, frame.at(record));
    c.call(callee::date_object, 0x101b9510);
    compare(c, sbyte(flag));  // extsb. r0,r13
    const auto field = [&](std::uint32_t index, std::uint32_t bl) {
        c.put8(frame.at(counter), index + 1);
        c.set({{3, message}, {4, index}});
        c.call(callee::field, bl + 4);
        return c.r(3);
    };
    const auto club_at = [&](std::uint32_t offset) { return c.u32(clubs_cell) + offset; };

    if (sbyte(flag) == 0) {
        const auto bits = field(0, 0x101b991c);
        c.set(17, bits);
        const auto club_a = field(1, 0x101b992c);
        c.set(14, club_a);
        const auto club_b = field(2, 0x101b993c);
        compare(c, std::int32_t(bits & 0x40));  // rlwinm. r0,r17,0,0x19,0x19
        c.set(13, club_b);
        const auto bit = [&](std::uint32_t mask) {
            compare(c, std::int32_t(bits & mask));
            return (bits & mask) != 0;
        };
        // The text names a club by its second name (+0x221) and class (+0x23b).
        const auto of_club = [&](std::uint32_t index, std::uint32_t bl, std::uint32_t offset) {
            const auto club = club_at(index * club_size);
            const auto type = sext8(c.u8(club + 0x23b));
            say(c, pool, bl, news_line, offset, {{5, type}, {6, type}, {7, club + 0x221}});
        };
        if ((bits & 0x40) != 0) {
            if (bit(8)) say(c, pool, 0x101b9960, news_line, 0x1a0be);
            else if (bit(0x20)) say(c, pool, 0x101b997c, news_line, 0x1a0df);
            else if (bit(1)) say(c, pool, 0x101b9998, news_line, 0x1a0fc);
            else if (bit(2)) say(c, pool, 0x101b99b4, news_line, 0x1a11b);
            else say(c, pool, 0x101b99c8, news_line, 0x1a13c);
        } else if (bit(8)) of_club(club_b, 0x101b9a04, 0x1a15a);
        else if (bit(0x20)) of_club(club_b, 0x101b9a40, 0x1a19a);
        else if (bit(1)) of_club(club_a, 0x101b9a7c, 0x1a1d3);
        else if (bit(2) && bit(0x1000)) of_club(club_b, 0x101b9ac0, 0x1a210);
        else of_club(club_b, 0x101b9af4, 0x1a250);
        c.set({{3, sink}, {4, news_line}});
        c.call(callee::to_object, 0x101b9b04);
        const auto a = club_at(club_a * club_size);
        link(c, 0x101b9b1c, sink, a + 0x221, 0x7d5, a);
        const auto b = club_at(club_b * club_size);
        link(c, 0x101b9b38, sink, b + 0x221, 0x7d5, b);
        return;
    }

    // The fields in order: the first three and the sixth are kept in the frame, the others in registers.
    const auto code = field(0, 0x101b9528);
    const auto club_a = field(1, 0x101b9540);
    const auto club_b = field(2, 0x101b9558);
    const auto first_value = field(3, 0x101b9570);
    c.set(19, first_value);
    const auto second_value = field(4, 0x101b9588);
    c.set(18, second_value);
    const auto fifth = field(5, 0x101b95a0);
    const auto sixth = field(6, 0x101b95b8);
    c.set(17, sixth);
    field(7, 0x101b95d0);
    const auto id_a = field(8, 0x101b95e4);
    c.set(24, id_a);
    const auto id_b = field(9, 0x101b95fc);
    c.set(25, id_b);
    const auto id_c = field(10, 0x101b9614);
    c.set(26, id_c);
    const auto mode = field(11, 0x101b962c);
    c.set(27, mode);
    const auto limit_a = field(12, 0x101b9644);
    c.set(28, limit_a);
    const auto limit_b = field(13, 0x101b965c);
    c.set(29, limit_b);
    const auto limit_c = field(14, 0x101b9674);
    c.set(30, limit_c);
    const auto limit_d = field(15, 0x101b968c);
    c.set(31, limit_d);
    const auto limit_e = field(16, 0x101b96a4);
    c.set(14, limit_e);
    const auto limit_f = field(17, 0x101b96bc);
    c.set(13, limit_f);
    c.set({{3, message}, {4, frame.at(counter)}, {5, frame.at(record)}});
    c.call(callee::read_rest, 0x101b96d4);
    c.put32(frame.at(ids), id_a);
    c.put32(frame.at(ids + 4), id_b);
    c.put32(frame.at(ids + 8), id_c);
    const auto low = std::min(std::int32_t(first_value), std::int32_t(second_value));
    const auto high = std::max(std::int32_t(first_value), std::int32_t(second_value));
    compare(c, std::int32_t(first_value), std::int32_t(second_value));
    say(c, pool, 0x101b970c, frame.at(score), 0x1a0a0, {{5, std::uint32_t(high)}, {6, std::uint32_t(low)}});

    // The club's news item with its eight extra arguments at sp + 0x38.
    const auto a_offset = club_a * club_size, b_offset = club_b * club_size;
    c.put32(frame.at(0x38), frame.at(ids));
    c.put32(frame.at(0x3c), mode);
    c.put32(frame.at(0x40), sext8(limit_a));
    c.put32(frame.at(0x44), sext8(limit_b));
    c.put32(frame.at(0x48), sext8(limit_c));
    c.put32(frame.at(0x4c), sext8(limit_d));
    c.put32(frame.at(0x50), sext8(limit_e));
    c.put32(frame.at(0x54), sext8(limit_f));
    c.set({{15, a_offset}, {18, b_offset}});
    const auto competition_index = c.u32(frame.at(record + 8));
    const auto competition = c.u32(c.toc(cell::competitions));
    const auto club = club_at(a_offset), opponent = club_at(b_offset);
    const auto fixture_competition = competition + competition_index * competition_size;
    guest::enter(c, 0x101b9794, {object, club, opponent, fixture_competition, code, frame.at(score), fifth, sixth});
    compose(c, object, club, opponent, fixture_competition, code, frame.at(score));

    // The fixture's check, then the item's text, the clubs, the competition and the people.
    c.set({{3, c.u32(c.toc(cell::fixtures))}, {4, c.u32(frame.at(record + 0x20))}, {5, c.u32(frame.at(record + 0x14))},
           {6, c.u32(frame.at(record + 0x18))}, {7, c.u16(frame.at(record))}, {8, c.u16(frame.at(record + 2))}});
    c.call(callee::fixture_check, 0x101b97b8);
    const auto checked = c.r(3);
    c.set(13, checked);
    c.set({{3, sink}, {4, news_line}});
    c.call(callee::to_object, 0x101b97c8);
    link(c, 0x101b97dc, sink, club_at(a_offset) + 0x1ee, 0x7d5, club_at(a_offset));
    link(c, 0x101b97f4, sink, club_at(b_offset) + 0x1ee, 0x7d5, club_at(b_offset));
    {
        const auto comp = competition + c.u32(frame.at(record + 8)) * competition_size;
        link(c, 0x101b9818, sink, comp + 0x4d, 0x7d0, comp);
    }
    constexpr std::uint32_t person_bl[3][2] = {{0x101b9840, 0x101b9860}, {0x101b9888, 0x101b98a8}, {0x101b98d0, 0x101b98f0}};
    for (unsigned n = 0; n < 3; ++n) {
        const auto id = c.u32(frame.at(ids + 4 * n));
        if (compare(c, std::int32_t(id), -1) == 0) continue;
        c.set({{3, c.u32(people_cell) + id * person_size}, {4, frame.at(name)}, {5, 0xc8}, {6, 1}});
        c.call(callee::person_name, person_bl[n][0] + 4);
        const auto again = c.u32(frame.at(ids + 4 * n));
        link(c, person_bl[n][1], sink, frame.at(name), 0x7db, c.u32(people_cell) + again * person_size);
    }
    compare(c, sbyte(checked));  // extsb. r0,r13
    if (sbyte(checked) != 0) link(c, 0x101b990c, sink, frame.at(score), 0x7d3, c.u32(frame.at(record + 0x20)));
}
}  // namespace cm::aot::manager_manager
