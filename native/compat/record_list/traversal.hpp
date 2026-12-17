#pragma once
#include "layout.hpp"

namespace cm::aot {
namespace guest {
class Cpu;
}
namespace record_list {
inline constexpr Word next_entry = 0x10738e00;
// One cursor step with the original caller's link. Probes, selectors
// and observable accesses retain the complete dispatch boundary.
Word next_item(guest::Cpu&, Word list, Word back);
} // namespace record_list
} // namespace cm::aot
