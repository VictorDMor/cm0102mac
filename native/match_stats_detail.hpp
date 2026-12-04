#pragma once
// MATCH_STATS.CPP: what the unit's C++ files share: the unit's TOC cells, the callees it dispatches, and the assertion reports every
// routine starts with (the unit's own pool holds the file, format and title strings).
#include "guest_abi.hpp"
#include "match_stats.hpp"

namespace cm::aot::match_stats::detail {
using guest::Cpu;
namespace toc {
inline constexpr std::int32_t strings = -0x5174,        // the unit's text pool (assertion strings at +0x37 +0x47 +0x54, file names at +0x5a +0x63 +0x81)
    message_buffer = -0x7ba8, success_flag = -0x7bac,   // the assertion report's buffer and the shared success flag
    comparator = -0x5180;                               // the incidents' comparator's transition vector
}
namespace text {
inline constexpr std::uint32_t source_file = 0x37, format = 0x47, title = 0x54, folder = 0x5a, name = 0x63, mode = 0x81;
}
namespace routine {
inline constexpr std::uint32_t sort = 0x10768300, memory_fill = 0x10778300, seek = 0x10777f10, write = 0x10776360, close = 0x107766f0,
    folder_path = 0x10746280, open_file = 0x10739de0, human_check = 0x1014c2e0, events_summary = 0x10204710, database_flag = 0x100c7d00,
    weather = 0x10433410, income = 0x100f95e0, formation = 0x10111240, squad_check = 0x104ae570, squad_rating = 0x104add10,
    squad_register = 0x104ad840, abs_byte = 0x10775540, tactics_slot = 0x103b0a00, date_construct = 0x107156b0;
}

// The report every assertion site makes (guest_abi.hpp report_assertion): `at` is the site's first call, `name` and `extension` the
// frame offsets of its two buffers.
inline void report(Cpu& c, const guest::Frame& frame, std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line) {
    const auto pool = c.toc(toc::strings);
    guest::report_assertion(c, {at, pool + text::source_file, pool + text::format, pool + text::title, frame.at(name), frame.at(extension), line});
}
}
