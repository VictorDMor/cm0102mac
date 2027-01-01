#pragma once
#include "compat/runtime/source_alert.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::compat {
struct ReadAlertText {
    std::uint32_t format, detail, title, description;
};

// Monthly awards and ratings use two localized buffers after formatting
// the path, source line and file-specific diagnostic. Their callers retain
// the title, description, work buffer and source pool in r29, r28, r30, r31.
inline void archive_read_alert(NativeCall& call, AlertSite site, ReadAlertText text) {
    auto& c = call.cpu;
    auto& s = c.s;
    const auto source = c.r(31), back = site.split_return;
    c.set({{3, source}, {4, 0}, {5, 0}, {6, c.sp() + site.name}, {7, c.sp() + site.extension}});
    call.owned<try_modern_assertion>(0x10739890, back);
    call.external(0x10768810, back + 4);
    c.set({{5, c.r(3)}, {3, c.r(30)}, {4, source + text.format}, {6, c.sp() + site.name},
           {7, c.sp() + site.extension}, {9, source + text.detail}, {8, site.line}});
    call.service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
        back + 0x24, s.formatted_output_original, s.formatted_output_entry_original,
        s.formatted_output_original_resume, s.formatted_output_observer);
    c.set({{3, c.r(29)}, {4, source + text.title}});
    call.owned<try_modern_localization_format>(0x10727890, back + 0x30);
    c.set({{3, c.r(28)}, {5, c.r(30)}, {4, source + text.description}});
    call.owned<try_modern_localization_format>(0x10727890, back + 0x40);
    c.set({{3, c.r(29)}, {4, c.r(28)}, {5, 0}});
    call.external(0x10769b60, back + 0x50);
}
} // namespace cm::aot::compat
