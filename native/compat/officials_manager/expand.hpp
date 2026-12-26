#pragma once
#include "call.hpp"
#include "database_adapter.hpp"

namespace cm::aot::officials_manager {
namespace recruitment {
struct Recruit {
    Call& call;
    guest::Cpu& c;
    Official row;

    // The 80, 10 and 300 way draws use two signed high products.
    // Preserve the discarded bits for XER at each possible refill.
    void field(Word back, Word offset, rules::Trait trait) const {
        call.advance<28>(back);
        c.set(3, c.u32(c.r(28)));
        if (offset == 28) c.set(23, c.r(23) + 1);
        c.set(0, c.u32(c.r(25)));
        const Word sum = c.u16(c.r(3)) + c.r(0);
        const Signed value = trait.value(sum);
        call.carry(call.high(trait.range == 300 ? c.r(20) : c.r(31), sum), trait.range == 10 ? 2 : 5);
        c.set({{4, sum}, {3, Word(value - trait.start)}});
        c.set(0, trait.range == 80 ? std::int8_t(value) : value);
        if (offset >= 36) c.put8(row.at + offset, c.r(0));
        else c.put16(row.at + offset, c.r(0));
    }
    void final_trait() const {
        call.advance<28>(0x102d2280);
        c.set(4, c.u32(c.r(28)));
        c.set(0, 0);
        c.set(3, c.u32(c.r(25)));
        c.set(4, c.u16(c.r(4)));
        const Word sum = c.r(4) + c.r(3);
        call.carry(call.high(c.r(31), sum), 2);
        c.set({{5, sum}, {4, sum >> 31}, {3, Word(rules::upper.value(sum))}});
        c.put8(row.at + 42, c.r(3));
        c.put32(row.at + 16, 0);
    }
    void generate(Word nation) const {
        c.set(3, nation);
        call.owned<try_modern_database>(0x100c42b0, 0x102d1f28);
        c.put32(row.at + 4, c.r(3));
        c.set(3, nation);
        call.owned<try_modern_database>(0x100c4ba0, 0x102d1f34);
        c.put32(row.at + 8, c.r(3));
        c.put32(row.nation(), nation);

        field(0x102d1f5c, 26, rules::ability);
        field(0x102d1fb8, 22, rules::reputation);
        field(0x102d2014, 24, rules::reputation);
        field(0x102d2070, 36, rules::lower);
        field(0x102d20c8, 37, rules::lower);
        field(0x102d2120, 38, rules::lower);
        field(0x102d2178, 39, rules::upper);
        field(0x102d21d0, 40, rules::upper);
        field(0x102d2228, 41, rules::upper);
        final_trait();
        field(0x102d22e0, 30, rules::birth_year);
        field(0x102d2338, 28, rules::birth_day);
    }
};
} // namespace recruitment

inline void extend_pool(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::extend_pool, dispatch);
    auto& c = call.cpu;
    const Word additional = c.r(4), nation = c.r(5);
    call.save<20>();
    c.set(22, nation);
    call.record(nation);
    c.set(25, c.toc(-0x7b90));
    c.set(26, c.toc(-0x7b8c));
    c.set(21, additional);
    c.set(27, c.toc(-0x7b88));
    c.set(28, c.toc(-0x7b84));
    c.set(23, c.toc(slot::message));
    c.set(29, c.toc(slot::officials));
    c.set(30, c.toc(slot::count));
    c.set(20, c.toc(slot::source));
    call.push(0x90);
    if (nation) {
        c.set(0, c.u32(nation + 116));
        if (!call.present(c.r(0))) return call.finish<20>(0x90, c.r(3));
    }

    c.set(0, c.u32(c.r(30)));
    c.set(3, c.u32(c.r(29)));
    c.set(0, c.r(0) + additional);
    c.set(4, c.r(0) * Official::bytes);
    call.heap<0x107751b0>(0x102d1e8c);
    c.compare_logical(0, c.r(3), 0);
    c.put32(c.r(29), c.r(3));
    if (c.cr(0) & 2) call.fatal<20, 23>({834, 0x40, 0x38, 0x102d1eb0});

    c.set(0, c.u32(c.r(30)));
    c.set({{4, 0x66660000}, {3, 0x1b4f0000}});
    c.set(5, c.u32(c.r(29)));
    c.set({{0, c.r(0) * Official::bytes}, {31, 0x66666667}, {20, 0x1b4e81b5}, {23, 0}});
    c.set(24, c.r(5) + c.r(0));
    for (;;) {
        c.compare(0, Signed(c.r(23)), Signed(additional));
        if (Signed(c.r(23)) >= Signed(additional)) break;
        recruitment::Recruit{call, c, {c.r(24)}}.generate(nation);
        c.set(24, c.r(24) + Official::bytes);
    }
    c.set(0, c.u32(c.r(30)));
    c.set(5, Official::bytes);
    c.set(3, c.u32(c.r(29)));
    c.set(4, c.r(0) + additional);
    c.set(6, c.toc(-0x50dc));
    c.put32(c.r(30), c.r(4));
    call.sort(0x102d239c);
    call.finish<20>(0x90, c.r(3));
}
} // namespace cm::aot::officials_manager
