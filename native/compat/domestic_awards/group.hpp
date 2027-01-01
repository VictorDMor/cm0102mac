#pragma once
#include "compat/runtime/native_call.hpp"
#include "nation_awards_adapter.hpp"
#include "croatia_second_rules.hpp"

namespace cm::aot::domestic_awards {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;
using Call = compat::NativeCall;

// The five season decisions made by croatia_country on the generated
// route also apply to direct registration and publication. Read the
// date at each decision, even when the league format is fixed.
inline bool nationalCroatianSecond(guest::Cpu& c) {
    return croatia_second::uses_single_table(c.s, c.i16(c.toc(-0x7b80) + 2));
}

// The award manager owns the group. Its first array contains pointers
// to a mix of monthly, annual and team awards, in registration order.
struct Group {
    static constexpr Word polish = 21, russian = 27;
    static constexpr bool missingMonthTable(Word id) { return id == polish || id == russian; }
    Word address;
    Word table() const { return address; }
    Word awards() const { return address + 4; }
    Word count() const { return address + 8; }
    Word ratings() const { return address + 12; }
    Word nation() const { return address + 16; }
    Word active() const { return address + 20; }
    Word id() const { return address + 24; }
    static Word slot(Word array, Word index) { return array + index * 4; }
};
} // namespace cm::aot::domestic_awards
