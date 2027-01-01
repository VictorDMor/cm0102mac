#include "compat/linked_text/layout.hpp"
#include "compat/zipdir/member.hpp"
#include "formation.hpp"
#include "match_replay.hpp"
#include "support/award_history.hpp"
#include "support/world_scratch.hpp"
#include "team_award_adapter.hpp"

#include <algorithm>
#include <bit>
#include <set>

namespace cm::checks::teams {
using namespace cm::checks::isolated;
using namespace cm::aot::zipdir;
using World = DeterministicWorld<team_award::entries, team_award_diagnostics, RandomDraws::compare>;

constexpr Word award = world_scratch, restored = award + 0x300, start = award + 0x600, end = start + 8,
               document = award + 0x700, pitch = award + 0x1000, reader = award + 0x4000,
               writer = reader + Member::bytes;
struct Prize {
    Word group, slot, id, local, global, division;

    void check(guest::Cpu& c) const {
        const auto groups = c.u32(c.u32(c.toc(-0x7bb4)) + 8);
        const auto nation = c.u32(groups + 4 * group);
        const auto object = c.u32(c.u32(nation + 4) + 4 * slot);
        require(c.u32(object) == c.toc(-0x61b4) && c.u32(c.u32(object + 8)) == id &&
                    c.u32(c.u32(object + 12)) == division && c.u32(object + 16) == group && c.u32(object + 20) == slot &&
                    c.u16(object + 24) == local && c.u16(object + 26) == global && c.u8(object + 28) == 1 &&
                    c.u8(object + 40) == 1, "Live team prize settings");
    }
};
constexpr Prize german{10, 6, 196, 0, 0, 16}, english{7, 2, 19, 4000, 500, 7},
                annualEnglish{7, 7, 7, 6500, 2500, 7};

struct Selection {
    Word staff, club, indices, inbox, item, previous, clubId;
    static constexpr Word weekly = 14;
    std::array<Word, 18> players{};
    Prize prize() const { return clubId == 0 ? german : english; }
    Word person(Word i) const { return staff + players[i] * 112; }
};

Selection seed(State& initial, Word first, Word number, bool reserve) {
    map_world_scratch(initial, award, 0x150000);
    guest::Cpu c(initial);
    c.set(2, toc);
    const auto staff = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
    const auto human = staff + (count - 1) * 112, ui = c.toc(-0x7bb0);
    const auto team = c.u32(staff + first * 112 + 36), current = c.u32(human + 36);
    require(c.u8(human + 0x6b) == 1 && c.u32(ui + 4) == human, "Captured manager");
    const Word expected = first == 1142 ? 0 : first == 0 ? 1580 : 550;
    require(team && c.u32(team) == expected && c.u32(team + 48) &&
                c.u32(c.toc(-0x7be8)) + c.u32(team) * 584 == team, "Real club in the captured database");
    // Give the human the selected club on these copies. Keep the players
    // and employers from the recording, supplying the roles and grades.
    c.put32(human + 36, team);
    c.put32(team + 0x90, human);
    c.put16(ui + 0x2c58, 0);
    const auto queue = c.u32(c.toc(-0x7bf0)), inbox = c.u32(queue + 8) + 15 * 12;
    const auto indices = c.u32(c.u32(c.toc(-0x7b48)) + 12);
    Selection data{staff, team, indices, inbox, c.u32(queue) + 228 * c.u32(inbox + 4), c.u32(inbox + 8), c.u32(team)};
    auto other = 0u, teammate = first;
    for (Word i = 0; i < data.players.size(); ++i) {
        const bool own = reserve ? i == 11 : i < number;
        Word& next = own ? teammate : other;
        while (next < count) {
            const auto p = staff + 112 * next, employer = c.u32(p + 36);
            if (c.u32(p + 20) && employer && (own || employer != current) && (employer == team) == own &&
                c.u32(employer + 48) == c.u32(team + 48)) break;
            ++next;
        }
        require(next < count, "Eligible captured staff");
        data.players[i] = next++;
        c.put32(indices + 8 * data.players[i], Word(-1));
        c.put32(indices + 8 * data.players[i] + 4, Word(-1));
    }
    c.put16(start, 346);
    c.put16(start + 2, 2002);
    c.put16(end, 353);
    c.put16(end + 2, 2002);
    c.put8(writer + Member::format, rules::compressed);
    c.put8(writer + Member::mode, 1);
    c.put32(writer + Member::members, 1);
    c.put8(reader + Member::format, rules::compressed);
    c.put32(reader + Member::members, 1);
    return data;
}

void pick(World& world, const Selection& data, Word shape) {
    guest::Cpu c(world.state());
    const auto p = data.prize();
    require(c.u32(c.u32(data.club + 48)) == p.division, "League for the weekly selection");
    require(world.invoke(0x1044a5d0, {award, p.group, p.slot, p.id, p.local, p.global, p.division, 1},
                         {shape, 0, 1}) == award,
            "Fresh team award");
    world.invoke(0x1044bce0, {award, pitch});
    for (Word i = 0; i < 11; ++i)
        require(c.u16(pitch + formation::field::position + i * 2) &&
                    c.u16(pitch + formation::field::position + i * 2) == c.u16(pitch + formation::field::position_with_ball + i * 2),
                "The same role with and without the ball");
    world.invoke(0x1044b420, {award, 2002});
    require(c.u16(award + 0x286) == 2001 && c.u16(award + 0x28e) == 2002, "Yearly period");
    world.invoke(0x1044b3d0, {award, start, end, end});
    for (Word i = 0; i < Selection::weekly; ++i) {
        const Word player = data.person(i), employer = c.u32(player + 36), role = c.u16(award + 42 + i * 2);
        const auto done = world.invoke_with(0x1044aca0, {award, player, employer, 0, role}, {}, [=](State& s, auto call) {
            guest::Cpu(s).set_f(1, 10.0 - i * 0.125);
            return call();
        });
        const auto at = award + 84 + i * 28;
        require(done == (i == 13) && c.u8(award + 660) == i + 1 && c.u32(at) == data.players[i] &&
                    c.u32(at + 16) == c.u32(employer) && c.f32(at + 24) == 10.0 - i * 0.125, "Ranked team place");
    }
    world.compare("Team selection, shape and dates");
}

void roundTrip(World& world, const Selection& data, Word shape) {
    guest::Cpu c(world.state());
    constexpr Word bytes = 597;
    world.invoke_with(0x1044aa30, {award, writer}, {}, [&](State& s, auto call) {
        guest::Cpu(s).put32(Member{reader}.entry(0) + Directory::length, bytes);
        return call();
    });
    require(c.u32(writer + Member::position) == bytes && c.u32(Member{writer}.entry(0) + Directory::length) == bytes,
            "Complete team archive");
    world.invoke(0x1044aa30, {award, writer});
    const auto n = c.u32(writer + Member::buffered);
    require(n && n < 2048, "Compressed team data");
    const auto packed = world.state().memory.copy_out(writer + Member::out, n);
    const auto p = data.prize();
    world.invoke_with(0x1044a5d0, {restored, p.group, p.slot, p.id, p.local, p.global, p.division, 1},
                      {shape, reader, 1},
                      [&](State& s, auto call) {
        s.memory.copy_in(reader + Member::in, packed);
        guest::Cpu(s).put32(reader + Member::available, n);
        return call();
    });
    require(c.u32(reader + Member::position) == bytes &&
                world.state().memory.copy_out(award, 680) == world.state().memory.copy_out(restored, 680),
            "Reloaded roster, padding, masks and configuration");
    world.compare("Compressed team round trip");
}

struct Reputation {
    int home, current, world;
    bool operator==(const Reputation&) const = default;
};

Reputation reputation(guest::Cpu& c, Word player) {
    const auto profile = c.u32(player + 20);
    return {c.i16(profile + 8), c.i16(profile + 10), c.i16(profile + 12)};
}

void publish(World& world, const Selection& data, Word number, bool reserve) {
    AwardHistory disk;
    guest::Cpu c(world.state());
    std::array<Reputation, Selection::weekly> expected;
    for (Word i = 0; i < expected.size(); ++i) {
        auto& r = expected[i];
        const auto person = data.person(i);
        r = reputation(c, person);
        if (i >= 11 || !data.clubId) continue;
        const bool domestic = c.u32(person + 12) == c.u32(c.u32(person + 36) + 44);
        r.home = domestic ? std::clamp(r.home + 400, 4000, 10000) : std::clamp(r.home + 112, 2250, 10000);
        r.current = std::clamp(r.current + 400, 4000, 10000);
        r.world = std::clamp(r.world + 25, 500, 10000);
    }
    disk.invoke(world, 0x1044b4b0, {restored});
    for (Word i = 0; i < expected.size(); ++i)
        require(reputation(c, data.person(i)) == expected[i], "Weekly reputation by country, nationality and role");
    world.compare("Team award and individual records");
    require(disk.size(AwardHistory::teams) == 584 && disk.size() == 11 * 60 && disk.word(580, AwardHistory::teams) == Word(-1),
            "One team and eleven staff records");
    require(!c.u8(restored + 660) && c.u32(restored + 84) == Word(-1), "Retire the published team");
    for (Word i = 0; i < Selection::weekly; ++i) {
        const auto club = c.u32(c.u32(data.person(i) + 36)), id = data.players[i];
        require(disk.word(28 * i, AwardHistory::teams) == id && disk.word(28 * i + 16, AwardHistory::teams) == club,
                "Team row retains its club including index zero");
        const auto at = i < 11 ? i * 60 : Word(-1);
        require(c.u32(data.indices + 8 * id) == at && c.u32(data.indices + 8 * id + 4) == at,
                "Only starters get an individual record");
        if (i < 11)
            require(disk.word(at + 8) == (club ? club : Word(-1)) && disk.word(at + 12) >> 24 == 0x32 &&
                        disk.word(at + 16) == data.prize().id && disk.word(at + 20) == 2002, "Staff award and missing club zero");
    }
    require(c.u32(data.inbox + 8) == data.previous + 1 && c.u32(data.item) == 27 &&
                c.u32(data.item + 24) == number && c.u32(data.item + 28) == c.u32(data.club),
            "One club story including reserves");
    if (number <= 3)
        for (Word i = 0; i < number; ++i)
            require(c.u32(data.item + 32 + 16 * i) == data.players[reserve ? 11 : i], "Selected name in story");
    const record_list::List list{disk.invoke(world, 0x1044b650, {restored}, AwardHistory::Access::read)};
    require(list.address && c.u16(list.size_field()) == 1 &&
                world.state().memory.copy_out(c.u32(c.u32(list.first())), 580) ==
                    world.state().memory.copy_out(award + 84, 580), "Full team loaded from file");
    world.compare("Team history read");

    // Treat the other copy as next week's complete but unpublished
    // selection. Both entries should be visible in chronological order.
    world.invoke_with(0x1044b3d0, {award, start, end, end}, {}, [&](State& s, auto run) {
        guest::Cpu cpu(s);
        cpu.put32(award + 668, cpu.u32(restored + 668));
        cpu.put32(award + 672, cpu.u32(restored + 672));
        cpu.put16(start, 353);
        cpu.put16(end, 360);
        return run();
    });
    const record_list::List both{disk.invoke(world, 0x1044b650, {award}, AwardHistory::Access::read)};
    require(both.address && c.u16(both.size_field()) == 2 &&
                c.u16(c.u32(c.u32(both.first())) + 560) == 346 &&
                world.state().memory.copy_out(c.u32(c.u32(both.last())), 580) ==
                    world.state().memory.copy_out(award + 84, 580), "Stored and current teams");
    world.compare("Pending selection appended only in memory");
}

std::string label(guest::Cpu& c, Word address) {
    std::string value;
    for (Word i = 0; i < 4096 && c.u8(address + i); ++i) value.push_back(char(c.u8(address + i)));
    require(!value.empty() && value.size() < 4096, "Expected a terminated news label");
    return value;
}

void describe(World& world, const Selection& data, Word number, bool reserve) {
    guest::Cpu c(world.state());
    const auto draws = world.state().rng_calls;
    const auto cursor = c.u32(c.toc(-0x7b84));
    const auto title = c.u32(restored + 8);
    const auto first = data.person(reserve ? 11 : 0);
    std::string story;
    for (Word mode : {0, 1, 2}) {
        const bool stale = mode == 2;
        if (stale && number > 3) break;
        const auto doc = document + mode * 8;
        world.invoke_with(0x1044b910, {restored, data.item, doc, mode != 0}, {}, [&](State& s, auto run) {
            if (stale) {
                // Substitute a different first-name key in the live player
                // only. The stored story should no longer link that player.
                guest::Cpu cpu(s);
                const auto other = cpu.u32(data.person(10) + 40);
                require(other && other != cpu.u32(first + 40), "Different first name");
                cpu.put32(first + 40, other);
            }
            return run();
        });
        const auto text = label(c, c.u32(doc));
        const record_list::List links{c.u32(doc + 4)};
        const auto people = number > 3 ? 1 : number - stale;
        require(links.address && c.u16(links.size_field()) == 1 + (mode ? people : 0), "Team story link count");
        auto node = c.u32(links.first());
        auto next = [&](Word kind, Word target) {
            require(node, "Missing team story link");
            const linked_text::Link link{c.u32(node)};
            require(c.u32(link.kind()) == kind && c.u32(link.id()) == target && text.contains(label(c, link.at)),
                    "Team story label and destination");
            node = c.u32(record_list::Node{node}.successor());
        };
        if (mode) {
            if (number > 3) next(2005, data.club);
            else for (Word i = stale; i < number; ++i) next(2007, data.person(reserve ? 11 : i));
            if (stale) require(story == text, "Old team story retains the displayed name");
            else story = text;
        }
        next(2004, title);
        require(!node, "Extra team story link");
    }
    require(c.u32(c.toc(-0x7b84)) == cursor && world.state().rng_calls == draws, "No draws during display");
    world.compare("Team story and links");
}

#include "midfield.hpp"

// The Arsenal recording starts with the human away. Only a
// present manager gets a story for the same team.
void absence(World& world, const Selection& data) {
    guest::Cpu c(world.state());
    const auto table = c.u32(c.toc(-0x7a54)), record = c.u32(table) + 15 * 0xa65c;
    require(c.u32(table + 4) == 16 && c.u8(record + 0x9984) && c.u32(table + 12) == 1, "Manager away");
    const auto team = world.state().memory.copy_out(award + 84, 580);
    world.invoke(0x1044b6f0, {award});
    require(c.u32(data.inbox + 8) == data.previous && team == world.state().memory.copy_out(award + 84, 580),
            "No notification or consumed club while away");
    world.compare("Manager absent");
    world.invoke_with(0x1044b3d0, {award, start, end, end}, {}, [&](State& s, auto run) {
        guest::Cpu cpu(s);
        cpu.put8(record + 0x9984, 0);
        cpu.put32(table + 12, 0);
        return run();
    });
}

void exercise(const State& snapshot, Word first, Word number, bool reserve, Word shape, bool foreign = false) {
    auto initial = clone(snapshot);
    const auto data = seed(*initial, first, number, reserve);
    // In this pair only the first nationality changes, using Keller's.
    if (foreign) {
        guest::Cpu c(*initial);
        const auto home = c.u32(data.club + 44), other = c.u32(data.staff + 1142 * 112 + 12);
        require(c.u32(data.person(0) + 12) == home && other && other != home, "Foreign player control");
        c.put32(data.person(0) + 12, other);
    }
    World world(*initial);
    if (first == 1429) {
        guest::Cpu c(world.state());
        for (const auto& prize : {english, german, annualEnglish}) prize.check(c);
    }
    pick(world, data, shape);
    if (first == 1429) absence(world, data);
    roundTrip(world, data, shape);
    publish(world, data, number, reserve);
    if (first == 0) {
        const Reputation expected{foreign ? 7562 : 7850, 7850, 3025};
        guest::Cpu c(world.state());
        require(reputation(c, data.person(0)) == expected, "First nationality affects home only");
    }
    if (first == 1429) league(world, data, false);
    describe(world, data, number, reserve);
    if (!reserve && number == 1 && !data.clubId) rotations(world, data, false);
    world.invoke(0x1044a6d0, {restored, 0});
    world.invoke(0x1044a6d0, {award, 0});
    world.compare("Retire both awards");
    std::cout << "Team award " << world.checked_calls() << " calls, shape=" << shape << " number=" << number
              << " reserve=" << reserve << " foreign=" << foreign << '\n';
    world.check_corruption(data.item + 28);
}
} // namespace cm::checks::teams

int main(int argc, char** argv) try {
    using namespace cm::checks::teams;
    const bool play = argc == 3 && std::string_view(argv[2]) == "--play";
    require(argc == 2 || play || (argc == 3 && std::string_view(argv[2]) == "--league"), "Expected captured week");
    require(play == rule_fixes_enabled(), "Unexpected team selection rules");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    if (play) {
        const auto data = seed(*state, 1429, 1, false);
        World world(*state, WorldRules::play);
        pick(world, data, 0);
        rotations(world, data, true);
        for (bool original : {true, false}) allMidfields(world.state(), data, original);
        league(world, data, true);
        std::cout << "Eleven starters and seven reserves after one or two moves\n";
        return 0;
    }
    if (argc == 3) {
        exercise(*state, 1429, 1, false, 0);
        return 0;
    }
    exercise(*state, 1142, 1, false, 0);
    exercise(*state, 0, 1, false, 0);
    exercise(*state, 0, 1, false, 0, true);
    exercise(*state, 1142, 1, true, 1);
    exercise(*state, 1142, 2, false, 2);
    exercise(*state, 1142, 3, false, 3);
    exercise(*state, 1142, 4, false, 0);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
