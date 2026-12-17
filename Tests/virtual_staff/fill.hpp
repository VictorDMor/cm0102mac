#pragma once
#include "matches.hpp"
#include "compat/virtual_staff/fill.hpp"

namespace cm::checks::virtuals::filling {
using namespace matches;
inline constexpr Word draw = 0x1077b770, seed = 0x1077b790, eligible = 0x10432450, assess = 0x10430910,
                      release_ids = 0x10775170;
inline constexpr Word clear = 0x10778300, range = 0x100c7d00, regular = 0x100ce250, extra = 0x104324a0;
inline constexpr Word limit = 0x102b7830, capacity = 0x102b7900, lookup = 0x100c76c0, registry = 0x101484b0,
                      kind = 0x100d12d0;
inline constexpr Word create = 0x10431370, pool = fixture + 0x2100, cursor = cells + 0x10, bound = cursor + 4,
                      salt = bound + 4;
inline constexpr Word divisions = cells + 0x200, counts = cells + 0x300, requests = cells + 0x400;
inline constexpr Word created = requests, seeds = created + 4, freed = seeds + 4, restored = freed + 4,
                      first_type = restored + 4;
inline constexpr Word id = 0xf0801041u;

inline auto squad(Word positions = 1, Word value = 1, bool rollover = false) {
    auto s = setup(fill);
    guest::Cpu c(*s);
    c.set({{4, home}, {5, 0xfffffffcu}, {6, 722}, {7, game}, {8, 0xffff0000}});
    c.put32(toc - 0x7b90, salt);
    c.put32(toc - 0x7b8c, pool);
    c.put32(toc - 0x7b88, bound);
    c.put32(toc - 0x7b84, cursor);
    c.put32(toc - 0x7b5c, cells + 0x40);
    c.put32(toc - 0x7a64, cells + 0x44);
    c.put32(toc - 0x7a54, cells + 0x48);
    c.put32(cells + 0x40, divisions);
    c.put32(cells + 0x44, 0x2345);
    c.put32(cells + 0x48, 0x3456);
    c.put32(salt, 127);
    c.put32(cursor, rollover ? pool + 2 : pool);
    c.put32(bound, pool + 2);
    c.put16(pool, 0xf003);
    c.put16(pool + 2, 0x8732);
    c.put32(home, id);
    c.put32(home + 0x2c, nation);
    c.put32(home + 0x30, league);
    c.put32(league, 3);
    c.put8(nation + 0x120, 1);
    c.put32(nation + 0x6c, 500);
    for (Word i = 0; i < positions; ++i) {
        c.put8(manager + i, value);
        c.put8(manager + 8 + i, value);
    }
    for (Word i = 0; i < 8; ++i) c.put8(stack - 0x90 + 0x40 + i, 0xb3);
    return s;
}

struct Profile {
    Word eligible_flag = 1, assessment = 1, table = counts;
    Word available = 0, amount = 0, selected = 0;
    Word nation = 0, secondary = 0, additional = 0, managed = 0;
    Word first = 2, second = 1, cap = 1, second_cap = 0;
    Word registry_human = 0, registry_result = 0, present = 1, allow = 0, category = 0;
    Word operator()(State& s, Word t, unsigned n) const {
        guest::Cpu c(s);
        const Word ret = c.lr();
        switch (t) {
        case draw:
            require(n == 1 && c.u32(cursor) == c.toc(-0x7b8c), "Unwrapped RNG");
            return 0x98761852;
        case eligible:
            require(c.r(3) == manager && c.r(4) == home, "Eligibility check");
            return eligible_flag;
        case assess:
            require(c.r(3) == manager && c.r(4) == home && c.r(6) == game && c.r(7) == c.sp() + 0x3c, "Assess input");
            c.put32(c.r(7), table);
            c.put8(c.r(8), available);
            c.put8(c.r(9), amount);
            c.put8(c.r(10), selected);
            return assessment;
        case release_ids:
            require(c.r(3) == c.u32(c.sp() + 0x3c), "Position table release");
            c.put32(freed, ret);
            break;
        case clear:
            require(c.r(5) == 8 && !c.r(4), "Invalid counter reset");
            for (Word i = 0; i < c.r(5); ++i) c.put8(c.r(3) + i, 0);
            break;
        case range:
            return nation;
        case regular:
            if (ret == 0x10430e70) return allow;
            return secondary;
        case extra:
            return additional;
        case human:
            if (ret == 0x10430e30) return registry_human;
            return managed;
        case limit:
        case capacity:
            require(c.r(3) == 0x2345 && c.r(4) == home, "Quota team");
            if (t == limit) return c.r(5) ? second : first;
            return ret == 0x10430ea4 ? second_cap : cap;
        case lookup:
            return 0x54321;
        case registry:
            require(c.r(3) == 0x3456 && !c.r(4), "Manager registry");
            c.put8(c.r(5), present);
            return registry_result;
        case kind:
            return category;
        case seed:
            if (ret == 0x10431244)
                c.put32(restored, c.r(3));
            else {
                const auto at = c.u32(seeds);
                require(ret == 0x10430fa0 && at < 25, "Excess seeds");
                c.put32(seeds, at + 1);
                c.put32(requests + 0x20 + at * 4, c.r(3));
            }
            break;
        case create: {
            const Word i = c.u32(created);
            require(c.r(3) == manager && c.r(4) == home && c.r(5) < 8 && c.r(10) == i + 51, "Player creation order");
            if (!i) c.put32(first_type, c.r(9));
            c.put32(requests + 0x100 + i * 4, c.r(6));
            c.put32(created, i + 1);
            break;
        }
        default:
            throw std::runtime_error("Unexpected fill service");
        }
        return 0xff123400 + n;
    }
};
inline auto compare_squad(const State& s, const Profile& reply = {}) {
    return suite.compare(s, owner::fill, {.reply = reply, .mutation = true, .repeat_unobserved = true});
}
} // namespace cm::checks::virtuals::filling
