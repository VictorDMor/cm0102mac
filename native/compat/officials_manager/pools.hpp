#pragma once
#include "filter.hpp"

namespace cm::aot::officials_manager {
namespace pools {
struct Builder {
    Call& call;
    guest::Cpu& c;
    Manager manager;

    bool more(unsigned index, unsigned limit) const {
        c.set(0, c.u32(c.r(limit)));
        c.compare(0, Signed(c.r(index)), Signed(c.r(0)));
        return Signed(c.r(index)) < Signed(c.r(0));
    }
    void fatal(compat::AlertSite site) const {
        call.alert<27, 24>(site);
        c.set({{0, 0}, {3, ~Word{}}});
        c.put8(c.r(23), 0);
        call.owned<try_modern_main_program>(0x1076f7d0, site.split_return + 0x40);
    }

    void blank(Word index, Word offset) const {
        c.set(3, c.u32(manager.groups()));
        c.set({{5, 0}, {0, offset + 16}, {9, offset + 4}});
        c.put16(c.r(3) + offset + 16, 0);
        c.set({{8, offset + 8}, {3, offset + 12}, {0, 3}});
        c.set(10, c.u32(manager.groups()));
        c.put32(c.r(10) + offset + 4, 0);
        c.set(9, c.u32(manager.groups()));
        c.put32(c.r(9) + offset + 8, c.r(4));
        c.set(8, c.u32(manager.groups()));
        c.put32(c.r(8) + offset + 12, 0);
        c.set(3, c.u32(manager.groups()));
        c.put32(c.r(3) + offset, index);

        // Fifteen competition slots, in three groups of five.
        call.counter(3);
        for (Word i = 0; i < 15; ++i) {
            const Word row = 20 + i * Group::stride;
            c.set(8, c.u32(manager.groups()) + row);
            c.set({{3, 0}, {0, ~Word{}}});
            c.put32(c.r(8) + offset, c.r(4));
            c.set(8, c.u32(manager.groups()) + row + 4);
            c.put32(c.r(8) + offset, 0);
            c.set(8, c.u32(manager.groups()) + row + 8);
            c.put32(c.r(8) + offset, 0);
            const Word end = c.u32(manager.groups()) + row + 12;
            if (i % 5 == 4) {
                c.set({{5, (i + 1) * Group::stride}, {3, end}});
                c.put32(end + offset, ~Word{});
                call.counter(2 - i / 5);
            } else {
                c.set(8, end);
                c.put32(end + offset, ~Word{});
            }
        }
    }

    void allocate_groups() const {
        call.heap<0x10775130>(0x102d1828);
        c.put32(manager.groups(), c.r(3));
        c.set(0, c.u32(manager.groups()));
        if (!call.present(c.r(0))) fatal({511, 0x68, 0x40, 0x102d1850});
        c.set({{7, 0}, {3, 0xf0000}, {6, 0}, {4, 1000000}});
        while (more(7, 22)) {
            blank(c.r(7), c.r(6));
            c.set({{6, c.r(6) + Group::bytes}, {7, c.r(7) + 1}});
        }
    }

    bool domestic() const {
        c.set(3, c.u32(c.r(21)));
        c.set(0, c.u32(c.r(3) + c.r(16)));
        if (!call.present(c.r(0))) return false;
        c.set(3, c.r(15));
        call.owned<try_modern_comp_util>(0x104646d0, 0x102d1a74);
        c.set(0, std::int8_t(c.r(3)));
        call.record(c.r(0));
        if (!c.r(0)) return false;
        c.set(0, c.u32(c.r(19)));
        c.set(3, c.u32(c.r(20)));
        c.set(4, c.r(0) + c.r(17));
        if (call.friendly(0x102d1a8c)) return false;
        c.set(3, c.u32(c.r(19)));
        c.set(0, c.r(17) + 8);
        c.set(3, c.u32(c.r(3) + c.r(0)));
        return call.present(c.r(3));
    }

    void add_competition() const {
        c.set(0, c.u32(Nation{c.r(3)}.id()));
        c.set(4, c.u32(manager.groups()));
        const Word offset = c.r(0) * Group::bytes;
        const Group group{c.r(4) + offset};
        c.set({{3, offset}, {4, group.at}});
        const Word row = Word(c.i16(group.length())) * Group::stride;
        c.set({{5, row}, {0, row + 32}});
        c.put32(group.at + row + 32, c.r(15));
        const Word target = row + 28;
        c.set({{4, offset + target}, {0, target}});
        c.set(6, c.u32(c.r(21)));
        c.set(5, c.u32(manager.groups()));
        c.set(6, c.u32(c.r(6) + c.r(16)));
        const auto teams = c.i16(c.r(6) + 62);
        call.carry(Word(teams) + (Word(teams) >> 31), 1);
        c.set({{7, Word(teams)}, {6, Word(rules::competition_target(teams))}});
        c.put32(c.r(5) + c.r(4), c.r(6));
        c.set(4, c.u32(manager.groups()) + offset);
        c.set(5, c.u32(c.r(4) + target));
        c.set(0, c.u32(c.r(4) + 12));
        c.compare(0, Signed(c.r(5)), Signed(c.r(0)));
        if (Signed(c.r(5)) > Signed(c.r(0))) c.put32(c.r(4) + 12, c.r(5));
        c.set(5, c.u32(manager.groups()));
        c.set(4, offset + 16);
        c.set(3, c.i16(c.r(5) + c.r(4)));
        c.set(0, c.r(3) + 1);
        c.put16(c.r(5) + c.r(4), c.r(0));
    }

    void count_officials() const {
        c.set({{15, 0}, {16, 0}, {17, 0}});
        while (more(15, 18)) {
            if (domestic()) add_competition();
            c.set({{16, c.r(16) + 4}, {17, c.r(17) + 108}, {15, c.r(15) + 1}});
        }
        c.set(6, c.u32(c.r(25)));
        c.set(7, 0);
        while (more(7, 26)) {
            c.set(3, c.u32(Official{c.r(6)}.nation()));
            c.set(7, c.r(7) + 1);
            c.set(5, c.u32(manager.groups()));
            c.set(6, c.r(6) + Official::bytes);
            c.set(0, c.u32(Nation{c.r(3)}.id()));
            c.set(4, c.r(0) * Group::bytes + 4);
            c.set(3, c.u32(c.r(5) + c.r(4)));
            c.set(0, c.r(3) + 1);
            c.put32(c.r(5) + c.r(4), c.r(0));
        }
    }

    void fill_competitions(Group group, Word offset, Word nation, Word competitions) const {
        c.set(0, c.u32(group.at + 12));
        c.set(0, c.r(0) * competitions);
        c.put32(group.at + 12, c.r(0));
        c.set(0, c.u32(manager.groups()));
        c.set(3, c.r(0) + offset);
        c.set(5, c.u32(c.r(3) + 12));
        c.set(4, c.u32(c.r(3) + 4));
        c.compare(0, Signed(c.r(5)), Signed(c.r(4)));
        if (Signed(c.r(5)) <= Signed(c.r(4))) return;
        c.set(0, c.u32(c.r(31)));
        c.set({{3, manager.at}, {4, c.r(5) - c.r(4)}, {5, c.r(0) + nation}});
        call.invoke(entry::extend_pool, 0x102d1be0);
        c.set(0, c.u32(manager.groups()));
        c.set(3, c.r(0) + offset);
        c.set(0, c.u32(c.r(3) + 12));
        c.put32(c.r(3) + 4, c.r(0));
    }

    // With no active competition the original requests the full small
    // pool, even if there were already a few officials for the country.
    void fill_small(Group group, Word offset, Word nation) const {
        c.set(0, c.u32(group.size()));
        c.compare(0, Signed(c.r(0)), 5);
        if (Signed(c.r(0)) >= 5) return;
        c.set(3, c.u32(c.r(31)));
        c.set(4, nation + 172);
        c.set(0, c.i16(c.r(3) + c.r(4)));
        c.compare(0, Signed(c.r(0)), 0);
        if (!c.r(0)) {
            c.set(0, 1);
            c.put16(c.r(3) + c.r(4), 1);
        }
        c.set(0, c.u32(c.r(31)));
        c.set({{4, 5}, {5, c.r(0) + nation}});
        const auto rating = c.i16(Nation{c.r(5)}.rating());
        c.set(0, rating);
        c.compare(0, rating, 5);
        c.set({{4, Word(rules::small_pool_target(rating))}, {3, manager.at}});
        call.invoke(entry::extend_pool, 0x102d1c40);

        c.set(3, c.u32(c.r(31)));
        c.set({{0, nation + 172}, {4, 5}});
        const auto updated = c.i16(c.r(3) + c.r(0));
        c.set(0, updated);
        c.compare(0, updated, 5);
        c.set(4, rules::small_pool_target(updated));
        c.set(3, c.u32(manager.groups()));
        c.set(0, offset + 4);
        c.put32(c.r(3) + c.r(0), c.r(4));
    }
    void expand() const {
        c.set({{18, 0}, {16, 0}, {17, 0}});
        while (more(18, 22)) {
            c.set(0, c.u32(manager.groups()));
            const Group group{c.r(0) + c.r(16)};
            c.set(4, group.at);
            const auto length = c.i16(group.length());
            c.set({{3, Word(length)}, {0, Word(length)}});
            call.record(length);
            if (length > 0) fill_competitions(group, c.r(16), c.r(17), length);
            else fill_small(group, c.r(16), c.r(17));
            c.set({{16, c.r(16) + Group::bytes}, {17, c.r(17) + Nation::bytes}, {18, c.r(18) + 1}});
        }
    }

    void reindex() const {
        c.set({{5, 0}, {4, 0}});
        while (more(5, 26)) {
            c.set(3, c.u32(c.r(25)));
            c.put32(c.r(3) + c.r(4), c.r(5));
            c.set({{4, c.r(4) + Official::bytes}, {5, c.r(5) + 1}});
        }
        c.set(6, c.u32(c.r(25)));
        c.set(7, 0);
        while (more(7, 26)) {
            c.set(3, c.u32(Official{c.r(6)}.nation()));
            c.set(4, c.u32(manager.groups()));
            c.set(0, c.u32(Nation{c.r(3)}.id()));
            c.set(5, c.u32(c.r(6)));
            c.set(3, c.r(0) * Group::bytes + 8);
            c.set(0, c.u32(c.r(4) + c.r(3)));
            c.compare(0, Signed(c.r(5)), Signed(c.r(0)));
            if (Signed(c.r(5)) < Signed(c.r(0))) c.put32(c.r(4) + c.r(3), c.r(5));
            c.set({{7, c.r(7) + 1}, {6, c.r(6) + Official::bytes}});
        }
    }

    // The size and start use different roundings. Both divisors are
    // read from the live group, on opposite sides of the size write.
    void split(Word offset) const {
        c.set({{6, c.r(30)}, {3, c.r(3) + 20}, {5, Group::stride}});
        call.sort(0x102d1d20);
        c.set({{8, 0}, {6, 0}});
        for (;;) {
            c.set(0, c.u32(manager.groups()));
            c.set(7, offset + c.r(0));
            c.set(5, c.i16(c.r(7) + 16));
            c.compare(0, Signed(c.r(8)), Signed(c.r(5)));
            if (Signed(c.r(8)) >= Signed(c.r(5))) return;
            c.set(4, c.u32(c.r(7) + 4));
            c.set({{3, c.r(6) + 24}, {0, c.r(6) + 20}, {6, c.r(6) + Group::stride}});
            c.set(4, divide_signed<4>(c.r(4), c.r(5)));
            c.put32(c.r(7) + c.r(3), c.r(4));
            c.set(3, c.u32(manager.groups()));
            c.set(7, offset + c.r(3));
            c.set(4, c.u32(c.r(7) + 4));
            c.set(3, c.i16(c.r(7) + 16));
            c.set(4, c.r(8) * c.r(4));
            c.set(5, c.u32(c.r(7) + 8));
            c.set(8, c.r(8) + 1);
            // The translated division leaves the failing PC visible if
            // the preceding store changed the divisor to zero.
            if (!c.r(3)) [[unlikely]] c.s.pc = 0x102d1d60;
            c.set(3, c.r(5) + Word(divide_signed<4>(c.r(4), c.r(3))));
            c.put32(c.r(7) + c.r(0), c.r(3));
        }
    }
    void distribute() const {
        c.set({{17, 0}, {16, 0}});
        while (more(17, 22)) {
            c.set(0, c.u32(manager.groups()));
            c.set(3, c.r(0) + c.r(16));
            c.set(4, c.i16(c.r(3) + 16));
            c.set(0, c.r(4));
            call.record(c.r(0));
            if (c.r(0)) split(c.r(16));
            c.set({{16, c.r(16) + Group::bytes}, {17, c.r(17) + 1}});
        }
        c.set(0, c.u32(c.r(26)));
        c.set(4, 1);
        c.put32(manager.count(), c.r(0));
        c.set(3, c.u32(manager.count()));
        call.heap<0x10775200>(0x102d1da8);
        c.put32(manager.duties(), c.r(3));
        c.set(0, c.u32(manager.duties()));
        if (!call.present(c.r(0))) fatal({733, 0x48, 0x38, 0x102d1dd0});
        c.set(3, c.r(29));
        call.heap<0x10775170>(0x102d1e18);
    }
};
} // namespace pools

inline void group_by_nation(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::group_by_nation, dispatch);
    auto& c = call.cpu;
    call.save<15>();
    c.set(30, c.toc(-0x50d8));
    c.set(28, c.r(3));
    c.set(31, c.toc(slot::nation_base));
    c.set(18, c.toc(-0x7b60));
    c.set(19, c.toc(slot::competitions));
    c.set(20, c.toc(-0x7b54));
    c.set(21, c.toc(slot::leagues));
    c.set(22, c.toc(slot::nations));
    c.set(23, c.toc(slot::running));
    c.set(24, c.toc(slot::message));
    c.set(25, c.toc(slot::officials));
    c.set(26, c.toc(slot::count));
    c.set(27, c.toc(slot::source));
    call.push(0xd0);

    pools::Filter{call, c}.run();
    const pools::Builder builder{call, c, {c.r(28)}};
    builder.allocate_groups();
    builder.count_officials();
    builder.expand();
    builder.reindex();
    builder.distribute();
    call.finish<15>(0xd0, c.r(3));
}
} // namespace cm::aot::officials_manager
