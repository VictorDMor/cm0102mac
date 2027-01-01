#include "support/award_history.hpp"
#include "compat/zipdir/member.hpp"
#include "compat/linked_text/layout.hpp"
#include "match_replay.hpp"
#include "month_award_adapter.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::award {
using namespace cm::checks::isolated;
using namespace cm::aot::zipdir;
using World = DeterministicWorld<month_award::entries, month_award_diagnostics, RandomDraws::compare>;
constexpr Word calendar = world_scratch, table = calendar + 0x200, rows = table + 0x20,
               reader = calendar + 0x4000, writer = reader + Member::bytes, bytes = 12 * 12 + 1;

struct Season {
    Word prize, league, firstClub, secondClub, inbox, queue, indices;
};

Season seed(State& initial, Word games) {
    map_world_scratch(initial, calendar, 0x150000);
    guest::Cpu c(initial);
    c.set(2, toc);
    const auto people = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
    const auto first = people, second = people + 3 * 112;
    const auto firstClub = c.u32(first + 36), secondClub = c.u32(second + 36);
    const auto division = c.u32(firstClub + 48);
    require(c.u32(first + 20) && c.u32(second + 20) && division && division == c.u32(secondClub + 48),
            "Two players in the same captured division");
    // Give the active manager a club in the award's division only in
    // this copy. Keep his real inbox, news queue and player records.
    const auto manager = people + (count - 1) * 112;
    require(c.u8(manager + 0x6b) == 1, "Captured human manager");
    const auto ui = c.toc(-0x7bb0);
    require(c.u32(ui + 4) == manager, "First profile owns the captured manager");
    // The week snapshot is between managers. Select the matching
    // profile before resolving names and links in its inbox.
    c.put16(ui + 0x2c58, 0);
    c.put32(manager + 36, firstClub);
    const auto queue = c.u32(c.toc(-0x7bf0)), inbox = c.u32(queue + 8) + 15 * 12;
    const auto records = c.u32(c.toc(-0x7b48)), indices = c.u32(records + 12);
    require(c.u32(c.u32(records) + 4) == 56, "Staff history record size");
    for (Word id : {0, 3}) {
        c.put32(indices + 8 * id, Word(-1));
        c.put32(indices + 8 * id + 4, Word(-1));
    }
    c.put32(table, rows);
    c.put32(table + 4, 2);
    c.put32(table + 8, 2);
    c.put8(table + 12, 10);
    c.put16(table + 14, 2001);
    for (Word i : {0, 1}) {
        const Word at = rows + i * 12;
        c.put32(at, i * 3);
        c.put32(at + 4, c.u32(division));
        c.put16(at + 8, games * (i ? 5 : 9));
        c.put8(at + 10, games);
        c.put8(at + 11, c.u16(people + 3 * i * 112 + 0x5c));
    }
    c.put8(writer + Member::format, rules::compressed);
    c.put8(writer + Member::mode, 1);
    c.put32(writer + Member::members, 1);
    c.put8(reader + Member::format, rules::compressed);
    c.put32(reader + Member::members, 1);
    c.put32(Member{reader}.entry(0) + Directory::length, bytes);
    return {c.u32(c.toc(-0x6bcc)), c.u32(division), c.u32(firstClub), c.u32(secondClub), inbox, queue, indices};
}

Word exercise(const State& snapshot, Word games, Word shift, bool wrap) {
    auto initial = clone(snapshot);
    const auto data = seed(*initial, games);
    guest::Cpu start(*initial);
    if (wrap) start.put32(start.toc(-0x7b84), start.u32(start.toc(-0x7b88)));
    start.put32(start.toc(-0x7b90), start.u32(start.toc(-0x7b90)) + shift);
    AwardHistory history;
    World world(*initial);
    guest::Cpu c(world.state());
    const Word slot = calendar + 0x20 + 3 * 12;
    require(world.invoke(0x10442920, {calendar, 0, 1, data.prize, 5000, 1500, data.league, 7},
                         {2001, 4, 2002, 0, 1}) == calendar, "Construct monthly player award");
    require(c.u8(calendar + 0xb0) == 10 && c.u8(slot + 8) == 10 && c.u16(slot + 10) == 2001,
            "November in an August through May season");
    const auto item = c.u32(data.queue) + 0xe4 * c.u32(data.inbox + 4);
    const auto unread = c.u32(data.inbox + 8);
    history.invoke(world, 0x10442d60, {calendar, table, Word(-1)});
    world.compare("Monthly award inbox and staff record");
    const Word key = games == 2 ? 3 : 0;
    const Word club = games == 2 ? data.secondClub : data.firstClub;
    require(c.u32(slot) == key && c.u32(slot + 4) == club, "Two appearances tie, three compare rating");
    require(c.u32(data.inbox + 8) == unread + 1 && c.u32(item) == 27 && c.u32(item + 16) == key &&
                c.u32(item + 32) == club && c.u32(item + 36) == 10 && c.u32(item + 40) == 2001 &&
                c.u32(item + 48) < 3, "Live inbox winner, club, date and variant");
    require(history.size() == 60 && history.word(8) == club && (history.word(12) >> 24) == 0x33 &&
                history.word(16) == data.prize && history.word(20) == 10 && history.word(24) == 2001 &&
                history.word(56) == Word(-1) && !c.u32(data.indices + key * 8) &&
                !c.u32(data.indices + key * 8 + 4), "On-disk record and index");

    const auto cursor = c.u32(c.toc(-0x7b84));
    const auto draws = world.state().rng_calls;
    for (Word mode : {0, 1}) {
        const Word doc = calendar + 0x300 + mode * 8;
        world.invoke(0x10443290, {calendar, item, doc, mode});
        const auto text = c.u32(doc);
        const record_list::List links{c.u32(doc + 4)};
        require(text && c.u8(text) && links.address && c.u16(links.size_field()), "Linked award text");
        const auto team = c.u32(c.toc(-0x7be8)) + club * 584;
        const auto winner = c.u32(c.toc(-0x7be0)) + key * 112;
        const auto prize = c.u32(calendar + 8);
        auto node = c.u32(links.first());
        for (auto [kind, target] : std::array<std::pair<Word, Word>, 5>{{
                 {2005, team}, {2007, winner}, {2007, winner}, {2004, prize}, {2004, prize}}}) {
            require(node, "Missing link");
            const linked_text::Link link{c.u32(node)};
            require(c.u32(link.kind()) == kind && c.u32(link.id()) == target, "Wrong link destination");
            node = c.u32(record_list::Node{node}.successor());
        }
        require(!node, "Unexpected extra link");
    }
    require(c.u32(c.toc(-0x7b84)) == cursor && world.state().rng_calls == draws, "No draws during display");
    world.compare("News headline, article and links");
    const Word variant = c.u32(item + 48);

    require(world.invoke(0x10442c40, {calendar, writer}) == 1 && c.u32(writer + Member::position) == bytes &&
                c.u32(Member{writer}.entry(0) + Directory::length) == bytes, "Fixed monthly archive size");
    // The compressor can hold a byte until the next member write.
    world.invoke(0x10442c40, {calendar, writer});
    const auto size = c.u32(writer + Member::buffered);
    require(size && size < 512, "Compressed award size");
    const auto packed = world.state().memory.copy_out(writer + Member::out, size);
    const auto expected = world.state().memory.copy_out(calendar + 0x20, bytes);
    world.compare("Compressed award");
    world.invoke(0x10442f70, {calendar, 2002});
    require(c.u32(slot) == Word(-1) && c.u32(slot + 4) == Word(-1) && c.u16(slot + 10) == 2002,
            "Next season clears November");
    world.invoke_with(0x10442ae0, {calendar, reader}, {}, [&](State& s, auto load) {
        s.memory.copy_in(reader + Member::in, packed);
        guest::Cpu(s).put32(reader + Member::available, size);
        return load();
    });
    require(world.state().memory.copy_out(calendar + 0x20, bytes) == expected, "All slots restored");
    world.compare("Restore award calendar");

    // A second request for the same date sorts the table again. It can
    // replace the slot while the first entry remains in staff history.
    if (games == 2) {
        history.invoke(world, 0x10442d60, {calendar, table, Word(-1)});
        require(!c.u32(slot) && c.u32(slot + 4) == data.firstClub && c.u32(data.inbox + 8) == unread + 2 &&
                    history.size() == 120 && history.word(8) == data.secondClub && history.word(68) == data.firstClub &&
                    c.u32(data.indices) == 60 && !c.u32(data.indices + 24), "Second award for the same month");
    }
    world.invoke(0x10442a80, {calendar, 0});
    world.compare("Monthly award destruction");
    std::cout << "Monthly award " << world.checked_calls() << " calls, games=" << games << " winner=" << key
              << " variant=" << variant << " wrap=" << wrap << " history=" << history.size() << '\n';
    world.check_corruption(slot + 10);
    return variant;
}
} // namespace cm::checks::award

int main(int argc, char** argv) try {
    using namespace cm::checks::award;
    require(argc == 2, "Expected a captured week");
    auto initial = std::make_unique<State>();
    load_match_snapshot(*initial, argv[1]);
    std::set<Word> variants;
    variants.insert(exercise(*initial, 2, 0, false));
    variants.insert(exercise(*initial, 3, 0, false));
    variants.insert(exercise(*initial, 3, 1, false));
    variants.insert(exercise(*initial, 3, 2, false));
    require(variants.size() == 3, "Exercise each story variation");
    exercise(*initial, 3, 0, true);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
