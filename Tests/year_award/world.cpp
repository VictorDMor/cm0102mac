#include "support/award_history.hpp"
#include "compat/zipdir/member.hpp"
#include "compat/linked_text/layout.hpp"
#include "match_replay.hpp"
#include "year_award_adapter.hpp"
#include "support/deterministic_world.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::annual {
using namespace cm::checks::isolated;
using namespace cm::aot::zipdir;
using World = DeterministicWorld<year_award::entries, year_award_diagnostics, RandomDraws::compare>;
constexpr Word award = world_scratch, restored = award + 0x100, config = award + 0x200,
               result = award + 0x300, following = result + 0x60, document = award + 0x400, reader = award + 0x4000,
               writer = reader + Member::bytes, prize = 5;
constexpr std::array<Word, 3> players{0, 3, 6};

struct Season {
    Word people, league, inbox, queue, indices;
};

Season seed(State& initial, bool brief, Word shift, bool wrap) {
    map_world_scratch(initial, award, 0x150000);
    guest::Cpu c(initial);
    c.set(2, toc);
    const auto people = c.u32(c.toc(-0x7be0)), count = c.u32(c.toc(-0x7be4));
    const auto club = c.u32(people + 36), division = c.u32(club + 48);
    const auto manager = people + (count - 1) * 112;
    const auto ui = c.toc(-0x7bb0);
    require(c.u8(manager + 0x6b) == 1 && c.u32(ui + 4) == manager, "Captured human manager");
    // Select the real profile and a club in the competition on these copies.
    c.put16(ui + 0x2c58, 0);
    c.put32(manager + 36, club);
    const auto queue = c.u32(c.toc(-0x7bf0)), inbox = c.u32(queue + 8) + 15 * 12;
    const auto records = c.u32(c.toc(-0x7b48)), indices = c.u32(records + 12);
    require(c.u32(c.u32(records) + 4) == 56 && c.u32(c.u32(c.u32(c.toc(-0x7bb4))) + 4) == 76,
            "Annual and staff history widths");
    // Substitute a real first name only. The recipient, surname, club,
    // award, places and story variant are unchanged.
    if (brief) c.put32(people + 40, c.u32(people + 906 * 112 + 40));
    c.put16(result, 2002);
    for (Word i = 0; i < players.size(); ++i) {
        const auto key = players[i], person = people + key * 112, team = c.u32(person + 36);
        require(c.u32(person + 20) && !c.u32(person + 28) && division && c.u32(team + 48) == division,
                "Captured players in the same division");
        const auto row = result + 24 * i;
        for (Word j = 0; j < 3; ++j) c.put32(row + 4 + 4 * j, c.u32(c.u32(person + 40 + 4 * j) + 32));
        c.put32(row + 16, key);
        c.put32(row + 24, c.u32(team));
        c.put32(indices + 8 * key, Word(-1));
        c.put32(indices + 8 * key + 4, Word(-1));
    }
    require((c.u32(result + 4) % 10 == 0) == brief, "First name selects story length");
    initial.memory.copy_in(following, initial.memory.copy_out(result, 76));
    c.put16(following, 2003);
    if (wrap) c.put32(c.toc(-0x7b84), c.u32(c.toc(-0x7b88)));
    c.put32(c.toc(-0x7b90), c.u32(c.toc(-0x7b90)) + shift);
    c.put8(config + 16, 8);
    c.put8(writer + Member::format, rules::compressed);
    c.put8(writer + Member::mode, 1);
    c.put32(writer + Member::members, 1);
    c.put8(reader + Member::format, rules::compressed);
    c.put32(reader + Member::members, 1);
    return {people, c.u32(division), inbox, queue, indices};
}

std::string label(guest::Cpu& c, Word address) {
    std::string value;
    for (Word i = 0; i < 4096 && c.u8(address + i); ++i) value.push_back(char(c.u8(address + i)));
    require(!value.empty() && value.size() < 4096, "Expected a terminated news label");
    return value;
}

void description(World& world, const Season& data, Word item, bool brief) {
    guest::Cpu c(world.state());
    const auto cursor = c.u32(c.toc(-0x7b84));
    const auto draws = world.state().rng_calls;
    const auto staff = [&](Word i) { return data.people + 112 * players[i]; };
    const auto club = [&](Word i) { return c.u32(staff(i) + 36); };
    const auto title = c.u32(award + 8);
    for (Word mode : {0, 1}) {
        const Word doc = document + mode * 8;
        world.invoke(0x1044d690, {award, item, doc, mode});
        const auto text = label(c, c.u32(doc));
        const record_list::List links{c.u32(doc + 4)};
        require(links.address && c.u16(links.size_field()) == 9, "Nine annual award links");
        auto node = c.u32(links.first());
        for (auto [kind, target] : std::array<std::pair<Word, Word>, 9>{{
                 {2005, club(0)}, {2005, club(1)}, {2005, club(2)}, {2007, staff(0)}, {2007, staff(0)},
                 {2007, staff(1)}, {2007, staff(2)}, {2004, title}, {2004, title}}}) {
            require(node, "Missing link");
            const linked_text::Link link{c.u32(node)};
            require(c.u32(link.kind()) == kind && c.u32(link.id()) == target, "Wrong link destination");
            if (mode && kind == 2007 && (target == staff(1) || target == staff(2)))
                require(text.contains(label(c, link.at)) == (target == staff(1) || !brief),
                        "The short form omits third place but still registers the link");
            node = c.u32(record_list::Node{node}.successor());
        }
        require(!node, "Unexpected extra link");
    }
    require(c.u32(c.toc(-0x7b84)) == cursor && world.state().rng_calls == draws, "No draws during display");
    world.compare("Annual headline, article and links");
}

void roundTrip(World& world, Word list, Word league) {
    guest::Cpu c(world.state());
    // Two offsets, then the optional count, capacity, two 16-byte
    // candidates, sixteen shorts and one date.
    const Word bytes = list ? 84 : 8;
    const auto shortlist = c.u32(award + 36);
    world.invoke_with(0x1044ce60, {award, writer}, {}, [&](State& state, auto write) {
        guest::Cpu cpu(state);
        cpu.put32(Member{reader}.entry(0) + Directory::length, bytes);
        if (list) {
            require(cpu.u16(shortlist + 6) == 8, "Shortlist capacity");
            cpu.put16(shortlist + 4, 2);
            for (Word i = 0; i < 8; ++i) cpu.put32(cpu.u32(shortlist) + i * 4, 17 + i);
        }
        return write();
    });
    require(c.u32(writer + Member::position) == bytes && c.u32(Member{writer}.entry(0) + Directory::length) == bytes,
            "Annual archive width");
    // Flush the compressor's last pending byte into the stream.
    world.invoke(0x1044ce60, {award, writer});
    const auto size = c.u32(writer + Member::buffered);
    require(size && size < 512, "Compressed annual archive");
    const auto packed = world.state().memory.copy_out(writer + Member::out, size);
    world.compare("Compressed annual archive");
    world.invoke_with(0x1044cad0, {restored, 0, 1, prize, 5001, 1501, league, 1}, {list, 0, reader, 1},
                      [&](State& state, auto load) {
        state.memory.copy_in(reader + Member::in, packed);
        guest::Cpu(state).put32(reader + Member::available, size);
        return load();
    });
    require(!c.u32(restored + 40) && c.u32(restored + 44) == 80, "Restored first and last rows");
    const auto loaded = c.u32(restored + 36);
    require(bool(loaded) == bool(list), "Optional shortlist");
    if (list) {
        auto same = [&](Word a, Word b, Word size) {
            return world.state().memory.copy_out(a, size) == world.state().memory.copy_out(b, size);
        };
        require(loaded != shortlist && c.u32(loaded) != c.u32(shortlist) && same(loaded + 4, shortlist + 4, 36) &&
                    same(loaded + 64, shortlist + 64, 8) && same(c.u32(loaded), c.u32(shortlist), 32),
                "Reloaded shortlist, candidates and date");
    }
    world.compare("Reload annual award");
}

Word exercise(const State& snapshot, bool brief, Word shift, bool wrap) {
    auto initial = clone(snapshot);
    const auto data = seed(*initial, brief, shift, wrap);
    AwardHistory history;
    World world(*initial);
    guest::Cpu c(world.state());
    const Word list = wrap ? config : 0;
    require(world.invoke(0x1044cad0, {award, 0, 1, prize, 5001, 1501, data.league, 1}, {list, 0, 0, 1}) == award,
            "Construct annual award");
    require(c.u32(award + 40) == Word(-1) && c.u32(award + 44) == Word(-1) && bool(c.u32(award + 36)) == bool(list),
            "Empty history and optional shortlist");
    const auto item = c.u32(data.queue) + 0xe4 * c.u32(data.inbox + 4);
    const auto unread = c.u32(data.inbox + 8);
    history.invoke(world, 0x1044cf90, {award, result, 1});
    world.compare("Annual podium, staff records and inbox");
    const auto variant = c.u32(item + 8 + 4 * 19);
    require(c.u32(data.inbox + 8) == unread + 1 && c.u32(item) == 27 && c.u32(item + 16) == 2002 &&
                c.u32(item + 20) == c.u32(result + 4) && variant < 3, "Live annual story");
    require(history.size() == 180 && history.size(AwardHistory::annual) == 80 &&
                history.word(76, AwardHistory::annual) == Word(-1), "Annual and staff record sizes");
    for (Word i = 0; i < players.size(); ++i) {
        const auto at = i * 60, key = players[i], row = result + i * 24;
        const Word field = i == 2 ? 17 : 6 + i * 5;
        require(c.u32(item + 8 + 4 * field) == key && c.u32(item + 12 + 4 * field) == c.u32(row + 24) &&
                    history.word(at + 8) == c.u32(row + 24) && (history.word(at + 12) >> 24) == 0x34 &&
                    history.word(at + 16) == prize && history.word(at + 20) == 2002 && history.word(at + 24) == 1 &&
                    history.word(at + 28) == i + 1 && c.u32(data.indices + key * 8) == at &&
                    c.u32(data.indices + key * 8 + 4) == at, "Inbox position and individual staff history");
    }
    description(world, data, item, brief);
    history.invoke(world, 0x1044cf90, {award, following, 0});
    require(history.size() == 360 && history.size(AwardHistory::annual) == 160 &&
                history.word(76, AwardHistory::annual) == 80 && history.word(156, AwardHistory::annual) == Word(-1) &&
                c.u32(data.inbox + 8) == unread + 1, "Silent second award recorded in both files");
    roundTrip(world, list, data.league);
    const Word rows = history.invoke(world, 0x1044d210, {restored}, AwardHistory::Access::read);
    const record_list::List podiums{rows};
    require(rows && c.u16(podiums.size_field()) == 2, "Load both annual records");
    auto node = c.u32(podiums.first());
    for (auto expected : {result, following}) {
        require(node && world.state().memory.copy_out(c.u32(node), 76) == world.state().memory.copy_out(expected, 76),
                "Saved podium bytes");
        node = c.u32(record_list::Node{node}.successor());
    }
    require(!node, "No extra award");
    require(world.invoke(0x1044e210, {restored, 9}) == restored, "Empty annual virtual method");
    world.compare("Read annual award");
    world.invoke(0x1044cbe0, {restored, 0});
    world.invoke(0x1044cbe0, {award, 0});
    world.compare("Destroy both annual awards");
    std::cout << "Annual award " << world.checked_calls() << " calls, variant=" << variant << " brief=" << brief
              << " shortlist=" << bool(list) << " records=" << history.size(AwardHistory::annual) << '\n';
    world.check_corruption(item + 8 + 4 * 17);
    return variant;
}
} // namespace cm::checks::annual

int main(int argc, char** argv) try {
    using namespace cm::checks::annual;
    require(argc == 2, "Expected a captured week");
    auto initial = std::make_unique<State>();
    load_match_snapshot(*initial, argv[1]);
    std::set<Word> variants;
    for (Word shift : {0, 1, 2}) {
        const auto full = exercise(*initial, false, shift, false);
        require(full == exercise(*initial, true, shift, false), "Only the name changes");
        variants.insert(full);
    }
    require(variants.size() == 3, "Exercise all three annual variants");
    exercise(*initial, false, 0, true);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
