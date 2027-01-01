#pragma once
#include "insertion.hpp"
#include "guest_fpu.hpp"

namespace cm::aot::player_search {
struct ScoutWork : Insertion {
    using Insertion::Insertion;
    guest::Fpu fp{c};
    static constexpr Word exponent = 0x43300000;
    static Word biased(Word n) { return n ^ 0x80000000; }
    Word at(Word offset) const { return c.sp() + offset; }
    Assignment list() const { return {c.r(15)}; }

    Word resolveScout(Word back, unsigned dest = 28, bool bulk = false) {
        const auto a = list();
        const Int id = keep(0, c.i32(a.person()));
        if (bulk) c.set(19, 0);
        c.compare(0, id, -1);
        if (id < 0) return keep(dest, 0);
        const Word people = load(3, -0x7be0);
        const Word offset = keep(0, Word(id) * 112);
        c.set(4, c.u32(a.identity()));
        c.set(7, a.birth());
        const Word table = keep(3, c.u32(people));
        c.set(5, c.u32(a.identity() + 4));
        c.set(6, c.u32(a.identity() + 8));
        if (!flag(invoke<0x100cbde0>(back, {table + offset}))) return keep(dest, 0);
        const Word live = keep(0, c.u32(a.person()));
        const Word cell = load(3, -0x7be0);
        c.set(0, live * 112);
        return keep(dest, keep(3, c.u32(cell)) + live * 112);
    }
    void report(Word line, Word split, Word field, Word suffix) {
        const Word name = at(field), ext = at(suffix);
        invoke<0x10739890>(split, {c.toc(-0x5078), 0, 0, name, ext});
        const Word label = invoke<0x10768810>(split + 4);
        const Word format = load(4, -0x5078);
        c.set(5, label);
        invoke<0x1077b720>(split + 36, {c.toc(-0x7ba8), format + 18, label, name, ext, line});
        const Word title = load(3, -0x5078);
        c.set(5, 0);
        invoke<0x10769b60>(split + 56, {title + 31, c.toc(-0x7ba8)});
    }
    bool abortSearch(Word line, Word split, Word field, Word suffix) {
        report(line, split, field, suffix);
        reject(load(4, -0x7bac));
        return false;
    }
    bool above(Int value, Int floor) {
        c.compare(0, value, floor);
        return value > floor;
    }
    bool below(Int value, Int limit) {
        c.compare(0, value, limit);
        return value < limit;
    }
    bool dual(Word person, Word scout) {
        const auto category = [&](Word nation, Word wanted) {
            const Word kind = keep(0, c.u8(nation + (wanted == 2 ? 285 : 280)));
            c.compare(0, kind, wanted);
            return kind == wanted;
        };
        if (category(keep(3, c.u32(person + 12)), 2)) return false;
        const Word other = keep(3, c.u32(person + 16));
        if (!present(other) || !category(other, 2)) return false;
        const Word team = keep(3, c.u32(scout + 36));
        return category(keep(3, c.u32(team + 44)), 14);
    }
};
} // namespace cm::aot::player_search
