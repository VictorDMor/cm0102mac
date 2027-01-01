#include "compat/record_list/layout.hpp"
#include "match_replay.hpp"
#include "match_day_adapter.hpp"
#include "staff_records_adapter.hpp"
#include "support/award_history.hpp"
#include "support/return_comparison.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::histories {
using namespace cm::checks::isolated;
using World = DeterministicWorld<staff_records::entries, staff_records_diagnostics, RandomDraws::compare>;
constexpr Word match = world_scratch, reports = match + 0x100, country = match + 0xe00, january = country + 16;

void histories(State& initial) {
    guest::Cpu c(initial);
    const auto history = c.u32(c.toc(-0x7b48)), person = c.u32(c.toc(-0x7be0)), club = c.u32(person + 36);
    const auto teams = c.u32(c.toc(-0x7be8)), opponent = teams + 2219 * 584, destination = teams + 29 * 584;
    const auto key = c.u32(club), index = c.u32(history + 12), clubIndex = c.u32(history + 16);
    require(!c.u32(person) && c.u32(person + 20) && club, "Player zero");
    require(key == 1580 && c.u32(opponent) == 2219 && c.u32(c.u32(opponent + 44) + 104) == 27 &&
            c.u32(destination) == 29, "Newcastle, Brazil and ABC");
    c.put64(index, ~0ull);
    c.put64(clubIndex + 29 * 8, ~0ull);
    const auto manager = c.u32(destination + 144), chairman = c.u32(destination + 128);
    require(manager && chairman && manager != person, "ABC manager and chairman");
    for (auto p : {manager, chairman}) c.put64(index + 8 * c.u32(p), ~0ull);

    AwardHistory disk;
    World world(initial);
    guest::Cpu o(world.state());
    disk.invoke(world, 0x103859e0, {history, person, opponent});
    require(disk.size() == 60 && disk.word(8) == key && disk.word(12) >> 24 == 6 &&
            disk.word(16) == 2219 && disk.word(56) == Word(-1), "First cap");
    disk.invoke(world, 0x103864b0, {history, person, club, destination});
    require(disk.size() == 180 && disk.word(56) == 120 && disk.word(72) >> 24 == 105 &&
            disk.word(68) == 29 && disk.word(92) == key && disk.word(132) >> 24 == 106 &&
            disk.word(128) == 29 && disk.word(136) == key && disk.word(176) == Word(-1),
            "Manager and player loan records");
    disk.invoke(world, 0x10382890, {history, manager, destination, 0});
    require(disk.size() == 300 && disk.size(AwardHistory::clubs) == 56 &&
            disk.word(192) >> 24 == 150 && disk.word(252) >> 24 == 151 &&
            disk.word(260) == c.u32(manager) &&
            disk.word(8, AwardHistory::clubs) >> 24 == 150 &&
            disk.word(12, AwardHistory::clubs) == c.u32(manager), "Employment in both files");
    world.compare("Append to two history files");
    const auto read = [&](bool team, Word target, Word mask, Word count) {
        const record_list::List list{disk.invoke(world, team ? 0x10386be0 : 0x10386a40,
                                               {history, target, mask}, AwardHistory::Access::read)};
        require(list.address && o.u16(list.size_field()) == count, "History event count");
        return o.u32(o.u32(list.first()));
    };
    read(false, person, 0, 2);
    require(o.u8(read(false, person, 1, 1) + 12) == 6, "International filter");
    require(o.u8(read(false, person, 4, 1) + 12) == 106, "Transfer filter");
    require(o.u8(read(false, manager, 8, 1) + 12) == 150, "Staff job filter");
    require(o.u8(read(false, chairman, 8, 1) + 12) == 151, "Chairman job filter");
    require(o.u8(read(true, destination, 8, 1) + 8) == 150, "Club job filter");
    world.compare("Read and filter history");
    world.check_corruption(index + 4);
    std::cout << "History bytes " << disk.size() << " staff, " << disk.size(AwardHistory::clubs) << " club\n";
}
struct Clock final : CodeFragmentBoundaryObserver {
    unsigned calls = 0;
    void enter(const State&, std::uint32_t, bool) override {}
    void leave(State&, std::uint32_t, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        if (std::string_view(name) == "CarbonLib::GetDateTime") s.memory.write<4>(s.r<4>(12), 3000000000u);
        else return false;
        ++calls;
        s.pc = s.r<4>(4128);
        return true;
    }
};

// Sort the real 20-club field through the transition vector. Use different
// leaders for the two periods and a high scorer who has not played a game.
void selections(const State& snapshot) {
    auto initial = clone(snapshot);
    guest::Cpu c(*initial);
    const Word history = c.u32(c.toc(-0x7b48)), league = c.u32(c.u32(c.toc(-0x7b5c)) + 7 * 4);
    const Word table = c.u32(league + 176), records = c.u32(history + 8), list = match + 0xe80;
    require(c.u16(league + 62) == 20 && c.u8(league + 67) == 2, "English league table");
    Word monthly = 0;
    for (Word i = 0; i < 20; ++i) {
        const Word team = c.u32(table + i * 68), manager = c.u32(team + 144), key = c.u32(team);
        c.put32(list + i * 4, team);
        const Word position = key == 550 ? c.u32(c.toc(-0x79f4)) + 15 : c.u32(c.u32(manager + 28));
        const Word row = records + position * 220;
        require(c.u32(row + 140) == c.u32(manager), "Active manager record");
        // At the August date Arsenal's manager passes two weeks but
        // has yet to complete 28 weeks. Derby has zero credited games.
        if (key == 550) monthly = manager;
        const Word annual = key == 550 ? 60 : key == 1723 ? 55 : key == 3141 ? 50 :
                            key == 1421 ? 45 : key == 3226 ? 40 : i;
        c.put32(row + 196, annual);
        c.put32(row + 216, key == 550 ? 100 : i);
        c.put16(row + 148, key == 1723 ? 0 : 2);
    }
    require(monthly, "Manager with a short appointment");
    World world(*initial);
    require(world.invoke(0x103889e0, {history, 7}) == monthly, "Monthly manager");
    require(world.invoke(0x10388b80, {history, list, 20}) == 3, "Three eligible managers");
    guest::Cpu o(world.state());
    require(o.u32(o.u32(list)) == 3141 && o.u32(o.u32(list + 4)) == 1421 &&
            o.u32(o.u32(list + 8)) == 3226, "Sorted eligible managers");
    world.compare("Monthly and annual standings");
    world.check_corruption(list);
}

// Controlled match using the league and manager records of the captured week.
// The result updates four separate accumulators before either ranking closes.
void results(State& initial, WorldRules rules) {
    guest::Cpu c(initial);
    const auto history = c.u32(c.toc(-0x7b48)), clubs = c.u32(c.toc(-0x7be8));
    const auto home = clubs + 1723 * 584, away = clubs + 550 * 584, league = c.u32(home + 48);
    const auto records = c.u32(history + 8);
    const auto host = records + c.u32(c.u32(c.u32(home + 144) + 28)) * 220;
    const auto visitor = records + (c.u32(c.toc(-0x79f4)) + 15) * 220;
    const auto hall = c.u32(c.toc(-0x7414));
    require(c.u32(league) == 7 && c.u32(away + 48) == league && c.u32(host + 140) == 10272 &&
            c.u32(visitor + 140) == 54648 && c.u32(visitor + 196) == 558, "Derby and Arsenal managers");
    c.put16(home + 492, 6001);
    c.put32(match, 7);
    c.put32(match + 20, league);
    c.put32(match + 28, home);
    c.put32(match + 32, away);
    c.put8(match + 58, 2);
    c.put8(match + 66, -1);
    c.put8(match + 68, 3);
    c.put8(match + 71, -1);
    c.put8(match + 72, -1);
    for (Word side : {0, 1}) {
        const auto stats = reports + side * 0x664;
        c.put8(stats + 0x120, side ? 3 : 0);
        c.put8(stats + 0x128, side ? 9 : 2);
        c.put8(stats + 0x129, side ? 6 : 1);
        c.put8(stats + 0x12a, 1);
    }
    c.put32(country, c.u32(away + 44));
    c.put16(january + 2, 2002);
    World world(initial, rules);
    guest::Cpu o(world.state());
    world.invoke(0x10381630, {history, match, reports});
    for (Word field : {192, 212, 216})
        require(o.u32(host + field) == c.u32(host + field) + 136 &&
                o.u32(visitor + field) == c.u32(visitor + field) + 1944, "Separate match points");
    const Word visitorSeason = rules == WorldRules::play ? 2502 : 694;
    require(o.u32(host + 196) == 1364 && o.u32(visitor + 196) == visitorSeason, "Season points");
    world.compare("League points");
    auto submit = [&](Word entry, Word arg) {
        Clock clock;
        world.invoke_with(entry, {history, arg}, {}, [&](State& state, auto call) {
            Scope<CodeFragmentBoundaryObserver> scope(state.code_fragment_observer, &clock);
            return call();
        });
        require(clock.calls && clock.calls % 3 == 0, "Ranking timestamp");
    };
    submit(0x103861e0, country);
    require(o.u32(hall + (700 + 17) * 120 + 104) == visitorSeason && !o.u32(visitor + 196) &&
            o.u32(visitor + 192) == 4217, "Season ranking and reset");
    world.compare("Domestic season");
    submit(0x103868c0, january);
    require(o.u32(hall + 17 * 120 + 104) == 4217 && !o.u32(visitor + 192) &&
            !o.u32(visitor + 212) && !o.u32(visitor + 216), "Calendar ranking and reset");
    world.compare("January rankings");
    world.check_corruption(hall + 17 * 120 + 104);
    std::cout << "Away manager: 1944 monthly, " << visitorSeason << " domestic and 4217 calendar\n";
}

// Use the actual report consumer, with only a club history to publish.
// The untouched side has its own match adjustment in the same report.
void podium(const State& initial, WorldRules rules, Word place, bool away, int rating, int adjustment, int bonus) {
    constexpr Word entries[] = {0x10383410, 0x10383b70, 0x10384020};
    auto s = clone(initial);
    guest::Cpu c(*s);
    const Word history = c.u32(c.toc(-0x7b48)), clubs = c.u32(c.toc(-0x7be8));
    const Word home = clubs + 1723 * 584, visitor = clubs + 550 * 584;
    const Word team = away ? visitor : home, opponent = away ? home : visitor;
    const Word competition = c.u32(home + 48);
    c.put32(match, c.u32(competition));
    c.put32(match + 20, competition);
    c.put16(competition + 24, 16);
    c.put32(match + 28, home);
    c.put32(match + 32, visitor);
    c.put32(c.toc(-0x7b94), 0);
    c.put8(c.toc(-0x797c), 0);
    c.put16(team + 492, rating);
    c.put32(team + 144, 0);
    c.put32(team + 128, 0);
    c.put64(c.u32(history + 16) + 8 * c.u32(team), ~0ull);
    for (Word i = 0; i < 50; ++i) c.put32(team + 152 + 4 * i, 0);
    for (Word i : {0, 1}) {
        const Word side = reports + i * 0x664;
        c.put32(reports + i * 4, c.u32(i ? visitor : home));
        c.put32(side + 392, Word(-1));
        c.put16(side + 402, i == away ? rating + adjustment : 7191);
        for (Word j = 0; j < 20; ++j) c.put32(side + 404 + 76 * j, Word(-1));
    }
    World world(*s, rules);
    AwardHistory disk;
    disk.invoke(world, entries[place], {history, team, match, reports});
    world.compare("Cup podium");
    guest::Cpu out(world.state());
    require(out.i16(team + 492) == rating + bonus && disk.size(AwardHistory::clubs) == 56 &&
            disk.word(8, AwardHistory::clubs) >> 24 == place, "Immediate podium credit and history");
    // MATCH_DAY uses its own ABI contract (including argument registers,
    // excluding scratch registers). STAFF_RECORDS above is byte-exact.
    const auto report = [&](bool original) {
        auto copy = clone(world.state());
        guest::Cpu cpu(*copy);
        match_day_diagnostics(*copy).original = original;
        cpu.set({{3, match}, {4, reports}});
        cpu.set_lr(return_sentinel);
        copy->pc = 0x101ced90;
        copy->budget = copy->executed + 5'000'000;
        run_until(*copy, return_sentinel);
        require(copy->pc == return_sentinel && cpu.sp() == out.sp() && cpu.r(2) == toc, "Match report return");
        return copy;
    };
    auto applied = report(false);
    if (rules == WorldRules::equivalence) {
        auto reference = report(true);
        compare_family(match_day_diagnostics(*reference), match_day_diagnostics(*applied), "Match report routes");
        abi(reference->registers, applied->registers, 0x101ced90, false, "Match report");
        memory(*reference, *applied, "Match report");
    }
    guest::Cpu after(*applied);
    const int expected = rating + adjustment + (rules == WorldRules::play ? bonus : 0);
    require(after.i16(team + 492) == expected && after.i16(opponent + 492) == 7191, "Cup gain after report");
    std::cout << "Place " << place + 1 << " club rating " << rating << " -> " << rating + bonus
              << " -> " << expected << '\n';
}
} // namespace cm::checks::histories

int main(int argc, char** argv) try {
    using namespace cm::checks::histories;
    const bool play = argc == 3 && std::string_view(argv[2]) == "--play";
    require(argc == 2 || play || (argc == 3 && std::string_view(argv[2]) == "--league"), "Expected a captured week");
    require(play == rule_fixes_enabled(), "Unexpected staff record rules");
    auto initial = std::make_unique<State>();
    load_match_snapshot(*initial, argv[1]);
    guest::Cpu(*initial).set(2, toc);
    cm::checks::map_world_scratch(*initial, match, 4096);
    if (argc == 3) {
        const auto rules = play ? WorldRules::play : WorldRules::equivalence;
        if (!play) selections(*initial);
        podium(*initial, rules, 0, false, 6200, 19, 750);
        podium(*initial, rules, 1, true, 6200, -19, 350);
        podium(*initial, rules, 2, false, 6200, 0, 200);
        podium(*initial, rules, 0, true, 7990, 19, 10);
        podium(*initial, rules, 0, false, 8498, 19, 0);
        results(*initial, rules);
    } else histories(*initial);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
