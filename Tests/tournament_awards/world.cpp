#include "compat/tournament_awards/registration.hpp"
#include "tournament_awards_adapter.hpp"
#include "match_replay.hpp"
#include "year_award_adapter.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"
#include "support/award_history.hpp"

namespace cm::checks::tournament_world {
using namespace cm::checks::isolated;
namespace owner = cm::aot::tournament_awards;
using World = DeterministicWorld<owner::entries, tournament_awards_diagnostics, RandomDraws::compare>;
using guest::Cpu;
constexpr Word address(Word id) { return world_scratch + id * 32; }

struct Book {
    const owner::Tournament& tournament;
    std::span<const owner::AwardSpec> prizes;
};
constexpr Book books[] = {{owner::worldCup, owner::cupPrizes}, {owner::legacy, owner::legacyPrizes},
                          {owner::europe, owner::europeanPrizes}};

void verify(Cpu& c, const Book& book, Word group) {
    const auto& tournament = book.tournament;
    const Word id = tournament.id, list = c.u32(group + 4);
    require(c.u32(group) == c.toc(tournament.table) && list && c.u16(group + 8) == book.prizes.size() &&
            !c.u32(group + 12) && !c.u32(group + 16) && c.u8(group + 20) == tournament.kind &&
            c.u32(group + 24) == id, "Tournament identity " + std::to_string(id));
    for (Word i = 0; i < book.prizes.size(); ++i) {
        const auto& spec = book.prizes[i];
        const Word award = c.u32(list + i * 4), title = c.u32(c.toc(spec.title));
        const Word competition = spec.competition ? c.u32(c.toc(spec.competition)) : Word(-1);
        const Word record = competition == Word(-1) ? 0 : c.u32(c.toc(-0x7bbc)) + 108 * competition;
        require(award && c.u32(award + 8) == c.u32(c.toc(-0x753c)) + 104 * title &&
                c.u32(award + 12) == record && c.u32(award + 16) == id && c.u32(award + 20) == i &&
                c.u16(award + 24) == spec.localWeight && c.u16(award + 26) == spec.worldWeight &&
                c.u8(award + 28) == spec.flag, "Registered prize " + std::to_string(id) + "/" + std::to_string(i));
    }
}

void groups(World& world) {
    Cpu c(world.state());
    for (const auto& book : books) {
        const Word group = address(book.tournament.id);
        require(world.invoke(book.tournament.entry, {group, 0}) == group, "Tournament constructor");
        verify(c, book, group);
    }
    world.compare("Tournament registration");
}

void variants(const State& initial) {
    constexpr Word manager = world_scratch + 0x2000;
    for (bool legacy : {false, true}) for (bool active : {false, true}) {
        auto s = clone(initial);
        Cpu c(*s);
        const auto europe = c.u32(c.toc(-0x7520)) + 200 * c.u32(c.toc(-0x7a70));
        const auto keys = c.toc(-0x7b44);
        Word first = 0;
        for (Word i = 0; i < 34; ++i) {
            const auto nation = c.u32(keys + 76 * i);
            if (!nation || c.u32(nation + 116) != europe) continue;
            if (!first) first = nation;
            c.put8(nation + 0x120, 0);
        }
        require(first && c.u32(c.toc(-0x70f0)) != Word(-1), "European nation and current key");
        if (active) c.put8(first + 0x120, 1);
        if (legacy) c.put32(c.toc(-0x70f0), Word(-1));

        World w(*s);
        w.invoke_with(0x104365b0, {manager, 0}, {}, [](State&, auto execute) { return execute(); },
                      {owner::worldCup.entry, 1});
        w.compare("Manager constructed tournament groups");
        Cpu out(w.state());
        const Word groups = out.u32(manager + 8), international = out.u32(groups + 4);
        verify(out, books[0], out.u32(groups));
        if (legacy) verify(out, books[1], international);
        else require(out.u16(international + 8) == 6 && out.u32(out.u32(out.u32(international) + 12)) == 0x104409c0,
                     "Current international awards selected");
        if (active) verify(out, books[2], out.u32(groups + 8));
        else require(!out.u32(groups + 8), "No European awards without an active European nation");
    }
}

// Read the actual callback from the installed transition vector. Check
// the prize order with no ratings or competition statistics to publish.
struct Slots : MemoryObserver {
    Word array, count;
    std::vector<Word> seen;
    Slots(Word array, Word count) : array(array), count(count) {}
    void mapped(Word, std::uint64_t) override {}
    void written(Word, const std::uint8_t*, std::size_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void read(Word at, const std::uint8_t*, unsigned bytes) override {
        if (at >= array && at < array + 4 * count && bytes == 4) seen.push_back((at - array) / 4);
    }
};

void calendar(World& w) {
    Cpu c(w.state());
    constexpr Word date = world_scratch + 0x200;
    const auto check = [&](Word id, Word year, Word day, std::vector<Word> expected) {
        const Word group = address(id), method = c.u32(c.u32(c.u32(group) + 12));
        for (int delta : {-1, 0, 1}) {
            w.invoke_with(method, {group, date}, {}, [&](State& state, auto execute) {
                Cpu cpu(state);
                cpu.put32(cpu.u32(cpu.toc(-0x7bb4)) + 16, world_scratch + 0x1000);
                cpu.put32(cpu.u32(cpu.toc(-0x7b5c)) + 4 * cpu.u32(cpu.toc(-0x7bc0)), 0);
                cpu.put16(date, day + delta);
                cpu.put16(date + 2, year);
                cpu.put8(date + 4, year % 4 == 0);
                Slots slots(cpu.u32(group + 4), cpu.u16(group + 8));
                Scope<MemoryObserver> probe(state.memory.date_observer, &slots);
                auto result = execute();
                require(delta ? slots.seen.empty() : slots.seen == expected,
                        "Calendar " + std::to_string(id) + "/" + std::to_string(year) + "/" + std::to_string(day + delta));
                return result;
            });
        }
    };
    // Nearest Monday to July 13, once every four years.
    check(0, 1998, 193, {0, 1});
    check(0, 2002, 195, {0, 1});
    check(0, 2006, 190, {0, 1});
    check(0, 2001, 196, {});
    for (Word year : {2000, 2001, 2002}) {
        const Word leap = year == 2000;
        const bool skip = year == 2001;
        check(1, year, 125 + leap, skip ? std::vector<Word>{} : std::vector<Word>{0});
        check(1, year, 156 + leap, skip ? std::vector<Word>{} : std::vector<Word>{0, 1});
        check(1, year, 166 + leap, skip ? std::vector<Word>{} : std::vector<Word>{2, 3, 4});
        check(2, year, 166 + leap, skip ? std::vector<Word>{} : std::vector<Word>{0, 1, 2, 3});
    }
    w.compare("Tournament dates");
    require(w.checked_calls() == 54, "Six initialization and 48 calendar calls");
}
#include "podiums.hpp"
#include "cup.hpp"
} // namespace cm::checks::tournament_world

int main(int argc, char** argv) try {
    using namespace cm::checks;
    using namespace cm::checks::tournament_world;
    const bool league = argc == 3 && std::string_view(argv[2]) == "--league";
    const bool play = argc == 3 && std::string_view(argv[2]) == "--play";
    require(argc == (league || play ? 3 : 2), "Expected a recorded week");
    require(play == rule_fixes_enabled(), "Unexpected tournament rules");
    auto s = std::make_unique<State>();
    load_match_snapshot(*s, argv[1]);
    map_world_scratch(*s, world_scratch, 0x10000);
    Cpu(*s).set(2, toc);
    World world(*s);
    groups(world);
    if (play) {
        cup(world.state(), WorldRules::play);
        std::cout << "Golden Boot ordered by goals with and without starts\n";
        return 0;
    }
    variants(world.state());
    if (league) {
        standings(world.state());
        cup(world.state(), WorldRules::equivalence);
    }
    calendar(world);
    world.check_corruption(address(1) + 20);
    std::cout << "Tournament groups " << std::size(books) << ", calls " << world.checked_calls() << '\n';
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
