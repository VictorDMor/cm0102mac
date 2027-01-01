#include "transfer_rule_base_adapter.hpp"
#include "match_replay.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include <iostream>

namespace cm::checks::transfer_rules {
using namespace cm::checks::isolated;
using World = DeterministicWorld<transfer_rule_base::entries, transfer_rule_base_diagnostics, RandomDraws::compare>;
using guest::Cpu;
constexpr Word rules = world_scratch, window = rules + 32, chosen = rules + 64, error = chosen + 4,
               proposal = rules + 80, dates = rules + 112, match = rules + 128,
               item = rules + 192, output = rules + 448, day = rules + 480;

// The zero quota is checked after each slot. Hold the player, the
// counted teammate and the lower-division club constant, and move
// just that teammate from the second slot to the first.
void zeroQuota(World& w, Word player, Word today) {
    // Construct in fresh storage. The base clears the window pointer
    // but leaves the one-byte count to its caller.
    constexpr Word copy = rules + 512, countryRules = copy + 584;
    Cpu c(w.state());
    const Word id = c.u32(c.toc(-0x75b0)), top = c.u32(c.toc(-0x6a74));
    const Word nation = c.u32(c.toc(-0x7b98)) + 296 * id;
    const Word clubs = c.u32(c.toc(-0x7be8)), count = c.u32(c.toc(-0x7b50));
    Word lower = 0;
    for (Word i = 0; i < count; ++i) {
        const Word club = clubs + 584 * i;
        if (c.u32(club + 44) != nation) continue;
        const Word division = c.u32(club + 48);
        if (division && c.u32(division) != top) {
            lower = club;
            break;
        }
    }
    require(lower && c.u32(player + 12) != nation, "Lower division and visiting player");
    const Word size = c.u32(c.toc(-0x7be4)), table = c.u32(c.toc(-0x7be0));
    Word teammate = 0;
    for (Word i = 1; i < size; ++i) {
        const Word other = table + i * 112;
        if (c.u32(other + 20) && c.u32(other + 12) == c.u32(player + 12) && !c.u32(other + 16)) {
            teammate = other;
            break;
        }
    }
    require(teammate, "A second visiting player");
    w.invoke(0x105c4120, {countryRules, 24, id, Word(-1)});
    for (Word position : {1, 0}) {
        const Word result = w.invoke_with(0x105c4230, {countryRules, copy, player, 0, today, error}, {}, [&](State& s, auto call) {
            Cpu in(s);
            in.put16(error, 0);
            for (Word i = 0; i < 584; i += 4) in.put32(copy + i, in.u32(lower + i));
            for (Word i = 0; i < 50; ++i) in.put32(copy + 152 + 4 * i, i == position ? teammate : 0);
            return call();
        });
        require(result == (position == 0) && c.u16(error) == (position ? 20 : 0), "Zero limit and first slot");
    }
    w.invoke(0x105c41c0, {countryRules, 0});
    w.compare("Zero registration limit");
}

void verify(State& initial, bool league) {
    Cpu setup(initial);
    setup.set(2, toc);
    map_world_scratch(initial, rules, 4096);
    const Word players = setup.u32(setup.toc(-0x7be0));
    const Word player = players, club = setup.u32(player + 36);
    const Word nation = setup.u32(club + 44), id = setup.u32(nation + 104);
    const Word today = setup.toc(-0x7b80), year = setup.u16(today + 2);
    require(club && nation && setup.u32(club + 48) && !setup.u32(player), "World club, division and player");
    setup.put32(proposal + 8, setup.u32(club));
    setup.put32(proposal + 12, setup.u32(player));
    setup.put32(match + 20, setup.u32(club + 48));
    setup.put32(match + 28, club);
    setup.put32(match + 32, setup.u32(setup.toc(-0x7be8)));
    setup.put8(window + 2, 0xff);
    setup.put8(window + 3, 1);
    setup.put8(window + 4, 0);
    setup.put8(window + 8, 0xff);
    setup.put8(window + 9, 31);
    setup.put8(window + 10, 11);
    setup.put16(day + 2, 2001);
    setup.put32(item + 28, id);
    World w(initial);
    Cpu c(w.state());
    require(w.invoke(0x105c4120, {rules, 8, id, Word(-1)}) == rules &&
            c.u32(rules + 12) == nation && c.u32(rules + 16) == c.u32(nation + 116), "National rules");
    require(w.invoke(0x105c5030, {rules}) == 365, "Unrestricted period");
    require(w.invoke_with(0x105c4d10, {rules, today, chosen}, {}, [](State& s, auto call) {
        Cpu in(s);
        in.put32(rules + 4, window);
        in.put8(rules + 8, 1);
        return call();
    }) == 1 && c.u32(chosen) == window, "Live transfer window");
    require(w.invoke(0x105c5030, {rules}) < 365, "Countdown to December");
    w.compare("Open period");

    require(w.invoke(0x105c4230, {rules, club, player, 0, today, error}) == 1, "Domestic player");
    require(w.invoke(0x105c4550, {rules, proposal, club, today, error}) == 1, "Domestic offer");
    w.invoke(0x105c47d0, {rules, player, match});
    w.invoke(0x105c49b0, {rules, club, 0, dates, dates + 2, dates + 4, dates + 6, player});
    require(c.u8(dates) < 12 && c.u8(dates + 4) < 12 && c.u16(dates + 2) >= year &&
            c.u16(dates + 6) >= year, "Contract dates");
    w.compare("Club, contract and fixture");

    // A northern winter crosses the calendar boundary. Check both
    // sides, an intervening day and the decision handed back to the club.
    for (Word ordinal : {12, 190, 350}) {
        const Word open = ordinal != 190;
        const Word found = w.invoke_with(0x105c4a70, {rules, day, window}, {}, [&](State& s, auto call) {
            Cpu in(s);
            in.put16(day, ordinal);
            in.put8(window + 4, 11);
            in.put8(window + 10, 0);
            return call();
        });
        require(found == open && w.invoke(0x105c4d10, {rules, day, chosen}) == open, "Winter window");
        require(w.invoke(0x105c4230, {rules, club, player, 0, day, error}) == open, "Winter registration");
        if (!open) require(c.u16(error) == 9, "Registration outside the window");
        require(w.invoke(0x105c4550, {rules, proposal, club, day, error}) == open, "Winter proposal");
    }
    w.compare("Year boundary");

    w.invoke(0x105c54b0, {rules, window, league ? 2u : 0u, year});
    w.compare("News delivery");
    for (Word kind : {0, 1, 2, 3}) for (Word full : {0, 1}) {
        const Word written = w.invoke_with(0x105c55e0, {rules, item, full, output}, {}, [&](State& s, auto call) {
            Cpu(s).put32(item + 12, kind);
            return call();
        });
        require(written && c.u32(output) && c.u8(c.u32(output)), "Window announcement");
    }
    // The test supplied static dates. Only the object uses the destructor.
    w.invoke_with(0x105c41c0, {rules, 0}, {}, [](State& s, auto call) {
        Cpu(s).put32(rules + 4, 0);
        return call();
    });
    w.compare("Short and full window announcements and destruction");
    zeroQuota(w, player, today);
    std::cout << "Common transfer rules " << w.checked_calls() << " checked calls, league=" << league << '\n';
    w.check_corruption(error);
}
} // namespace cm::checks::transfer_rules

int main(int argc, char** argv) try {
    using namespace cm::checks::transfer_rules;
    require(argc == 2 || (argc == 3 && std::string_view(argv[2]) == "--league"), "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    verify(*state, argc == 3);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
