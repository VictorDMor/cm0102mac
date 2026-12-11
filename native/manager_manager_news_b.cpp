// MANAGER_MANAGER.CPP news_b block (manager_manager_news_b.hpp), native-first: the texts of five news items the news
// item's text builder (0x102be040) calls, and the club phrase 0x1019d320 one of them shares with 0x101b76b0.
//
// Values live in native locals; the guest ABI appears only at the calls out of the block (the formatter 0x10727890 is
// varargs, so each of r3-r10 the original sets for a call is set here; the registers it leaves alone stay as the callee
// before left them). The formatter's text goes to the output object (0x1074b830) and the names are linked with
// 0x1074bab0, whose 0xd0-byte row copies the register save area of the callees below it: the non-volatile registers
// the original holds at each call are set the same way. 0x1019d320's frame is the one stack reader the module's audit
// lists (its leftover bytes are read by the import bridge 0x10bf7bbc), so its frame is the original's.
#include "manager_manager_news_b.hpp"
#include "guest_values.hpp"
#include "manager_manager_detail.hpp"
#include "native_fp.hpp"
#include <bit>
#include <initializer_list>
#include <utility>

namespace cm::aot::manager_manager {
using guest::Cpu;
using guest::Frame;
using guest::compare;
using guest::compare_logical;
using guest::keep;
namespace {
namespace callee {
constexpr std::uint32_t formatter = 0x10727890, to_object = 0x1074b830, name_to_object = 0x1074bab0, field = 0x102cb570,
                        nation_text = 0x10168a00, assert_text = 0x1077b720, club_flag = 0x100c7d00,
                        club_state = 0x100ce250, three_words = 0x100cb590, person_shown = 0x100cbde0,
                        virtual_glue = 0x10781320, big_split = 0x10009f20, big_text = 0x1000b410;
}
namespace cell {
constexpr std::int32_t clubs = -0x7be8, people = -0x7be0, competitions = -0x7bbc, scales = -0x536c, leagues = -0x7b5c,
                       cups = -0x7a70;
}
namespace club {
constexpr std::uint32_t nation = 0x2c, league = 0x30, strength = 0x1ec, name = 0x1ee, second_name = 0x221,
                        second_class = 0x23b, name_class = 0x242, size = 0x248;
}
namespace competition {
constexpr std::uint32_t class_byte = 0x67, short_class = 0x6a, name = 0x4d, short_name = 0x1a, size = 0x6c;
}
namespace tag { constexpr std::uint32_t club = 0x7d5, competition = 0x7d0, person = 0x7db; }

std::uint32_t sext16(std::uint32_t half) { return std::uint32_t(std::int32_t(std::int16_t(half))); }
std::int32_t sbyte(std::uint32_t byte) { return std::int32_t(std::int8_t(byte)); }

// The calls every text makes. `bl` is the address of the original's `bl`, the call returns to the next instruction.
class Text {
public:
    explicit Text(Cpu& cpu) : c(cpu), pool(cpu.toc(slots::pool)) {}
    std::uint32_t field(std::uint32_t message, std::uint32_t index, std::uint32_t bl) {
        c.set({{3, message}, {4, index}});
        c.call(callee::field, bl + 4);
        return c.r(3);
    }
    // The formatter with its format at pool + `offset` (the original's addis/addi pair), r3 the destination and `args`
    // from r5 on.
    void say(std::uint32_t bl, std::uint32_t text, std::uint32_t offset,
             std::initializer_list<std::pair<unsigned, std::uint32_t>> args = {}) {
        c.set({{3, text}, {4, pool + offset}});
        c.set(args);
        c.call(callee::formatter, bl + 4);
    }
    void to_object(std::uint32_t bl, std::uint32_t sink, std::uint32_t text) {
        c.set({{3, sink}, {4, text}});
        c.call(callee::to_object, bl + 4);
    }
    // The name linked with its tag; r6 is the record the original keeps in it.
    void link(std::uint32_t bl, std::uint32_t sink, std::uint32_t name, std::uint32_t kind, std::uint32_t record) {
        c.set({{3, sink}, {4, name}, {5, kind}, {6, record}});
        c.call(callee::name_to_object, bl + 4);
    }
    std::uint32_t club_at(std::uint32_t offset) const { return c.u32(c.toc(cell::clubs)) + offset; }
    Cpu& c;
    std::uint32_t pool;
};

// One leaf of 0x1019d320's tree: the formatter at the format offset and the return address after its `bl`.
struct Leaf {
    std::uint32_t offset, back;
};
// The six texts a group of 0x1019d320 picks among by the flags 0x400, 0x100 and 0x800.
struct Group {
    Leaf plain, with_800, with_100, with_100_800, with_400, with_400_800;
};
constexpr Group group_4 = {{0x12369, 0x1019d894}, {0x122c5, 0x1019d870}, {0x12243, 0x1019d844}, {0x12180, 0x1019d820}, {0x12100, 0x1019d7ec}, {0x1203f, 0x1019d7c8}};
constexpr Group group_8 = {{0x126e0, 0x1019d99c}, {0x12644, 0x1019d978}, {0x125c1, 0x1019d94c}, {0x12506, 0x1019d928}, {0x12485, 0x1019d8f4}, {0x123cc, 0x1019d8d0}};
constexpr Group group_40 = {{0x12ab6, 0x1019daa4}, {0x129ff, 0x1019da80}, {0x12971, 0x1019da54}, {0x128ab, 0x1019da30}, {0x12818, 0x1019d9fc}, {0x12744, 0x1019d9d8}};
constexpr Group group_10 = {{0x12e62, 0x1019dbac}, {0x12db7, 0x1019db88}, {0x12d35, 0x1019db5c}, {0x12c7b, 0x1019db38}, {0x12bf4, 0x1019db04}, {0x12b2c, 0x1019dae0}};
constexpr Group group_20 = {{0x1322f, 0x1019dcb4}, {0x1317b, 0x1019dc90}, {0x130f0, 0x1019dc64}, {0x1302d, 0x1019dc40}, {0x12f9d, 0x1019dc0c}, {0x12ecc, 0x1019dbe8}};
}  // namespace

// 0x1019d320. Frame 0x50 (r29-r31 saved, LR at +8). The callers read r9 and r10 after it (register_contract.py): they
// are what the formatter leaves.
void club_phrase(Cpu& c, std::uint32_t, std::uint32_t club, std::uint32_t flags, std::uint32_t buffer, std::uint32_t) {
    Frame frame(c, 0x1019d320, 0x50, {.first_gpr = 29});
    Text n(c);
    const auto leagues = c.toc(cell::leagues), cups = c.toc(cell::cups);
    keep(c, {{29, n.pool}, {30, buffer}, {31, club}});
    c.set({{4, leagues}, {5, cups}});
    c.put8(buffer, 0);
    const auto f = std::int32_t(std::int16_t(flags));
    // rlwinm. r3,r0,0,k,k: the flag's bit, tested into cr0.
    const auto bit = [&](std::uint32_t mask) {
        compare(c, f & std::int32_t(mask));
        return (f & std::int32_t(mask)) != 0;
    };
    const auto leaf = [&](const Leaf& l) {
        const auto type = sext8(c.u8(club + club::name_class));
        n.say(l.back - 4, buffer, l.offset, {{5, type}, {6, type}, {7, club + club::name}});
    };
    // The nation's league is the home league (or there is none to tell otherwise).
    const auto home = [&] {
        const auto nation = c.u32(club + club::nation);
        if (compare_logical(c, nation) == 0) return true;
        const auto link = c.u32(nation + 0x74);
        if (compare_logical(c, link) == 0) return true;
        const auto here = c.u32(link + 8), home_id = c.u32(cups);
        compare(c, std::int32_t(here), std::int32_t(home_id));
        return here == home_id;
    };
    // The club's league answers a virtual method (+0xa0 of its object).
    const auto league_answers = [&](std::uint32_t back) {
        const auto league = c.u32(club + club::league);
        if (compare_logical(c, league) == 0) return false;
        const auto object = c.u32(c.u32(leagues) + c.u32(league) * 4);
        c.set({{3, object}, {12, c.u32(c.u32(object) + 0xa0)}});
        c.call(callee::virtual_glue, back);
        c.set(2, c.u32(frame.at(0x14)));
        compare(c, sbyte(c.r(3)));
        return sbyte(c.r(3)) != 0;
    };
    const auto by_three = [&](const Group& g) {
        if (!bit(0x400)) {
            if (!bit(0x100)) return leaf(bit(0x800) ? g.with_800 : g.plain);
            return leaf(bit(0x800) ? g.with_100_800 : g.with_100);
        }
        leaf(bit(0x800) ? g.with_400_800 : g.with_400);
    };

    if (!bit(1)) {
        if (!bit(2)) {
            if (!bit(4)) {
                if (!bit(8)) {
                    if (!bit(0x40)) {
                        if (!bit(0x10)) {
                            if (!bit(0x20)) return leaf({0x132a2, 0x1019dcd8});
                            return by_three(group_20);
                        }
                        return by_three(group_10);
                    }
                    return by_three(group_40);
                }
                return by_three(group_8);
            }
            return by_three(group_4);
        }
        // Bit 2: with 0x400 or 0x100 the text is by 0x800 alone; otherwise by 0x800 and the league's answer.
        if (bit(0x400) || bit(0x100)) return leaf(bit(0x800) ? Leaf{0x11cd7, 0x1019d668} : Leaf{0x11d7c, 0x1019d68c});
        if (!bit(0x800)) return leaf(league_answers(0x1019d73c) ? Leaf{0x11f52, 0x1019d768} : Leaf{0x11fc7, 0x1019d78c});
        return leaf(league_answers(0x1019d6c0) ? Leaf{0x11ddd, 0x1019d6ec} : Leaf{0x11e96, 0x1019d710});
    }
    // Bit 0: two texts per case, the first when the nation is the home one.
    if (!bit(0x400)) {
        if (!bit(0x100)) {
            if (!bit(0x800)) return leaf(home() ? Leaf{0x11c34, 0x1019d600} : Leaf{0x11c84, 0x1019d624});
            return leaf(home() ? Leaf{0x11b3d, 0x1019d590} : Leaf{0x11bb7, 0x1019d5b4});
        }
        if (!bit(0x800)) return leaf(home() ? Leaf{0x11a74, 0x1019d518} : Leaf{0x11ad5, 0x1019d53c});
        return leaf(home() ? Leaf{0x11923, 0x1019d4a8} : Leaf{0x119c8, 0x1019d4cc});
    }
    if (!bit(0x800)) return leaf(home() ? Leaf{0x11808, 0x1019d428} : Leaf{0x1188d, 0x1019d44c});
    leaf(home() ? Leaf{0x11665, 0x1019d3b8} : Leaf{0x1172e, 0x1019d3dc});
}

// 0x101b8fb0. Frame 0x310 (r23-r31 saved with stmw, LR at +8).
void club_person_text(Cpu& c, std::uint32_t, std::uint32_t message, std::uint32_t flag, std::uint32_t sink) {
    Frame frame(c, 0x101b8fb0, 0x310, {.first_gpr = 23});
    Text n(c);
    const auto clubs_cell = c.toc(cell::clubs), people_cell = c.toc(cell::people);
    keep(c, {{23, message}, {27, clubs_cell}, {28, people_cell}, {29, n.pool}, {31, sink}});
    const auto text = frame.at(0xe8), buffer = frame.at(0x38);
    compare(c, sbyte(flag));  // extsb. r0,r5
    if (sbyte(flag) == 0) {
        n.say(0x101b8fe8, text, 0x19fda);
        n.to_object(0x101b8ff4, sink, text);
        return;
    }
    const auto club_index = n.field(message, 0, 0x101b9004);
    c.set(30, club_index);
    const auto person = n.field(message, 1, 0x101b9014);
    c.set(26, person);
    const auto first = n.field(message, 2, 0x101b9028);
    c.set(25, first);
    const auto second = n.field(message, 3, 0x101b903c);
    c.set(24, second);
    const auto third = n.field(message, 4, 0x101b9050);
    c.set(23, third);
    c.set({{3, first}, {4, second}, {5, third}, {6, buffer}, {7, 400}, {8, 1}, {9, person}});
    c.call(callee::three_words, 0x101b907c);
    const auto club_offset = club_index * club::size;
    c.set(30, club_offset);
    const auto record = n.club_at(club_offset);
    const auto type = sext8(c.u8(record + club::name_class));
    n.say(0x101b90b0, text, 0x19fec, {{5, type}, {6, type}, {7, 0x64}, {8, record + club::name}, {9, buffer}});
    n.to_object(0x101b90bc, sink, text);
    const auto again = n.club_at(club_offset);
    n.link(0x101b90d4, sink, again + club::name, tag::club, again);
    const auto person_offset = person * 0x70;
    c.set(27, person_offset);
    const auto person_record = c.u32(people_cell) + person_offset;
    c.set({{3, person_record}, {4, first}, {5, second}, {6, third}, {7, 0}});
    c.call(callee::person_shown, 0x101b90f8);
    compare(c, sbyte(c.r(3)));  // extsb. r0,r3
    if (sbyte(c.r(3)) != 0) n.link(0x101b9114, sink, buffer, tag::person, c.u32(people_cell) + person_offset);
}

// 0x101b8c10. Frame 0x2c0 (r23-r31 saved with stmw, LR at +8).
void club_kind_text(Cpu& c, std::uint32_t, std::uint32_t message, std::uint32_t flag, std::uint32_t sink) {
    Frame frame(c, 0x101b8c10, 0x2c0, {.first_gpr = 23});
    Text n(c);
    const auto clubs_cell = c.toc(cell::clubs), comps_cell = c.toc(cell::competitions);
    keep(c, {{23, flag}, {24, message}, {26, clubs_cell}, {27, n.pool}, {30, sink}, {31, comps_cell}});
    const auto nation_buffer = frame.at(0x38), text = frame.at(0x9c);
    const auto club_index = n.field(message, 0, 0x101b8c40);
    c.set(28, club_index);
    const auto comp_index = n.field(message, 1, 0x101b8c50);
    c.set(29, comp_index);
    const auto kind_word = n.field(message, 2, 0x101b8c60);
    const auto club_offset = club_index * club::size, comp_offset = comp_index * competition::size;
    const auto kind = std::int32_t(sext8(kind_word));
    c.set({{28, club_offset}, {29, comp_offset}, {24, std::uint32_t(kind)}});
    const auto nation = c.u32(c.u32(clubs_cell) + club_offset + club::nation);
    const auto comp = c.u32(comps_cell) + comp_offset;
    c.set(25, comp);
    if (compare_logical(c, nation) != 0) {
        c.set({{3, nation}, {4, nation_buffer}, {5, 100}, {6, 9}});
        c.call(callee::nation_text, 0x101b8c9c);
    } else {
        c.set({{3, nation_buffer}, {4, n.pool + 0xffc0}, {5, n.pool + 0x158f7}});
        c.call(callee::assert_text, 0x101b8cb8);
    }
    compare(c, sbyte(flag));  // extsb. r0,r23
    if (sbyte(flag) == 0) {
        n.say(0x101b8cd8, text, 0x19ba5, {{5, 100}, {6, 100}, {7, nation_buffer}});
    } else {
        const auto type = sext8(c.u8(comp + competition::short_class));
        const auto say = [&](std::uint32_t bl, std::uint32_t offset) {
            n.say(bl, text, offset, {{5, 100}, {6, 100}, {7, type}, {8, type}, {9, nation_buffer}, {10, comp + competition::short_name}});
        };
        compare(c, kind, 3);
        if (kind == 3) say(0x101b8d10, 0x19be4);
        else if (compare(c, kind, 2), kind == 2) say(0x101b8d48, 0x19c89);
        else if (compare(c, kind), kind == 0) say(0x101b8d80, 0x19d31);
        else if (compare(c, kind, -1), kind == -1) say(0x101b8db8, 0x19dd6);
        else if (compare(c, kind, -2), kind == -2) say(0x101b8df0, 0x19e85);
        else say(0x101b8e20, 0x19f2d);
    }
    n.to_object(0x101b8e2c, sink, text);
    n.link(0x101b8e44, sink, nation_buffer, tag::club, n.club_at(club_offset));
    const auto record = c.u32(comps_cell) + comp_offset;
    n.link(0x101b8e5c, sink, record + competition::short_name, tag::competition, record);
}

// 0x101b70b0. Frame 0x15e0 (r25-r31 saved with stmw, LR at +8).
void club_code_text(Cpu& c, std::uint32_t, std::uint32_t message, std::uint32_t flag, std::uint32_t sink) {
    Frame frame(c, 0x101b70b0, 0x15e0, {.first_gpr = 25});
    Text n(c);
    const auto clubs_cell = c.toc(cell::clubs), comps_cell = c.toc(cell::competitions);
    keep(c, {{25, flag}, {26, n.pool}, {27, clubs_cell}, {29, sink}, {30, comps_cell}, {31, message}});
    const auto text = frame.at(0x22c), buffer = frame.at(0x38);
    const auto club_index = n.field(message, 0, 0x101b70e0);
    compare(c, sbyte(flag));  // extsb. r0,r25
    c.set(28, club_index);
    if (sbyte(flag) == 0) {
        n.say(0x101b70fc, text, 0x1898e);
        n.to_object(0x101b7108, sink, text);
        return;
    }
    const auto code = sext16(n.field(message, 1, 0x101b7118));
    c.set(25, code);
    const auto subject = n.field(message, 2, 0x101b7128);
    const auto club_offset = club_index * club::size;
    c.set({{28, club_offset}, {31, subject}});
    const auto nation = c.u32(c.u32(clubs_cell) + club_offset + club::nation);
    if (compare_logical(c, nation) != 0) {
        c.set({{3, nation}, {4, buffer}, {5, 500}, {6, 9}});
        c.call(callee::nation_text, 0x101b7158);
    }
    // The text of a competition (the subject indexes the table) with its class byte and name.
    const auto competition_text = [&](std::uint32_t bl, std::uint32_t offset) {
        const auto record = c.u32(comps_cell) + subject * competition::size;
        const auto type = sext8(c.u8(record + competition::class_byte));
        n.say(bl, text, offset, {{5, 100}, {6, 100}, {7, type}, {8, type}, {9, buffer}, {10, record + competition::name}});
    };
    // No competition (subject -1): the club's own text, by 0x100ce250.
    const auto club_text = [&](std::uint32_t state_bl, std::uint32_t flagged_bl, std::uint32_t plain_bl) {
        c.set(3, n.club_at(club_offset));
        c.call(callee::club_state, state_bl + 4);
        compare(c, sbyte(c.r(3)));  // extsb. r0,r3
        if (sbyte(c.r(3)) != 0) n.say(flagged_bl, text, 0x189b9, {{5, 100}, {6, 100}, {7, buffer}});
        else n.say(plain_bl, text, 0x18a48, {{5, 100}, {6, 100}, {7, buffer}});
    };
    const auto zero_or_other = [&](std::uint32_t state_bl, std::uint32_t flagged_bl, std::uint32_t plain_bl,
                                   std::uint32_t person_bl) {
        compare(c, std::int32_t(subject), -1);
        if (subject == 0xffffffffu) club_text(state_bl, flagged_bl, plain_bl);
        else competition_text(person_bl, 0x18ada);
    };
    const auto s = std::int32_t(code);
    const auto cmp = [&](std::int32_t k) { return compare(c, s, k); };
    const auto default_case = [&] { zero_or_other(0x101b74dc, 0x101b7500, 0x101b7520, 0x101b7560); };
    // The code 0 (the one value of 0..0x13 the text of a club alone is for) is asked about the competition first.
    const auto zero_case = [&] { zero_or_other(0x101b71d4, 0x101b71f8, 0x101b7218, 0x101b7258); };
    // -2: the league table's object answers a record (a competition's, with its class byte and name) or nothing.
    const auto league_case = [&] {
        const auto object = c.u32(c.u32(c.toc(cell::leagues)) + subject * 4);
        std::uint32_t answer = 0;
        if (compare_logical(c, object) != 0) {
            c.set({{3, object}, {12, c.u32(c.u32(object) + 0x80)}});
            c.call(callee::virtual_glue, 0x101b72c4);
            c.set(2, c.u32(frame.at(0x14)));
            answer = c.r(3);
            c.set(5, answer);
        } else {
            c.set(5, 0);
        }
        if (compare_logical(c, answer) == 0) return competition_text(0x101b7314, 0x18bf2);
        const auto type = sext8(c.u8(answer + competition::class_byte));
        n.say(0x101b7344, text, 0x18c81, {{5, 100}, {6, 100}, {7, type}, {8, type}, {9, buffer}, {10, answer + competition::name}});
    };
    if (const auto above = cmp(0x78); above == 0) {
        competition_text(0x101b7444, 0x18ed8);
    } else if (above > 0) {
        if (const auto high = cmp(0x8c); high == 0) competition_text(0x101b7484, 0x18f72);
        else if (high > 0) {
            if (cmp(0x96) == 0) competition_text(0x101b74c4, 0x1900e);
            else default_case();
        } else if (cmp(0x82) == 0) competition_text(0x101b7484, 0x18f72);
        else default_case();
    } else if (const auto minus_one = cmp(-1); minus_one == 0) {
        competition_text(0x101b7298, 0x18b6c);
    } else if (minus_one > 0) {
        if (const auto twenty = cmp(0x14); twenty == 0) competition_text(0x101b7404, 0x18e40);
        else if (twenty > 0) default_case();
        else if (cmp(1) >= 0) default_case();
        else zero_case();
    } else if (const auto three = cmp(-3); three == 0) {
        competition_text(0x101b7384, 0x18d0f);
    } else if (three > 0) {
        league_case();
    } else if (cmp(-4) >= 0) {
        competition_text(0x101b73c4, 0x18d9e);
    } else {
        default_case();
    }
    n.to_object(0x101b756c, sink, text);
    const auto record = n.club_at(club_offset);
    n.link(0x101b7584, sink, buffer, tag::club, record);
    const auto comp = c.u32(comps_cell) + subject * competition::size;
    n.link(0x101b75a0, sink, comp + competition::name, tag::competition, comp);
}

namespace {
// The texts 0x101b7de0 picks for a club by the kind byte once the club's flag (0x100c7d00) is set: where each sits and
// the format offsets of the three outcomes (the plain text of an unflagged club; the text of a flagged club by 0x100ce250 and
// by whether it has a nation, the nation's text then being in the frame).
struct Variant {
    std::uint32_t flag_bl, plain_offset, plain_bl;
    std::uint32_t state_bl, quiet_offset, quiet_nation_bl, quiet_bare_bl;
    std::uint32_t loud_offset, loud_nation_bl, loud_bare_bl;
};
constexpr Variant first_kind = {0x101b7ee8, 0, 0, 0x101b7efc, 0x191da, 0x101b7f34, 0x101b7f58, 0x1926a, 0x101b7fa0, 0x101b7fd4};
constexpr Variant second_kind = {0x101b8164, 0x19936, 0x101b8280, 0x101b8178, 0x19799, 0x101b81b0, 0x101b81d4, 0x1984c, 0x101b821c, 0x101b8250};
constexpr Variant other_kind = {0x101b8290, 0x19b3c, 0x101b83ac, 0x101b82a4, 0x1999f, 0x101b82dc, 0x101b8300, 0x19a52, 0x101b8348, 0x101b837c};
}  // namespace

// 0x101b7de0. Frame 0x1c30 (r22-r31 saved with stmw, LR at +8).
void club_message_text(Cpu& c, std::uint32_t object, std::uint32_t message, std::uint32_t flag, std::uint32_t sink) {
    Frame frame(c, 0x101b7de0, 0x1c30, {.first_gpr = 22});
    Text n(c);
    const auto scales = c.toc(cell::scales), clubs_cell = c.toc(cell::clubs);
    keep(c, {{24, object}, {25, scales}, {28, n.pool}, {29, sink}, {30, clubs_cell}, {31, message}});
    const auto text = frame.at(0x870), name = frame.at(0x3c), phrase = frame.at(0x294), figure = frame.at(0xa0);
    compare(c, sbyte(flag));  // extsb. r0,r5
    if (sbyte(flag) == 0) {
        const auto index = n.field(message, 0, 0x101b7e18);
        const auto offset = index * club::size;
        c.set(24, offset);
        const auto record = n.club_at(offset);
        const auto type = sext8(c.u8(record + club::second_class));
        n.say(0x101b7e48, text, 0x19195, {{5, type}, {6, type}, {7, record + club::second_name}});
        const auto again = n.club_at(offset);
        n.link(0x101b7e60, sink, again + club::name, tag::club, again);
        n.to_object(0x101b83d0, sink, text);
        return;
    }
    const auto first = n.field(message, 0, 0x101b7e70);
    c.set(27, first);
    const auto kind = sext8(n.field(message, 1, 0x101b7e80));
    c.set(23, kind);
    const auto value = n.field(message, 2, 0x101b7e90);
    c.set(26, value);
    const auto flags = sext16(n.field(message, 3, 0x101b7ea0));
    c.set(22, flags);
    const auto fourth = n.field(message, 4, 0x101b7eb0);
    const auto offset = first * club::size;
    c.set({{31, offset}, {27, fourth}});
    c.set({{3, c.u32(n.club_at(offset) + club::nation)}, {4, name}, {5, 100}, {6, 9}});
    c.call(callee::nation_text, 0x101b7ed8);
    compare(c, std::int32_t(kind));  // extsb. r0,r23

    // The texts of a flagged club (0x100c7d00 answered nonzero): by 0x100ce250 and by whether the club has a nation.
    const auto flagged = [&](const Variant& v) {
        c.set(3, n.club_at(offset));
        c.call(callee::club_state, v.state_bl + 4);
        compare(c, sbyte(c.r(3)));  // extsb. r0,r3
        const auto record = n.club_at(offset);
        const auto has_nation = compare_logical(c, c.u32(record + club::nation)) != 0;
        if (sbyte(c.r(3)) == 0) {
            n.say(has_nation ? v.quiet_nation_bl : v.quiet_bare_bl, text, v.quiet_offset,
                  {{5, 100}, {6, 100}, {7, has_nation ? name : record + club::name}});
        } else {
            const auto type = sext8(c.u8(record + club::name_class));
            n.say(has_nation ? v.loud_nation_bl : v.loud_bare_bl, text, v.loud_offset,
                  {{5, 100}, {6, 100}, {7, type}, {8, type}, {9, has_nation ? name : record + club::name},
                   {10, record + club::name}});
        }
    };
    const auto plain = [&](const Variant& v) {
        const auto record = n.club_at(offset);
        const auto type = sext8(c.u8(record + club::name_class));
        n.say(v.plain_bl, text, v.plain_offset, {{5, type}, {6, type}, {7, record + club::name}});
    };
    const auto by_club_flag = [&](const Variant& v) {
        c.set(3, n.club_at(offset));
        c.call(callee::club_flag, v.flag_bl + 4);
        compare(c, sbyte(c.r(3)));  // extsb. r0,r3
        if (sbyte(c.r(3)) == 0) plain(v);
        else flagged(v);
    };

    if (kind == 0) {
        c.set(3, n.club_at(offset));
        c.call(callee::club_flag, first_kind.flag_bl + 4);
        compare(c, sbyte(c.r(3)));
        if (sbyte(c.r(3)) != 0) {
            flagged(first_kind);
        } else {
            const auto record = n.club_at(offset);
            guest::enter(c, 0x101b7ff8, {object, record, flags, phrase, 0x1388});
            club_phrase(c, object, record, flags, phrase, 0x1388);
            // The value against the club's strength squared: (value - 2^52 - 2^31 bias) <= slope * strength^2 + base.
            const auto base = n.club_at(offset);
            const auto widen = [&](std::uint32_t word) {
                return std::bit_cast<double>((std::uint64_t(0x43300000) << 32) | (word ^ 0x80000000u));
            };
            const double bias = c.f64(scales + 0x38), slope = c.f64(scales + 0x70), constant = c.f64(scales + 0x2b8);
            const auto strength = std::int32_t(c.i16(base + club::strength));
            const double above = widen(value) - bias;
            const double square = widen(std::uint32_t(strength * strength)) - bias;
            native_fp::Arithmetic fp(c);
            const double limit = fp.multiply_add<0x101b8040>(slope, square, constant);
            const auto type = sext8(c.u8(base + club::name_class));
            if (above > limit) {
                c.put32(frame.at(0x38), value);
                c.set({{3, frame.at(0x38)}, {4, 4}});
                c.call(callee::big_split, 0x101b805c);
                const auto high = c.r(3), low = c.r(4);
                c.set({{3, figure}, {4, 0x3e8}, {5, high}, {6, low}, {7, 4}});
                c.call(callee::big_text, 0x101b8074);
                compare(c, std::int32_t(fourth));  // cmpwi r27,0
                const auto record2 = n.club_at(offset);
                const auto type2 = sext8(c.u8(record2 + club::name_class));
                n.say(fourth != 0 ? 0x101b80ac : 0x101b80e4, text, fourth != 0 ? 0x19331 : 0x19465,
                      {{5, type2}, {6, type2}, {7, record2 + club::name}, {8, phrase}, {9, figure}});
            } else {
                compare(c, std::int32_t(value), 0xc350);
                const bool low = std::int32_t(value) <= 0xc350;
                n.say(low ? 0x101b814c : 0x101b8120, text, low ? 0x196d5 : 0x195b1,
                      {{5, type}, {6, type}, {7, base + club::name}, {8, phrase}});
            }
        }
    } else if (compare(c, std::int32_t(kind), 1), kind == 1) {
        by_club_flag(second_kind);
    } else {
        by_club_flag(other_kind);
    }
    const auto record = n.club_at(offset);
    n.link(0x101b83c4, sink, record + club::name, tag::club, record);
    n.to_object(0x101b83d0, sink, text);
}
}  // namespace cm::aot::manager_manager
