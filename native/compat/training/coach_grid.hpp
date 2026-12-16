#pragma once
#include "coach_scores.hpp"
#include "human_manager_adapter.hpp"
#include "memory_primitives_adapter.hpp"

namespace cm::aot::training::detail {

// Keep the manager's six rows in place. Remove departed coaches first,
// fill the earliest vacancies in club order, then recompute enabled areas.
class CoachGrid {
    Call& call;
    guest::Cpu& c;
    Word grid, lead, members;

    CoachRow at(unsigned i) const { return {grid + i * CoachRow::size}; }

    void set_areas(Word back) {
        auto& s = c.s;
        call.service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
            back, s.memory_primitives_original, s.memory_primitives_entry_original, s.memory_primitives_original_resume,
            s.memory_primitives_observer);
    }

    template <unsigned Output> Word attributes(Word id) {
        const auto offset = id * Person::stride;
        c.set(3, offset);
        c.set(4, c.u32(c.r(27)));
        c.set(0, offset + 0x1c);
        const auto link = c.u32(c.r(4) + c.r(0));
        c.set(Output, link);
        c.compare_logical(0, link, 0);
        return link;
    }

    bool retained(Word id) {
        bool found = false;
        for (int i = -1;; ++i) {
            c.set({{3, members + 4u * i}, {6, 4u * i}, {8, Word(i)}, {9, Word(found)}, {0, Word(i)}});
            c.compare(0, i, 5);
            if (i == 5 || found) break;
            c.compare(0, i, -1);
            c.set(4, i == -1 ? lead : c.u32(c.r(3)));
            c.compare_logical(0, c.r(4), 0);
            if (c.r(4)) {
                const auto candidate = c.u32(c.r(4));
                c.set(0, candidate);
                c.compare(0, std::int32_t(candidate), std::int32_t(id));
                found = candidate == id;
            }
        }
        c.set(0, found);
        call.record(found);
        return found;
    }

    void clear_departed(CoachRow row) {
        c.set(7, row.address);
        const auto id = row.id(c);
        c.set(5, id);
        c.compare(0, std::int32_t(id), -1);
        if (id == 0xffffffffu) return;
        const auto link = attributes<0>(id);
        if (link && retained(id)) return;
        c.set({{0, 0xffffffff}, {3, row.area(0)}});
        c.put32(row.address, 0xffffffff);
        c.set({{4, 0}, {5, rules::coaching_areas}});
        set_areas(link ? 0x103d2cd4 : 0x103d2c48);
    }

    bool assigned(Person person) {
        bool found = false;
        for (unsigned i = 0;; ++i) {
            c.set({{7, i}, {3, at(i).address}, {8, Word(found)}, {6, i * CoachRow::size}, {0, i}});
            c.compare(0, i, rules::coach_count);
            if (i == rules::coach_count || found) break;
            c.set(4, c.u32(person.address));
            c.set(0, at(i).id(c));
            c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
            found = c.r(4) == c.r(0);
        }
        c.set(0, found);
        call.record(found);
        return found;
    }

    void add(Person person) {
        c.set(5, person.address);
        c.compare_logical(0, person.address, 0);
        if (!person.address) return;
        c.set(0, c.u32(person.address + 0x1c));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0) || assigned(person)) return;
        for (unsigned i = 0;; ++i) {
            const auto row = at(i);
            c.set({{6, i}, {3, row.address}, {4, i * CoachRow::size}, {0, i}});
            c.compare(0, i, rules::coach_count);
            if (i == rules::coach_count) break;
            const auto id = row.id(c);
            c.set(0, id);
            c.compare(0, std::int32_t(id), -1);
            if (id != 0xffffffffu) continue;
            c.set(0, i);
            c.set(3, c.u32(person.address));
            c.set({{0, i * CoachRow::size}, {4, 1}, {5, rules::coaching_areas}, {6, row.address}});
            c.put32(row.address, c.r(3));
            c.set(3, row.area(0));
            set_areas(0x103d2dbc);
            break;
        }
    }

    void score(CoachRow row) {
        c.set(25, row.address);
        const auto id = row.id(c);
        c.set(0, id);
        c.compare(0, std::int32_t(id), -1);
        if (id == 0xffffffffu) return;
        if (const auto data = attributes<19>(id)) return CoachScores(call, row, data).refresh();

        // A link can disappear between the removal and scoring passes.
        call.report(c.r(30), c.r(29), {0x421, 0x40, 0x38, 0x103d2e38});
        c.set({{3, 0}, {0, 0xffffffff}});
        c.put8(c.r(28), 0);
        c.set({{3, row.area(0)}, {4, 0}, {5, rules::coaching_areas}});
        c.put32(row.address, 0xffffffff);
        set_areas(0x103d2e88);
    }

public:
    CoachGrid(Call& call, Word grid, Word lead, Word members)
        : call(call), c(call.cpu), grid(grid), lead(lead), members(members) {}

    void refresh() {
        for (unsigned i = 0;; ++i) {
            c.set({{22, i}, {26, i * CoachRow::size}, {0, i}});
            c.compare(0, i, rules::coach_count);
            if (i == rules::coach_count) break;
            clear_departed(at(i));
        }
        for (int i = -1;; ++i) {
            c.set({{23, Word(i)}, {26, 4u * i}, {0, Word(i)}});
            c.compare(0, i, 5);
            if (i == 5) break;
            c.compare(0, i, -1);
            if (i != -1) c.set(3, members);
            add({i == -1 ? lead : c.u32(members + 4u * i)});
        }
        for (unsigned i = 0;; ++i) {
            c.set({{23, i}, {26, i * CoachRow::size}, {0, i}});
            c.compare(0, i, rules::coach_count);
            if (i == rules::coach_count) break;
            score(at(i));
        }
    }
};
} // namespace cm::aot::training::detail
