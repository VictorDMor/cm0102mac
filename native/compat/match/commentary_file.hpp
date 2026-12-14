#pragma once
#include "event_call.hpp"
#include "event_layout.hpp"
#include "formatted_output_adapter.hpp"
#include "stream_buffer_adapter.hpp"
#include <optional>

namespace cm::aot::match_event::native::detail {

class CommentaryFile : protected EventLayout {
protected:
    using Word = std::uint32_t;
    EventCall& call;
    guest::Cpu& c;
    explicit CommentaryFile(EventCall& call) : call(call), c(call.cpu) {}

    void close_file(Word back) {
        auto& s = c.s;
        call.service<0x107766f0, try_modern_stream_buffer, stream_buffer_entries>(
            back, s.stream_buffer_original, s.stream_buffer_entry_original, s.stream_buffer_original_resume,
            s.stream_buffer_observer);
    }

    struct ErrorSite {
        Word first_buffer, second_buffer, line, back;
    };
    void format(Word back) {
        auto& s = c.s;
        call.service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }
    void alert(Word pool, Word message, Word back) {
        c.set({{4, message}, {3, pool + 0x36}, {5, 0}});
        call.external(0x10769b60, back);
    }
    // An archive error supplies a handle or zero. Fatal catalog errors
    // pass -1 to the exit service. Warnings keep the dialog's result.
    void error(ErrorSite site, Word pool, Word message, Word flag, std::optional<Word> argument) {
        const auto buffers = [&] {
            c.set(6, c.sp() + site.first_buffer);
            c.set(7, c.sp() + site.second_buffer);
        };
        c.set(3, pool + 0x18);
        buffers();
        c.set(4, 0);
        c.set(5, 0);
        call.external(0x10739890, site.back);
        call.external(0x10768810, site.back + 4);
        c.set(5, c.r(3));
        c.set(3, message);
        c.set(4, pool + 0x29);
        buffers();
        c.set(8, site.line);
        format(site.back + 0x20);
        alert(pool, message, site.back + 0x30);
        c.set(0, 0);
        if (argument) c.set(3, *argument);
        c.put8(flag, 0);
    }
};
} // namespace cm::aot::match_event::native::detail
