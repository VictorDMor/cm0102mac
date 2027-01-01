#pragma once
#include "compat/runtime/pool_call.hpp"
#include "press_news_adapter.hpp"
#include "staff_records_adapter.hpp"
#include "compat/runtime/source_alert.hpp"
#include "match_day_adapter.hpp"
#include "match_engine_adapter.hpp"

namespace cm::aot::match_day {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;
constexpr Word byte(Word value) {
    return Word(std::int8_t(value));
}
constexpr Word half(Word value) {
    return Word(std::int16_t(value));
}

struct Queue {
    Word address;
    Word fixtures() const { return address + 0x1c; }
    Word count() const { return address + 0x24; }
    static constexpr Word stride = 0x6c;
};
struct DayCall : compat::PoolCall {
    using PoolCall::PoolCall;
    guest::Cpu& c = cpu;
    Word local(Word offset) const { return c.sp() + offset; }
    Word global(Int offset) const { return c.r(2) + offset; }
    Word cell(Int offset) const { return c.u32(c.toc(offset)); }
    Word bind(unsigned reg, Word value) {
        c.set(reg, value);
        return value;
    }
    Word constant(unsigned reg, Int slot) { return bind(reg, c.toc(slot)); }
    Word saved(unsigned reg, Int slot) {
        spill(reg);
        return constant(reg, slot);
    }
    Word call(Word target, Word site, std::initializer_list<Word> args = {}) {
        unsigned n = 3;
        for (Word arg : args) c.set(n++, arg);
        if (Index::find(target) != Index::missing)
            owned<try_modern_match_day>(target, site + 4);
        else if (target == 0x101ccdb0 || target == 0x101cd5c0)
            owned<try_modern_match_engine>(target, site + 4);
        else if (target == 0x100ec760 || target == 0x100eccb0)
            owned<try_modern_press_news>(target, site + 4);
        else if (target == 0x10381630)
            owned<try_modern_staff_records>(target, site + 4);
        else
            external(target, site + 4);
        return c.r(3);
    }
    void alert(Word pool, Word message, Word line, Word name, Word ext, Word site) {
        compat::source_alert(*this, pool, message, {line, name, ext, site + 4}, {0, 14, 27});
    }
    bool equal(Word a, Word b = 0) {
        c.compare_logical(0, a, b);
        return a == b;
    }
    Int signedValue(Word a, Int b = 0) {
        c.compare(0, Int(a), b);
        return Int(a);
    }
};

#define CM_MATCH_DAY_ENTRY(address, function) void function(State&, Port*);
#include "entries.inc"
#undef CM_MATCH_DAY_ENTRY
void advanceWatched(State&, Port*);
void advanceBackground(State&, Port*);
} // namespace cm::aot::match_day
