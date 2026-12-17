#pragma once
#include "call.hpp"
#include "engine/squad_manager/preferences.hpp"
#include "memory_primitives_adapter.hpp"
#include "stdlib_core_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "qsort4x_adapter.hpp"

namespace cm::aot::squad_manager {
struct Numbering {
    Call& call;
    guest::Cpu& c;
    void clear(Word back) {
        auto& s = c.s;
        call.service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
            back, s.memory_primitives_original, s.memory_primitives_entry_original, s.memory_primitives_original_resume,
            s.memory_primitives_observer);
    }
    void order(Word offset, Word size, Word back) {
        c.set(6, c.toc(-0x7980));
        c.set({{3, c.sp() + offset}, {4, size}, {5, 4}});
        call.owned<try_modern_qsort4x>(0x10768300, back);
    }
    bool managed(Word team, Word back) {
        c.set({{3, team}, {4, 0}, {5, 1}, {6, 0}, {7, 0}});
        call.owned<try_modern_human_manager>(0x1014c2e0, back);
        return call.byte(3);
    }
    bool magnitude(Word back, unsigned result) {
        c.set(3, Word(std::int8_t(c.r(3))));
        call.owned<try_modern_stdlib_core>(0x10775540, back);
        c.set(result, Word(std::int8_t(c.r(3))));
        call.record(c.r(result));
        return c.r(result) != 0;
    }
    void offer(Word index, bool positive, Word manager, Word person, Word team, Word back) {
        c.set(0, Word(rules::signed_number(index, positive)));
        if (!positive) c.s.wr<1>(guest::reg::xer_ca, 1);
        c.set({{3, manager}, {4, person}, {5, team}, {6, Word(std::int8_t(c.r(0)))}});
        call.manager(0x104ade40, back);
    }
    bool below(unsigned reg, int limit) {
        c.set(0, Word(std::int8_t(c.r(reg))));
        c.compare(0, std::int32_t(c.r(0)), limit);
        return std::int32_t(c.r(0)) < limit;
    }
};
} // namespace cm::aot::squad_manager
