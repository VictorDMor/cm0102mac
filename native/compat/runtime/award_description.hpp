#pragma once
#include "native_call.hpp"
#include "linked_text_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "news_adapter.hpp"

namespace cm::aot::compat {
// Award renderers receive the same award, item, document and detail
// flag. The output buffer and format pool use different saved registers.
template<unsigned TextRegister, unsigned PoolRegister = 29>
struct AwardDescription : NativeCall {
    using NativeCall::NativeCall;
    using Word = std::uint32_t;
    using Cpu = guest::Cpu;
    Cpu& c = cpu;
    const Word object = c.r(3), item = c.r(4), result = c.r(5), detail = c.r(6);
    Word award() const { return c.u32(object + 8); }
    Word text() const { return c.r(TextRegister); }
    Word pattern(Word offset) const { return c.r(PoolRegister) + offset; }
    Word field(Word index, Word back) {
        c.set({{3, item}, {4, index}});
        owned<try_modern_news>(0x102cb570, back);
        return c.r(3);
    }

    bool flag(Word value) {
        c.set(0, Word(std::int8_t(value)));
        record(c.r(0));
        return c.r(0) != 0;
    }
    void format(Word offset, Word back) {
        c.set({{3, text()}, {4, pattern(offset)}});
        owned<try_modern_localization_format>(0x10727890, back);
    }
    void arguments(std::initializer_list<Word> words) {
        Word at = c.sp() + 0x38;
        for (Word value : words) {
            c.put32(at, value);
            at += 4;
        }
    }
    void link(Word label, Word type, Word target, Word back) {
        c.set({{3, result}, {4, label}, {5, type}, {6, target}});
        owned<try_modern_linked_text>(0x1074bab0, back);
    }
    Word person() {
        c.set(0, c.u32(c.toc(-0x7be0)));
        return c.r(0) + c.r(13);
    }
};
} // namespace cm::aot::compat
