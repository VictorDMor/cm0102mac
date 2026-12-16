#pragma once
#include "call.hpp"
#include "assertion_adapter.hpp"
#include "formatted_output_adapter.hpp"
#include "graph_carbon_adapter.hpp"

namespace cm::aot::zipdir {

namespace slot {
inline constexpr std::int32_t file_error = -0x7bb8, running = -0x7bac, messages = -0x7ba8, strings = -0x3e30;
}

struct Alert {
    Word line, split_return, name = 0x40, extension = 0x38;
};

inline void format(Call& call, Word back) {
    auto& s = call.cpu.s;
    call.service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
        back, s.formatted_output_original, s.formatted_output_entry_original, s.formatted_output_original_resume,
        s.formatted_output_observer);
}

// The error path displays the source and line and returns to a caller
// that clears the running flag. Its two short strings live on that frame.
inline void alert(Call& call, Word pool, Word message, Alert site) {
    auto& c = call.cpu;
    c.set({{3, pool}, {6, c.sp() + site.name}, {7, c.sp() + site.extension}, {4, 0}, {5, 0}});
    call.owned<try_modern_assertion>(0x10739890, site.split_return);
    call.owned<try_modern_graph_carbon>(0x10768810, site.split_return + 4);
    c.set({{5, c.r(3)},
           {3, message},
           {4, pool + 0xb},
           {6, c.sp() + site.name},
           {7, c.sp() + site.extension},
           {8, site.line}});
    format(call, site.split_return + 0x20);
    c.set({{4, message}, {3, pool + 0x18}, {5, 0}});
    call.owned<try_modern_graph_carbon>(0x10769b60, site.split_return + 0x30);
}

inline Word failed_allocation(Call& call, Word pool, Word message, Alert site, Word result) {
    auto& c = call.cpu;
    alert(call, pool, message, site);
    c.set(4, c.toc(slot::running));
    c.set({{0, 0}, {3, result}});
    c.put8(c.r(4), 0);
    return result;
}

} // namespace cm::aot::zipdir
