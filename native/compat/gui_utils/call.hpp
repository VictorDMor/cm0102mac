#pragma once
#include "gui_utils_adapter.hpp"
#include "compat/runtime/native_call.hpp"
#include "display_adapter.hpp"
#include "graph_carbon_adapter.hpp"
#include "screen_manager_adapter.hpp"
#include "string_core_adapter.hpp"

namespace cm::aot::gui_utils {
using Word = std::uint32_t;
using guest::Cpu;

struct Call : compat::NativeCall {
    using NativeCall::NativeCall;
    Word local(Word offset) const { return cpu.sp() + offset; }
    void arguments(std::initializer_list<Word> values) {
        Word slot = local(0x38);
        for (Word value : values) {
            cpu.put32(slot, value);
            slot += 4;
        }
    }
    template<Word Entry> void string(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_string_core, string_core_entries>(
            back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
    }
    // The active screen can change in a callback. Load its table for every panel.
    Word table(Word display, Word back) {
        const Word index = Word(cpu.i16(display + 0x2c58));
        cpu.set(3, cpu.u32(display + 0x2c0 * index + 0x24));
        owned<try_modern_display>(0x107198c0, back);
        return cpu.r(3);
    }
};
} // namespace cm::aot::gui_utils
