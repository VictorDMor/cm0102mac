#include "regions.hpp"
#include "match_replay.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include <iostream>

namespace cm::checks::national_rules {
using namespace cm::checks::isolated;
using World = DeterministicWorld<owner::entries, national_transfer_rules_diagnostics, RandomDraws::compare>;
using guest::Cpu;
constexpr Word manager = world_scratch, offer = manager + 0xc00, dates = offer + 0x80, match = dates + 32,
               quotas = match + 0x100, item = quotas + 64, output = item + 256, error = output + 64;

Word record(Cpu& c, Word index) {
    return c.u32(manager + 0x9e0 + 4 * index);
}
Word method(Cpu& c, Word object, Word index) {
    const Word table = c.u32(object);
    const Word descriptor = c.u32(table + 8 + 4 * index);
    require(c.u32(descriptor + 4) == toc, "National rule descriptor");
    return c.u32(descriptor);
}

void construct(World& w) {
    // Exercise the actual allocator, all constructors and their window
    // initializers through the manager. Use a private manager for the index.
    w.invoke_with(0x103fd420, {manager}, {}, [](State&, auto call) { return call(); }, {regions[0].constructor});
    Cpu c(w.state());
    Word count = 0;
    std::set<Word> accounted;
    for (const auto& region : regions) {
        const Word object = record(c, region.id);
        require(object && c.u32(object) == c.toc(region.table) && c.u8(object + 9) == region.id, "Region object");
        const Word windows = c.u8(object + 8);
        require(bool(windows) == bool(c.u32(object + 4)), "National windows");
        count += windows;
        accounted.insert(region.constructor);
        accounted.insert(region.initialize);
        for (Word i = 0; i < 13; ++i) {
            const Word pc = method(c, object, i);
            if (std::ranges::binary_search(owner::entries, pc))
                require(accounted.insert(pc).second, "Repeated override");
        }
    }
    require(count && c.u32(manager + 0x9dc) == 2 * count && c.u32(manager + 0x9d8), "Indexed transfer dates");
    require(std::ranges::equal(accounted, owner::entries), "Unaccounted national method");
    w.compare("Constructed rules and sorted date index");
}

void methods(World& w, Word player, Word club, Word today) {
    Cpu c(w.state());
    const Word year = c.u16(today + 2);
    const Word employer = c.u32(player + 36);
    require(employer && employer != club, "Different clubs for the two sides of the offer");
    for (const auto& region : regions) {
        const Word rules = record(c, region.id);
        const Word windows = c.u32(rules + 4);
        for (Word i = 0; i < 13; ++i) {
            const Word pc = method(c, rules, i);
            if (!std::ranges::binary_search(owner::entries, pc)) continue;
            switch (i) {
            case 0: w.invoke(pc, {rules, today}); break;
            case 1: case 2: w.invoke(pc, {rules, offer}); break;
            case 3:
                w.invoke(pc, {rules, club, player, 0, today, error});
                w.invoke(pc, {rules, club, player, employer, today, error});
                break;
            case 4:
                w.invoke(pc, {rules, offer, club, today, error});
                w.invoke(pc, {rules, offer, employer, today, error});
                break;
            case 6: w.invoke(pc, {rules, player, match}); break;
            case 7: w.invoke(pc, {rules, match, quotas}); break;
            case 8: w.invoke(pc, {rules, club, player, 0, error}); break;
            case 9: w.invoke(pc, {rules, club, player, 0, today, 0}); break;
            case 10:
                w.invoke(pc, {rules, club, 0, dates, dates + 2, dates + 4, dates + 6, player});
                require(c.u8(dates) < 12 && c.u8(dates + 4) < 12, "Two valid contract months");
                break;
            case 11: w.invoke(pc, {rules, windows, 0, year}); break;
            case 12:
                for (Word full : {0, 1}) {
                    w.invoke_with(pc, {rules, item, full, output}, {}, [&](State& s, auto call) {
                        Cpu in(s);
                        const bool special = region == owner::argentina;
                        in.put32(item + 12, special ? 3 : 0);
                        in.put32(item + 16, special ? 1 : 0);
                        in.put32(item + 28, in.u32(in.u32(rules + 12) + 104));
                        return call();
                    });
                    require(c.u32(output) && c.u8(c.u32(output)), "Transfer notice");
                }
                break;
            default: throw std::runtime_error("Unexpected override in slot " + std::to_string(i));
            }
        }
    }
    w.compare("All national overrides");
}

Word activeCompetition(Cpu& c) {
    // The player's club may be simulated without a league statistics
    // object. Brazil consults that object directly on a competitive day.
    const Word table = c.u32(c.toc(-0x7b5c));
    for (Word i = 0; i < c.u32(c.toc(-0x7b60)); ++i) {
        const Word league = c.u32(table + 4 * i);
        if (!league || !c.u32(league + 8) || c.i8(league + 66) != 1) continue;
        const Word row = c.u32(league + 4);
        if (row && c.u32(row) == i && c.u32(row + 8)) return row;
    }
    throw std::runtime_error("No active domestic league");
}

// Keep the actual contracts, eligibility tests and two Portuguese
// clubs. Only vary the occupied slots on the outgoing side of the bid.
void portugueseExchange(World& w) {
    Cpu c(w.state());
    const Word rules = record(c, owner::portugal.id), nation = c.u32(rules + 12);
    const Word people = c.u32(c.toc(-0x7be0)), index = c.u32(c.toc(-0x7b9c));
    const Word contracts = c.u32(c.u32(c.toc(-0x7b7c)));
    const Word top = c.u32(c.toc(-0x67f0)), next = c.u32(c.toc(-0x67f4));
    const Word exempt = c.u32(c.toc(-0x74f4));
    struct Squad { std::vector<Word> local, visiting; };
    std::map<Word, Squad> clubs;
    for (Word i = 0; i < c.u32(c.toc(-0x7be4)); ++i) {
        const Word row = people + i * 112, club = c.u32(row + 36), first = c.u32(row + 12);
        if (!club || !first || !c.u32(row + 20) || c.u32(club + 44) != nation) continue;
        if (first == nation) {
            clubs[club].local.push_back(row);
            continue;
        }
        if (c.u8(first + 285) == 2 || c.u32(first + 104) == exempt || c.u32(row + 16)) continue;
        const auto slot = c.i32(index + 100 * i);
        if (slot < 0) continue;
        const Word contract = contracts + 100 * Word(slot);
        if (c.u32(contract + 4) == c.u32(club) && c.u16(contract + 42) > 1998)
            clubs[club].visiting.push_back(row);
    }
    Word from = 0, to = 0;
    for (const auto& [club, squad] : clubs)
        if (!squad.visiting.empty() && squad.local.size() >= 4) {
            from = club;
            break;
        }
    for (const auto& [club, squad] : clubs) {
        const Word tier = c.u32(club + 48);
        if (club != from && tier && c.u32(tier) != top && c.u32(tier) != next && squad.visiting.size() >= 2) {
            to = club;
            break;
        }
    }
    require(from && to, "Portuguese exchange participants");
    const auto& leaving = clubs.at(from);
    const auto& joining = clubs.at(to).visiting;
    const Word player = leaving.visiting.front();
    constexpr Word list = manager + 0x1200, day = list + 64;
    constexpr Word pc = 0x105c2d90;
    require(method(c, rules, 4) == pc, "Portuguese bid slot");
    // A fourth occupied slot changes the result even if it belongs
    // to a Portuguese player. Repeat with the seller still fielding
    // the departing player, then with only one player coming back.
    struct Case { Word positions, returning; bool fielded, allowed; };
    for (const auto& [positions, returning, fielded, allowed] : std::initializer_list<Case>{
             {3, 2, false, true}, {4, 2, false, false}, {3, 2, true, true},
             {4, 2, true, false}, {4, 1, true, true}}) {
        const Word result = w.invoke_with(pc, {rules, offer, from, day, error}, {}, [&](State& s, auto call) {
            Cpu in(s);
            in.put16(error, 0);
            in.put16(day, 192);
            in.put16(day + 2, 2001);
            in.put32(offer + 4, list);
            in.put32(offer + 8, in.u32(to));
            in.put32(offer + 12, in.u32(player));
            in.put16(list, returning);
            in.put32(list + 4, list + 16);
            in.put32(list + 8, list + 16 * returning);
            for (Word i = 0; i < returning; ++i) {
                const Word node = list + 16 * (i + 1);
                in.put32(node, list + 48 + i * 4);
                in.put32(node + 4, 4);
                in.put32(node + 8, i + 1 == returning ? 0 : node + 16);
                in.put32(node + 12, i ? node - 16 : 0);
                in.put32(list + 48 + 4 * i, in.u32(joining[i]));
            }
            for (Word i = 0; i < 50; ++i)
                in.put32(from + 152 + 4 * i, i < positions ? leaving.local[i] : 0);
            if (fielded) in.put32(from + 152, player);
            return call();
        });
        require(result == allowed && c.u16(error) == (allowed ? 0 : 21), "Portuguese departing player");
        w.compare("Portuguese exchange with " + std::to_string(positions) + " occupied slots");
    }
}

struct Player {
    Word staff, club, season;
};
Player spanishPlayer(Cpu& c) {
    const Word nationId = c.u32(c.toc(-0x7a18)), staff = c.u32(c.toc(-0x7be0));
    const Word index = c.u32(c.toc(-0x7b9c)), contracts = c.u32(c.u32(c.toc(-0x7b7c)));
    const Word stats = c.u32(c.toc(-0x7b3c)), players = c.u32(stats + 0x30);
    for (Word i = 0; i < c.u32(c.toc(-0x7be4)); ++i) {
        const Word row = staff + i * 112, club = c.u32(row + 36), player = c.u32(row + 20);
        if (!club || !player || !c.u32(row + 12) || !c.u32(club + 48)) continue;
        const Word nation = c.u32(club + 44);
        if (!nation || c.u32(nation + 104) != nationId || c.u32(player) >= c.u32(c.toc(-0x74d4))) continue;
        const auto slot = c.i32(index + 100 * i);
        if (slot < 0 || c.u32(contracts + 100 * Word(slot) + 4) != c.u32(club)) continue;
        const auto season = c.i32(players + 40 * c.u32(player) + 4);
        if (season >= 0 && season < c.i32(stats + 12))
            return {row, club, c.u32(stats + 4) + 32 * Word(season)};
    }
    throw std::runtime_error("No contracted Spanish league player with a season record");
}

struct Destinations { Word same, different; };
Destinations buyers(Cpu& c, Player player) {
    const Word nation = c.u32(player.club + 44), clubs = c.u32(c.toc(-0x7be8));
    Word same = 0, different = 0;
    for (Word i = 0; i < c.u32(c.toc(-0x7b50)); ++i) {
        const Word club = clubs + 584 * i;
        if (club == player.club || c.u32(club + 44) != nation || !c.u32(club + 48)) continue;
        if (c.u32(club + 48) == c.u32(player.club + 48)) same = club;
        else different = club;
        if (same && different) break;
    }
    require(same && different, "Spanish division controls");
    return {same, different};
}

void spanishLoan(World& w, Player player, Destinations teams, Word today) {
    Cpu c(w.state());
    const Word rules = record(c, owner::spain.id), pc = method(c, rules, 8);
    const auto [same, different] = teams;
    require(pc == 0x105c3af0 && c.u32(player.club + 44) == c.u32(rules + 12), "Spanish loan slot");
    struct Case { Word destination, starts, substitutes; bool allowed; };
    // In the first summer window, five starts are allowed in the same
    // division even with extra substitute appearances. Six are refused.
    for (const auto& [destination, starts, substitutes, allowed] : std::initializer_list<Case>{
             {same, 5, 3, true}, {same, 6, 0, false}, {different, 6, 0, true}}) {
        const Word result = w.invoke_with(pc, {rules, destination, player.staff, 0, error}, {}, [&](State& s, auto call) {
            Cpu in(s);
            in.put16(error, 0);
            in.put16(today, 192);
            in.put16(today + 2, 2001);
            in.put8(today + 4, 0);
            in.put8(player.season, starts);
            in.put8(player.season + 1, substitutes);
            return call();
        });
        require(result == allowed && c.u16(error) == (allowed ? 0 : 31), "Spanish loan appearance threshold");
        w.compare("Spanish loan decision");
    }
}

void verify(State& initial, bool league) {
    Cpu setup(initial);
    setup.set(2, toc);
    map_world_scratch(initial, manager, 8192);
    const auto selected = spanishPlayer(setup);
    const Word player = selected.staff, club = selected.club, today = setup.toc(-0x7b80);
    const auto teams = buyers(setup, selected);
    setup.put32(offer + 8, setup.u32(teams.same));
    setup.put32(offer + 12, setup.u32(player));
    setup.put32(match + 20, activeCompetition(setup));
    setup.put32(match + 28, club);
    setup.put32(match + 32, teams.same);
    setup.put16(match + 44, setup.u16(today + 2));
    World w(initial);
    construct(w);
    methods(w, player, teams.same, today);
    portugueseExchange(w);
    spanishLoan(w, selected, teams, today);
    std::cout << "National transfer rules " << w.checked_calls() << " checked calls, league=" << league << '\n';
    w.check_corruption(quotas);
}
} // namespace cm::checks::national_rules

int main(int argc, char** argv) try {
    using namespace cm::checks::national_rules;
    require(argc == 2 || (argc == 3 && std::string_view(argv[2]) == "--league"), "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    verify(*state, argc == 3);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
