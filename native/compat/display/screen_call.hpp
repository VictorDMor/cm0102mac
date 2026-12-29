#pragma once
#include "area_adapter.hpp"
#include "guio_adapter.hpp"
#include "compat/runtime/source_alert.hpp"
#include "display_detail.hpp"
#include "engine/display/geometry.hpp"
#include "graph_carbon_adapter.hpp"
#include "memory_primitives_adapter.hpp"
#include "screen_manager_adapter.hpp"
#include "string_core_adapter.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::screen_objects {
using guest::Cpu;
using Word = std::uint32_t;
using Signed = std::int32_t;
using Port = SemanticDependencyDispatch;
namespace layout = cm::engine::display;
constexpr Word half(Word n) { return Word(std::int16_t(n)); }
constexpr Word byte(Word n) { return Word(std::int8_t(n)); }
constexpr Word areaStride = display::table::area_size, controlStride = display::table::guio_size;

struct Area {
    Word at;
    Word count(Cpu& c) const { return Word(c.i16(at + 0xb74)); }
    Word first(Cpu& c) const { return Word(c.i16(at + 0xb76)); }
    Word slot(Word index) const { return at + 0x212 + index * 2; }
    Word index(Cpu& c, Word n) const { return Word(c.i16(slot(n))); }
    Word control(Cpu& c, Word n) const { return c.u32(at + 0x208) + index(c, n) * controlStride; }
    Word bar() const { return at + 0xb7c; }
};

struct ScreenCall : compat::NativeCall {
    using NativeCall::NativeCall;
    Word local(Word offset) const { return cpu.sp() + offset; }
    template<unsigned First> void begin(Word size) {
        save<32>();
        for (unsigned i = 32; i-- > First;) spill(i);
        push(size);
    }
    void args(std::initializer_list<Word> values) {
        unsigned reg = 3;
        for (Word value : values) {
            if (reg <= 10) cpu.set(reg, value);
            else cpu.put32(local(0x38 + (reg - 11) * 4), value);
            ++reg;
        }
    }
    void graphics(Word target, Word back, std::initializer_list<Word> values = {}) {
        args(values);
        owned<try_modern_graph_carbon>(target, back);
    }
    void flush(Word at, Word back) {
        graphics(0x107692f0, back, {cpu.u32(at), cpu.u32(at+4), cpu.u32(at+8), cpu.u32(at+12)});
    }
    template<Word Entry> void memory(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_memory_primitives, memory_primitives_entries>(
            back, s.memory_primitives_original, s.memory_primitives_entry_original,
            s.memory_primitives_original_resume, s.memory_primitives_observer);
    }
    template<Word Entry> void string(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_string_core, string_core_entries>(
            back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
    }
    void format(Word back) {
        auto& s = cpu.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }
    void color(layout::Color rgb, Word back) {
        graphics(0x1076bb20, back, {rgb.red, rgb.green, rgb.blue, 0});
    }
};
} // namespace cm::aot::screen_objects
