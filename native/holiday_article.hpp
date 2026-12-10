#pragma once
#include "guest_abi.hpp"

namespace cm::aot::holiday_article {
std::uint32_t report_id(guest::Cpu&, std::uint32_t item);
bool publish(guest::Cpu&, std::uint32_t manager, std::uint32_t id);
// The standard renderer has already cleared the text object here.
bool render(guest::Cpu&, std::uint32_t item, std::uint32_t output, bool detail);
// The pager (when the report has more than one page) sits at the story pane's left edge (110 at 800x600).
bool prepare_page(guest::Cpu&, std::uint32_t item, std::uint32_t output,
                  std::uint32_t screens, unsigned toolbar_y, unsigned text_width, unsigned pane_left);
bool change_page(guest::Cpu&, std::uint32_t item, int action, std::uint32_t screens);
}
