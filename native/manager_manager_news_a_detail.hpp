#pragma once
// MANAGER_MANAGER.CPP news_a block: what the texts of the news messages share. Each text reads the fields of
// the message record (0x102cb570), formats into the shared buffer (0x10727890), hands the buffer to the output
// object (0x1074b830) and appends names to it (0x1074bab0, whose link row copies the stale register save area of
// the callees below it: the registers the original holds at each call are set the same way here).
#include "guest_abi.hpp"
#include "manager_manager_detail.hpp"
#include <cstdint>
#include <initializer_list>
#include <utility>

namespace cm::aot::manager_manager::news_a {
namespace toc_cell {
constexpr std::int32_t pool = -0x5368, text_buffer = -0x7bb8, clubs = -0x7be8, people = -0x7be0, person_count = -0x7be4;
}
namespace callee {
constexpr std::uint32_t field = 0x102cb570, formatter = 0x10727890, to_object = 0x1074b830, name_to_object = 0x1074bab0,
                        copy_text = 0x1077b720, nation_name = 0x10168a00, person_name = 0x100cb590, person_shown = 0x100cbde0,
                        club_flag = 0x100c7d00;
}
// The club record (0x248 each) and the person row (0x70 each) the texts read.
constexpr std::uint32_t club_stride = 0x248, person_stride = 0x70;
namespace club {
constexpr std::uint32_t nation = 0x2c, name = 0x1ee, short_name = 0x221, short_class = 0x23b, name_class = 0x242;
}
// The tags 0x1074bab0 gets for the kind of name it appends.
constexpr std::uint32_t tag_club = 0x7d5, tag_person = 0x7da, tag_person_alt = 0x7d7;

using Pairs = std::initializer_list<std::pair<unsigned, std::uint32_t>>;
inline std::uint32_t word(std::int32_t value) { return std::uint32_t(value); }
inline std::uint32_t sext16(std::uint32_t value) { return std::uint32_t(std::int32_t(std::int16_t(value))); }

class Text {
public:
    Text(guest::Cpu& cpu, std::uint32_t message, std::uint32_t out)
        : c(cpu), message(message), out(out), pool(cpu.toc(toc_cell::pool)), text(cpu.toc(toc_cell::text_buffer)),
          clubs_cell(cpu.toc(toc_cell::clubs)), people_cell(cpu.toc(toc_cell::people)) {}
    // 0x102cb570: the message's field `index`; `bl` is the address of the original's call.
    std::uint32_t field(std::uint32_t bl, std::uint32_t index) {
        c.set({{3, message}, {4, index}});
        call(callee::field, bl + 4);
        return c.r(3);
    }
    // 0x10727890 into the shared buffer, the format at pool + `offset`, then the argument registers.
    void say(std::uint32_t bl, std::uint32_t offset, Pairs args = {}) { say_into(text, bl, offset, args); }
    void say_into(std::uint32_t buffer, std::uint32_t bl, std::uint32_t offset, Pairs args = {}) {
        c.set({{3, buffer}, {4, pool + offset}});
        c.set(args);
        call(callee::formatter, bl + 4);
    }
    void to_object(std::uint32_t bl) {
        c.set({{3, out}, {4, text}});
        call(callee::to_object, bl + 4);
    }
    // 0x1074bab0: `name` appended with `tag`; r6 is the record the original keeps in it.
    void name_to_object(std::uint32_t bl, std::uint32_t name, std::uint32_t tag, std::uint32_t record) {
        c.set({{3, out}, {4, name}, {5, tag}, {6, record}});
        call(callee::name_to_object, bl + 4);
    }
    // 0x100cb590: the person's name (three name ids, the person's index) into a 400-byte buffer, in `style`.
    void person_name(std::uint32_t bl, std::uint32_t first, std::uint32_t middle, std::uint32_t last, std::uint32_t buffer,
                     std::uint32_t style, std::uint32_t person) {
        c.set({{3, first}, {4, middle}, {5, last}, {9, person}, {6, buffer}, {7, 0x190}, {8, style}});
        call(callee::person_name, bl + 4);
    }
    // 0x100cbde0: whether the person's name is shown (the person row, the three name ids).
    bool person_shown(std::uint32_t bl, std::uint32_t row, std::uint32_t first, std::uint32_t middle, std::uint32_t last) {
        c.set({{3, row}, {4, first}, {5, middle}, {6, last}, {7, 0}});
        call(callee::person_shown, bl + 4);
        return std::int8_t(c.r(3)) != 0;
    }
    // 0x100c7d00: the club a flag test singles out (its nation's name stands for it).
    bool club_flagged(std::uint32_t bl, std::uint32_t club) {
        c.set(3, club);
        call(callee::club_flag, bl + 4);
        return std::int8_t(c.r(3)) != 0;
    }
    // The original's `bl` to `target`, returning to `back`.
    void call(std::uint32_t target, std::uint32_t back) {
        c.call(target, back);
    }
    std::uint32_t club_at(std::uint32_t index) const { return c.u32(clubs_cell) + index * club_stride; }
    std::uint32_t person_at(std::uint32_t index) const { return c.u32(people_cell) + index * person_stride; }
    guest::Cpu& c;
    std::uint32_t message, out, pool, text, clubs_cell, people_cell;
};
}
