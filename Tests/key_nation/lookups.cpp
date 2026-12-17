#include "fixture.hpp"
#include "compat/key_nation/lookup.hpp"
namespace cm::checks::nations {
// Exercise all four clients of the scan. The first incomplete key
// cannot be read speculatively, even with diagnostics removed.
void scan_limits(const State& seed, Rewrite fn, const Reply& reply, Word loop, unsigned cursor, unsigned index) {
    const bool timed = loop == 0x101929fc;
    for (unsigned boundary : {1u, 17u, 33u}) {
        auto s = clone(seed);
        guest::Cpu c(*s);
        const Word short_table = fixture + 0x6000 - boundary * 76 - 2;
        c.put32(toc - 0x7b44, short_table);
        c.put32(short_table + (boundary - 1) * 76, nation);
        auto hit = suite.compare(*s, fn, {.reply = reply, .repeat_unobserved = true});
        if (!timed) require(guest::Cpu(*hit).r(3) == boundary - 1, "Last complete calendar key");
        c.put32(short_table + (boundary - 1) * 76, 0);
        suite.compare(*s, fn, {.reply = reply, .fault = true, .repeat_unobserved = true});
    }
    // The rewrite charges a step for each visited row. Check each
    // interruptible boundary and a hit on the very last permitted step.
    const Plan plan{.reply = reply};
    for (int available = -1; available <= 34; ++available) {
        auto s = clone(seed);
        guest::Cpu c(*s);
        c.put32(row(33), nation);
        s->executed = 19;
        s->budget = 19 + available;
        Services calls(plan);
        Effects accesses;
        const auto error = suite.run(*s, calls, accesses, fn, false);
        if (available == 34) {
            require(error.empty() && s->pc == return_sentinel && s->executed == 53 && (timed || c.r(3) == 33),
                    "Calendar search accounting");
        } else {
            const Word visited = available < 0 ? 0u : Word(available);
            require(error == "Native instruction budget exhausted" && s->executed == 20 + visited && s->pc == loop &&
                        c.r(cursor) == row(visited) && c.r(index) == visited,
                    "Calendar search budget boundary");
            if (timed) {
                require(s->r<4>(guest::reg::ctr) == 34 - visited && c.r(0) == (visited ? 0u : 34u),
                        "Calendar search remaining count");
            } else {
                require(c.r(0) == visited, "Calendar search index comparison");
            }
        }
        require(!s->native_scope, "Calendar search scope");
    }
}
void check_lookups() {
    constexpr Word index = 0x10191f80, region = 0x101926b0, count = 0x10193550;
    auto search = input(index);
    guest::Cpu(*search).set(3, nation);
    scan_limits(*search, owner::nation_index, {}, 0x10191f90, 4, 5);
    for (unsigned slot : {0u, 1u, 16u, 33u, 34u}) {
        for (auto entry : {index, region, count}) {
            auto s = input(entry);
            guest::Cpu c(*s);
            if (slot < 34) c.put32(row(slot), nation);
            if (entry == index) {
                c.set(3, nation);
                auto out = suite.compare(*s, owner::nation_index, {.mutation = true, .repeat_unobserved = true});
                require(out->r<4>(12) == (slot == 34 ? 4 : slot), "Country index");
                c.set(3, 0);
                suite.compare(*s, owner::nation_index, {.mutation = true, .repeat_unobserved = true});
            } else if (entry == region) {
                c.set(3, continent);
                for (auto flags : {0, 1, 128}) {
                    c.put8(nation + 0x120, flags);
                    auto out = suite.compare(*s, owner::active_region, {.mutation = true, .repeat_unobserved = true});
                    require(out->r<4>(12) == (slot < 34 && flags), "Region presence");
                }
                c.set(3, continent + 4);
                suite.compare(*s, owner::active_region, {.mutation = true});
            } else {
                c.put32(row(4), nation);
                for (auto flags : {0, 1, 2, 128, 255})
                    for (auto filtered : {0, 1, 255}) {
                        c.put8(nation + 0x120, flags);
                        c.put8(club + 8, filtered);
                        auto out =
                            suite.compare(*s, owner::count_nations, {.mutation = true, .repeat_unobserved = true});
                        require(out->r<4>(12) == ((filtered ? flags & 2 : flags) ? (slot < 34 ? 2u : 1u) : 0u),
                                "Count active rows");
                    }
            }
        }
    }
    for (auto [entry, fn] : std::array<std::pair<Word, Rewrite>, 3>{
             {{index, owner::nation_index}, {region, owner::active_region}, {count, owner::count_nations}}}) {
        auto s = input(entry);
        guest::Cpu c(*s);
        if (entry != count) c.set(3, entry == index ? nation : continent);
        auto out = suite.compare(*s, fn, {.change = replace_at(row(1), row(3), nation)});
        require(out->r<4>(12) == (entry == index ? 3 : 1), "Changed nation");
        c.put32(toc - 0x7b44, invalid);
        suite.compare(*s, fn, {.fault = true});
    }
}
} // namespace cm::checks::nations
