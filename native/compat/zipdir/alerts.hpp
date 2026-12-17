#pragma once
#include "call.hpp"
#include "compat/runtime/source_alert.hpp"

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
    compat::source_alert(call, pool, message, {site.line, site.name, site.extension, site.split_return},
                         {0, 0xb, 0x18});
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
