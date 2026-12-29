#pragma once
#include "compat/langlib/forms.hpp"
#include "compat/runtime/native_call.hpp"
#include "formatted_output_adapter.hpp"
#include "langlib_adapter.hpp"
#include "localization_catalog_adapter.hpp"
#include "string_core_adapter.hpp"

namespace cm::aot::langlib {
using Port = SemanticDependencyDispatch;
struct LanguageCall : compat::NativeCall {
    using NativeCall::NativeCall;
    template<Word Entry> Word string(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_string_core, string_core_entries>(
            back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        return cpu.r(3);
    }
    void copy(Word dest, Word source, Word back) {
        cpu.set({{3, dest}, {4, source}});
        string<0x1077dbf0>(back);
    }
    bool equal(Word left, Word right, Word back) {
        cpu.set({{3, left}, {4, right}});
        const Word result = string<0x1077dc90>(back);
        cpu.compare(0, std::int32_t(result), 0);
        return result == 0;
    }
    Word jump(int slot, Word index, unsigned reg = 3) {
        cpu.set(reg, cpu.toc(slot));
        cpu.set(0, index * 4);
        const Word target = cpu.u32(cpu.r(reg) + cpu.r(0));
        cpu.set(reg, target);
        cpu.s.wr<4>(guest::reg::ctr, target);
        return target;
    }
};

inline void load(State& s, Port* port) {
    LanguageCall call(s, 0x10726be0, port);
    auto& c = call.cpu;
    call.save<32>();
    call.push(0x40);
    c.put8(c.r(2) - 0x359c, c.r(4));
    c.set(4, c.r(3));
    c.set(3, c.toc(-0x3e90));
    call.string<0x1077dbf0>(0x10726bfc);
    call.owned<try_modern_langlib>(0x10726c20, 0x10726c00);
    c.put8(c.r(2) - 0x35ac, c.r(3));
    c.set(4, 0);
    c.set(3, c.u8(c.r(2) - 0x35ac));
    call.owned<try_modern_localization_catalog>(0x10726e90, 0x10726c10);
    call.restore<32>(0x40);
}

inline void selectLanguage(State& s, Port* port) {
    LanguageCall call(s, 0x10726c20, port);
    auto& c = call.cpu;
    const Word caller = c.lr();
    call.save<32>();
    c.set(3, 40);
    call.push(0x40);
    call.external(0x107812f0, 0x10726c34);
    c.set(2, c.u32(c.sp() + 20));
    c.compare_logical(0, c.r(3), 19);
    Word result = 0;
    if (c.r(3) <= 19) {
        constexpr Word languages[] = {1, 5, 3, 4, 7, 10, 6, 9, 2, 8};
        const Word target = call.jump(-0x3e94, c.r(3), 4);
        const Word offset = target - 0x10726c54;
        if (offset % 8 == 0 && offset / 8 < std::size(languages)) result = languages[offset / 8];
        else if (target != 0x10726ca4) return call.resume(target, caller);
    }
    call.restore<32>(0x40, result);
}

inline void compareRecords(State& s, Port* port) {
    LanguageCall call(s, 0x10738840, port);
    auto& c = call.cpu;
    call.save<32>();
    call.push(0x40);
    c.set(3, c.u32(c.r(3)));
    c.set(4, c.u32(c.r(4)));
    call.string<0x1077dc90>(0x10738858);
    call.restore<32>(0x40);
}

// Each dictionary ends with a pointer to an empty string. Entries consist
// of the base spelling followed by two or three inflected spellings.
inline void inflect(State& s, Port* port, Word entry, int slot, Word stride) {
    LanguageCall call(s, entry, port);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot));
    call.spill(30);
    c.set(30, 0);
    call.spill(29);
    c.set(29, c.r(4));
    call.spill(28);
    c.set(28, c.r(3));
    call.push(0x50);
    for (;; c.set(30, c.r(30) + stride)) {
        const Word row = c.r(31) + 4 * c.r(30);
        c.set(3, c.u32(row));
        const auto first = std::int8_t(c.u8(c.r(3)));
        call.record(Word(first));
        if (!first) break;
        c.set(4, c.r(28));
        if (!call.equal(c.u32(row), c.r(28), entry + 0x40)) continue;
        const int form = std::int8_t(c.r(29));
        for (Word column = 1; column < stride; ++column) {
            c.compare(0, form, int(column));
            if (form != int(column)) continue;
            c.set({{3, c.r(28)}, {4, row}});
            c.set(4, c.u32(row + 4 * column));
            call.string<0x1077dbf0>(entry + 0x68 + (column - 1) * 0x24);
            break;
        }
        break;
    }
    call.restore<28>(0x50);
}
inline void norwegian(State& s, Port* p) { inflect(s, p, 0x10738870, -0x3f7c, 4); }
inline void swedish(State& s, Port* p) { inflect(s, p, 0x10738960, -0x3f80, 3); }
inline void german(State& s, Port* p) { inflect(s, p, 0x10738a30, -0x3f84, 4); }
} // namespace cm::aot::langlib
