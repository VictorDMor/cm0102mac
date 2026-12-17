#include "fill.hpp"

namespace cm::checks::virtuals {
namespace {
using namespace filling;
void draws() {
    for (bool rollover : {false, true})
        for (Word players : {0u, 1u, 2u, 4u}) {
            auto s = squad(8, players, rollover);
            auto result = compare_squad(*s);
            guest::Cpu c(*result);
            const Word amount = players == 4 ? 25 : players * 8;
            // The 21st attempt cannot create a regular player. Its IDs
            // are consumed before the outfield limit changes the type.
            const Word actual = players == 4 ? 24 : amount;
            require(c.u32(created) == actual && c.u32(seeds) == amount, "Creation cap");
            for (Word i = 0; i < actual; ++i)
                require(c.u32(requests + 0x100 + i * 4) == 0xfffffffcu + i + (i >= 20), "Skipped ID");
            for (Word i = 0; i < amount; ++i) {
                auto expected = (id + 1) * (1000 + i % 8) * (10000 + i / 8);
                require(c.u32(requests + 0x20 + i * 4) == expected, "Wrong position seed");
            }
            const auto next = rollover ? pool : pool + 2;
            require(c.u32(cursor) == next && c.u32(salt) == (rollover ? 0x1852 : 127), "RNG position");
            require(c.u32(freed) == 0x1043123c && c.u32(restored) == (c.u32(salt) + c.u16(next)) % 30000 + 1,
                    "Restore RNG");
        }
    for (Word salt_value : {0u, 1u, 0x80000000u, 0x7fffffffu, 0xffffffffu}) {
        auto state = squad(1);
        guest::Cpu(*state).put32(salt, salt_value);
        compare_squad(*state);
    }
    auto s = squad(1, 1, true);
    auto excluded = compare_squad(*s, {.eligible_flag = 0xffff00});
    require(!guest::Cpu(*excluded).u32(restored) && guest::Cpu(*excluded).u32(cursor) == pool, "Eligibility draw");
    for (Word table : {0u, counts}) {
        auto r = compare_squad(*s, {.assessment = 0x100, .table = table});
        require(guest::Cpu(*r).u32(freed) == (table ? 0x10430cd8 : 0), "Assessment failure");
    }
}
void clubs() {
    for (unsigned level = 0; level < 6; ++level) {
        auto s = squad(1);
        guest::Cpu c(*s);
        if (!level) c.put32(home + 0x2c, 0);
        if (level == 1) c.put8(nation + 0x120, 0);
        if (level == 2) c.put32(home + 0x30, 0);
        if (level == 4) c.put32(divisions + 12, 1);
        if (level == 5) c.put8(manager + 16, 1);
        for (Word managed : {0u, 1u})
            for (Word amount : {19u, 20u, 21u, 50u}) {
                Profile p{
                    .available = amount, .amount = amount, .selected = amount, .additional = 0x80, .managed = managed};
                auto r = compare_squad(*s, p);
                guest::Cpu out(*r);
                require(out.u32(created) == Word(amount == 19 || (amount != 50 && level == 5)),
                        "Club position counters");
                require(out.u32(seeds) == Word(amount != 50), "Club attempt");
            }
    }
    auto active = squad(1, 3);
    guest::Cpu c(*active);
    c.put32(divisions + 12, 1);
    for (Word selected : {0u, 20u}) {
        for (Word available : {0u, 20u})
            for (Word kind : {0u, 0x81000080u}) {
                compare_squad(*active, {.available = available, .selected = selected, .category = kind});
                compare_squad(*active, {.available = available, .selected = selected, .managed = 1, .category = kind});
            }
    }
    auto outfield = squad(3);
    guest::Cpu f(*outfield);
    f.put32(divisions + 12, 1);
    f.put8(manager, 0);
    auto special = compare_squad(*outfield, {.available = 21, .selected = 21});
    require(guest::Cpu(*special).u32(first_type) == 1, "Outfield roster type");
    auto normal = compare_squad(*outfield, {.available = 20, .selected = 20, .category = 0x5600});
    require(guest::Cpu(*normal).u32(seeds) == 2, "Unfilled positions");
}
void national() {
    auto s = squad(2, 2);
    for (Word primary : {0u, 1u, 2u})
        for (Word second : {0u, 1u, 2u, 22u})
            for (Word secondary : {0u, 0x81u}) {
                Profile p{
                    .available = 1, .nation = 0xffffff01u, .secondary = secondary, .first = primary, .second = second};
                compare_squad(*s, p);
                p.cap = 0;
                compare_squad(*s, p);
            }
    auto limited = compare_squad(*s, {.available = 21, .nation = 1, .first = 0, .second = 22});
    guest::Cpu out(*limited);
    require(out.u32(created) == 1 && out.u32(first_type) == 1 && !out.u8(counts), "Secondary stop");
    for (Word pool_size : {499u, 500u, 501u, 0x80000000u})
        for (Word bound : {0u, 1u, 2u}) {
            guest::Cpu(*s).put32(nation + 0x6c, pool_size);
            Profile p{.available = 1, .nation = 1, .secondary = 1, .cap = 1, .second_cap = bound};
            auto r = compare_squad(*s, p);
            require(bool(guest::Cpu(*r).u32(created)) == (pool_size != 501 || bound > 0), "National cap");
        }
    auto managed = compare_squad(*s, {.nation = 1, .managed = 0x80});
    require(!guest::Cpu(*managed).u32(restored) && !guest::Cpu(*managed).u32(freed), "Managed team exit");
    for (Word flag : {0x100u, 0xffu})
        for (Word allow : {0u, 1u})
            for (Word absent : {0u, 1u})
                for (Word denied : {0u, 1u}) {
                    guest::Cpu(*s).set(8, flag);
                    Profile p{.nation = 1,
                              .secondary = 1,
                              .registry_human = 1,
                              .registry_result = denied,
                              .present = 1 - absent,
                              .allow = allow};
                    auto r = compare_squad(*s, p);
                    const bool success = !denied && !absent && (allow || (flag & 255));
                    require(bool(guest::Cpu(*r).u32(freed)) == success, "Registry exit");
                }
}

void interruptions() {
    auto s = squad(4, 1, true);
    Profile club_reply;
    Profile national_reply{.nation = 1, .secondary = 1, .registry_human = 1, .allow = 1};
    for (Word service : {draw, eligible, assess, clear, range, extra, human, kind, seed, create, release_ids})
        suite.compare(*s, owner::fill, {.reply = club_reply, .stop_on = service});
    for (Word service : {regular, limit, capacity, lookup, registry})
        suite.compare(*s, owner::fill, {.reply = national_reply, .stop_on = service});
    auto changed = suite.compare(*s, owner::fill,
                                 {.reply =
                                      [&](State& st, Word t, unsigned n) {
                                          if (t == create) guest::Cpu(st).put8(guest::Cpu(st).sp() + 0x3a, 50);
                                          return club_reply(st, t, n);
                                      },
                                  .mutation = true});
    require(guest::Cpu(*changed).u32(created) == 1, "Missed live roster count");
    suite.compare(*s, owner::fill, {.reply = club_reply, .on_write = [](State& st, Effects& e, Word at, unsigned) {
                                        if (!e.mutated && at == counts) {
                                            e.mutated = true;
                                            guest::Cpu(st).put32(stack - 0x90 + 0x3c, counts + 8);
                                        }
                                    }});
    suite.compare(*s, owner::fill, {.reply = Profile{.table = invalid}, .fault = true});
    guest::Cpu c(*s);
    c.put32(toc - 0x7b5c, invalid);
    suite.compare(*s, owner::fill, {.reply = club_reply, .fault = true});
    c.put32(toc - 0x7b8c, invalid);
    suite.compare(*s, owner::fill, {.reply = club_reply, .fault = true});
    c.put32(toc - 0x7b84, invalid);
    suite.compare(*s, owner::fill, {.reply = club_reply, .fault = true});
}
} // namespace
void check_fill() {
    using namespace filling;
    draws();
    clubs();
    national();
    interruptions();
    suite.report(fill, 420,
                 {draw, seed, eligible, assess, release_ids, clear, range, regular, extra, human, limit, capacity,
                  lookup, registry, kind, create});
}
} // namespace cm::checks::virtuals
