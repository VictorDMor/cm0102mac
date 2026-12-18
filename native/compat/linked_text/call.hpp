#pragma once
#include "writer.hpp"
#include "compat/runtime/source_alert.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "record_list_adapter.hpp"
#include "string_core_adapter.hpp"
#include "utility_object_adapter.hpp"

namespace cm::aot::linked_text {
namespace slot {
constexpr int text = -0x3e20, lines = -0x3e24, display = -0x7bb0, running = -0x7bac, message = -0x7ba8;
}

class Call final : public compat::NativeCall {
public:
    using NativeCall::NativeCall;
    bool present(Word pointer) {
        cpu.compare_logical(0, pointer, 0);
        return pointer != 0;
    }
    void text(Word target, Word back) {
        invoke_member(*this, target, back);
    }
    template <Word Entry> void storage(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    template <Word Entry> void string(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_string_core, string_core_entries>(
            back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
    }
    void format(Word back) {
        auto& s = cpu.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original, s.formatted_output_original_resume,
            s.formatted_output_observer);
    }
    void lifetime(Word target, Word back) {
        const auto& d = utility_object_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_utility_object>(target, back, d.original_body == target, d.observer);
    }
    void list(Word target, Word back) {
        const auto& d = record_list_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_record_list>(target, back, d.resume == target, d.observer);
    }
    void rewind(record_list::List list) {
        cpu.set(0, cpu.u32(list.first()));
        cpu.put32(list.current(), cpu.r(0));
    }
    Word next(Document object, Word reg, Word back) {
        cpu.set(3, cpu.u32(object.links()));
        list(0x10738e00, back);
        cpu.set(reg, cpu.r(3));
        record(cpu.r(reg));
        return cpu.r(reg);
    }
};
} // namespace cm::aot::linked_text
