#pragma once
#include "press_news_adapter.hpp"
#include "compat/runtime/pool_call.hpp"
#include "database_adapter.hpp"
#include "linked_text_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "news_adapter.hpp"

namespace cm::aot::press_news {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;

struct Message : compat::PoolCall {
    using PoolCall::PoolCall;
    guest::Cpu& c = cpu;
    static Word byte(Word value) { return Word(std::int8_t(value)); }
    Word local(Word offset = 0x38) const { return c.sp() + offset; }
    bool present(unsigned reg) {
        c.compare_logical(0, c.r(reg), 0);
        return c.r(reg);
    }
    bool test(Word address, unsigned reg = 0) {
        c.set(reg, c.u32(address));
        return present(reg);
    }
    // The inline two- and three-way choices load the pool base only
    // on refill. The cursor is already reset when the RNG is called.
    void advanceOne(unsigned cursor, unsigned salt, Word back) {
        c.set(3, c.toc(-0x7b88));
        c.set(4, c.u32(c.r(cursor)));
        c.set(0, c.u32(c.r(3)));
        c.set(3, c.r(4) + 2);
        c.compare_logical(0, c.r(3), c.r(0));
        c.put32(c.r(cursor), c.r(3));
        if (c.r(3) > c.r(0)) {
            c.set(0, c.toc(-0x7b8c));
            c.put32(c.r(cursor), c.r(0));
            auto& s = c.s;
            service<0x1077b770, try_modern_rng_core, rng_core_entries>(
                back, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
            c.set(0, c.r(3) & 0xffff);
            c.put32(c.r(salt), c.r(0));
        }
    }
    void create(Word type, Word back, Word offset = 0x38) {
        c.set({{3, local(offset)}, {4, type}, {5, 0}});
        owned<try_modern_news>(0x102bdf90, back);
    }
    void setWord(Word index, Word value, Word back, Word offset = 0x38) {
        c.set({{3, local(offset)}, {4, index}, {5, value}});
        owned<try_modern_news>(0x102cb4b0, back);
    }
    // Write the key and the three name keys separately. A call boundary
    // can change the name table between fields.
    void subject(unsigned person, Word index, Word back, Word offset = 0x38) {
        setWord(index, c.u32(c.r(person)), back, offset);
        for (Word i = 1; i <= 3; ++i) {
            c.set(5, c.u32(c.r(person) + 36 + 4 * i));
            c.set({{3, local(offset)}, {4, index + i}});
            c.set(5, c.u32(c.r(5) + 32));
            owned<try_modern_news>(0x102cb4b0, back + 20 * i);
        }
    }
    void toClub(unsigned team, Word back) {
        c.set(3, c.toc(-0x7bf0));
        c.set({{5, c.r(team)}, {4, local()}});
        c.set(3, c.u32(c.r(3)));
        owned<try_modern_news>(0x102cc140, back);
    }
    void get(Word back) { owned<try_modern_news>(0x102cb570, back); }
    void format(Word back) { owned<try_modern_localization_format>(0x10727890, back); }
    void publish(Word back) { owned<try_modern_linked_text>(0x1074b830, back); }
    void link(Word back) { owned<try_modern_linked_text>(0x1074bab0, back); }
};
} // namespace cm::aot::press_news
