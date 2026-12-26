#pragma once
#include "compat/runtime/native_call.hpp"
#include "assertion_adapter.hpp"
#include "formatted_output_adapter.hpp"

namespace cm::aot::compat {
struct AlertSite {
    std::uint32_t line, name, extension, split_return;
};
struct AlertText {
    std::uint32_t source, format, title;
};

// The caller clears the game's running flag if the dialog returns.
// Each site owns its two path buffers in the caller's actual frame.
inline void source_alert_from(NativeCall& call, auto pool, auto message, AlertSite site, AlertText text) {
    auto& c = call.cpu;
    auto& s = c.s;
    c.set({{3, pool() + text.source}, {4, 0}, {5, 0}, {6, c.sp() + site.name}, {7, c.sp() + site.extension}});
    call.owned<try_modern_assertion>(0x10739890, site.split_return);
    call.external(0x10768810, site.split_return + 4);
    c.set({{5, c.r(3)},
           {3, message()},
           {4, pool() + text.format},
           {6, c.sp() + site.name},
           {7, c.sp() + site.extension},
           {8, site.line}});
    call.service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
        site.split_return + 0x20, s.formatted_output_original, s.formatted_output_entry_original,
        s.formatted_output_original_resume, s.formatted_output_observer);
    c.set({{4, message()}, {3, pool() + text.title}, {5, 0}});
    call.external(0x10769b60, site.split_return + 0x30);
}

inline void source_alert(NativeCall& call, std::uint32_t pool, std::uint32_t message, AlertSite site, AlertText text) {
    source_alert_from(call, [=] { return pool; }, [=] { return message; }, site, text);
}

} // namespace cm::aot::compat
