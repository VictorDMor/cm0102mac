#pragma once
// MANAGER_MANAGER.CPP setup block (manager_manager_setup.hpp): the cells, record offsets and small helpers its
// routines share. Offsets are the original's, named by the use the code shows.
#include "guest_abi.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include "manager_manager_detail.hpp"
#include <bit>
#include <cstdint>
#include <initializer_list>

namespace cm::aot::manager_manager::setup {
using guest::Cpu;

// TOC cells (`lwz rX,slot(r2)`): the cell's own word is the value (a pointer to the global or to a table).
namespace cell {
constexpr std::int32_t success = -0x7bac, message = -0x7ba8;  // the assert's flag byte and the shared text buffer
constexpr std::int32_t pool_string = -0x5368;                 // the unit's source-name pool (texts at +0x37, +0x4b, +0x58, +0x5e)
constexpr std::int32_t club_count = -0x7b50;                  // the word with the number of clubs
constexpr std::int32_t version = -0x7b74;                     // the word the save version is made from (0x10775550)
constexpr std::int32_t file_name_a = -0x5360, file_name_b = -0x5364;  // the two 17- and 16-byte name parts
constexpr std::int32_t people = -0x7be0, people_count = -0x7be4, clubs = -0x7be8, leagues = -0x7b5c, today = -0x7b80;
constexpr std::int32_t pool = -0x536c, floats = -0x5370;      // doubles; singles
}
// The module object: the table of club rows and the five lists it keeps.
namespace object {
constexpr std::uint32_t rows = 0, queue = 4, offers = 8, deals = 0xc, extras = 0x10, news = 0x14;
constexpr std::uint32_t row_size = 0x4c, old_row_size = 0x44;
}

inline std::uint32_t out(Cpu& c, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> args) {
    unsigned n = 3;
    for (const auto value : args) c.set(n++, value);
    c.call(target, back);
    return c.r(3);
}

// The shared assert report with the unit's three pool texts. `at` is the first of its four calls.
inline void report(Cpu& c, std::uint32_t at, std::uint32_t name, std::uint32_t extension, std::uint32_t line) {
    const auto pool = c.toc(cell::pool_string);
    guest::report_assertion(c, {.at = at, .file = pool + 0x37, .format = pool + 0x4b, .title = pool + 0x58,
                                .name = name, .extension = extension, .line = line});
}
}
