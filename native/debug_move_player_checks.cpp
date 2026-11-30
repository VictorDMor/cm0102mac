// Checks of the Move Player debugging action (debug_move_player.cpp) on a full-world capture: the refusals, that
// a refusal writes nothing and draws nothing, and the state after a move: the contract, both squads, the person's
// club, the offer and pending contract, the transfer history row, with negative controls on the verifier.
#include "debug_move_player.hpp"
#include "club_control.hpp"
#include "code_fragment_adapter.hpp"
#include "guest_abi.hpp"
#include "match_debugging.hpp"
#include "match_replay.hpp"
#include "platform.hpp"
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <unistd.h>
#include <vector>
using namespace cm::aot;

namespace {
void require(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); }

struct Clock final : CodeFragmentBoundaryObserver {
    void enter(const State&, std::uint32_t, bool) override {}
    void leave(State&, std::uint32_t, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        if (std::string_view(name) == "CarbonLib::GetDateTime") s.memory.write<4>(s.r<4>(12), 3000000000u);
        else if (std::string_view(name) == "CarbonLib::Microseconds") s.memory.write<8>(s.r<4>(12), 1000000000ULL);
        else return false;
        s.pc = s.r<4>(4128);
        return true;
    }
};

struct Files {
    std::filesystem::path path;
    Files() {
        auto pattern = (std::filesystem::temp_directory_path() / "cm-move-player-XXXXXX").string();
        const auto directory = mkdtemp(pattern.data());
        require(directory != nullptr, "Could not create the fixture directory");
        path = directory;
        std::filesystem::create_directories(path / "game");
        std::filesystem::create_directories(path / "working/Files");
        // The captured ledgers refer to offsets of the history archives.
        for (const char* name : {"staff history.tmp", "player stats history.tmp"}) {
            std::ofstream(path / "working/Files" / name, std::ios::binary).close();
            std::filesystem::resize_file(path / "working/Files" / name, 2 * 1024 * 1024);
        }
    }
    ~Files() { std::error_code error; std::filesystem::remove_all(path, error); }
};

// Writes outside the stack below the caller's frame.
struct WriteJournal final : MemoryObserver {
    std::uint32_t stack_low, stack_high;
    std::vector<std::pair<std::uint32_t, std::size_t>> writes;
    WriteJournal(std::uint32_t low, std::uint32_t high) : stack_low(low), stack_high(high) {}
    void mapped(std::uint32_t, std::uint64_t) override {}
    void written(std::uint32_t start, const std::uint8_t*, std::size_t size) override {
        if (start >= stack_low && start < stack_high) return;
        writes.emplace_back(start, size);
    }
    void cleared(std::uint32_t start, std::uint64_t size) override { writes.emplace_back(start, std::size_t(size)); }
};

struct World {
    State& s;
    guest::Cpu c;
    std::uint32_t people, people_count, clubs, club_count, playing, contracts, transfers;
    explicit World(State& state) : s(state), c(state) {
        people = c.u32(c.toc(-0x7be0)); people_count = c.u32(c.toc(-0x7be4));
        clubs = c.u32(c.toc(-0x7be8)); club_count = c.u32(c.toc(-0x7b50));
        playing = club_count - 2 * c.u32(c.toc(-0x7b04));
        contracts = c.u32(c.toc(-0x7b7c)); transfers = c.u32(c.toc(-0x7b40));
    }
    std::uint32_t person(std::uint32_t id) const { return people + id * 0x70; }
    std::uint32_t club(std::uint32_t id) const { return clubs + id * 0x248; }
    // A guest call on a frame below the current stack pointer, registers kept.
    std::uint32_t call(std::uint32_t entry, std::initializer_list<std::uint32_t> args) {
        const auto registers = s.registers;
        const auto pc = s.pc;
        c.set(1, c.sp() - 0x1000);
        unsigned reg = 3;
        for (const auto value : args) c.set(reg++, value);
        c.call(entry, return_sentinel);
        const auto result = c.r(3);
        s.registers = registers; s.pc = pc;
        return result;
    }
    std::uint32_t primary(std::uint32_t person) { return call(0x10082f20, {contracts, person}); }
    std::uint32_t secondary(std::uint32_t person) { return call(0x10083110, {contracts, person}); }
    bool human(std::uint32_t club) const {
        return club_control::human_controlled(s, club, 0, 1, 0, 0).value_or(true) ||
               club_control::human_controlled(s, club, 1, 1, 0, 0).value_or(true);
    }
    unsigned slots_holding(std::uint32_t club, std::uint32_t person) const {
        unsigned n = 0;
        for (unsigned i = 0; i < 50; ++i) n += c.u32(club + 0x98 + i * 4) == person;
        return n;
    }
    std::uint32_t rng_cursor() const { return c.u32(c.toc(-0x7b84)); }
    std::uint32_t rng_seed() const { return c.u32(c.toc(-0x7b90)); }
};

// Every write a call makes outside the stack must leave the byte as it was; the generator must not move.
template <class F> auto unchanged(State& s, const char* what, F&& f) {
    guest::Cpu c(s);
    const auto sp = c.sp();
    std::vector<std::pair<std::uint32_t, std::vector<std::uint8_t>>> before;
    for (const auto& [start, size] : s.memory.mapped_ranges())
        before.emplace_back(std::uint32_t(start), s.memory.copy_out(std::uint32_t(start), std::size_t(size)));
    WriteJournal journal(sp - 0x400000, sp);
    const auto previous = s.memory.observer;
    s.memory.observer = &journal;
    const auto cursor = c.u32(c.toc(-0x7b84)), seed = c.u32(c.toc(-0x7b90));
    auto result = f();
    s.memory.observer = previous;
    require(c.u32(c.toc(-0x7b84)) == cursor && c.u32(c.toc(-0x7b90)) == seed, std::string(what) + " drew from the generator");
    for (const auto& [address, size] : journal.writes)
        for (std::size_t i = 0; i < size; ++i) {
            const auto at = address + std::uint32_t(i);
            for (const auto& [start, bytes] : before)
                if (at >= start && at - start < bytes.size())
                    require(c.u8(at) == bytes[at - start], std::string(what) + " changed guest byte " + hex_address(at));
        }
    return result;
}

struct Expected {
    std::uint32_t person, from, to, wage, role, end_day, end_year, history_count;
};

// The state after a move; throws on the first inconsistency.
void verify(World& w, const Expected& e) {
    auto& c = w.c;
    const auto id = c.u32(e.person);
    const auto contract = w.primary(e.person);
    require(contract != 0, "No primary contract after the move");
    require(c.u32(contract) == id && c.u32(contract + 4) == c.u32(e.to), "The contract is not with the new club");
    require(c.u32(contract + 0xc) == e.wage, "The wage is not the club's own terms");
    require(c.u32(contract + 8) == 0, "A one-off amount remained");
    require((c.u8(contract + 0x60) & 0xf) == e.role, "The squad role is not the chosen terms'");
    for (unsigned b = 0; b < 3; ++b) require(c.i32(contract + 0x10 + b * 4) == -1, "A bonus remained");
    for (unsigned o = 0; o < 5; ++o) require(c.u8(contract + 0x1c + o) == 0, "A clause remained");
    require(c.u32(contract + 0x24) == 0, "A release amount remained");
    require(std::uint32_t(std::int32_t(c.i16(contract + 0x30))) == e.end_day && c.u16(contract + 0x32) == e.end_year,
            "Wrong end date");
    require((c.i8(contract + 0x38) >> 2) == 2, "The contract is not a fixed-term one");
    require(w.secondary(e.person) == 0, "A secondary contract appeared");
    require(c.u32(e.person + 0x24) == e.to, "The person's club link is not the new club");
    require(w.slots_holding(e.to, e.person) == 1, "The new club's squad does not hold him once");
    require(w.slots_holding(e.from, e.person) == 0, "The old club's squad still holds him");
    // The offer: concluded (0x14) at no fee; no other offer names him.
    unsigned offers = 0;
    for (std::uint32_t i = 0; i < c.u32(w.transfers + 4); ++i) {
        const auto offer = c.u32(c.u32(w.transfers) + i * 4);
        if (!offer || c.u32(offer + 0xc) != id) continue;
        ++offers;
        require(c.u32(offer + 8) == c.u32(e.to) && c.u8(offer + 0x34) == 0x14 && c.u32(offer + 0x20) == 0,
                "The offer was not concluded at no fee");
    }
    require(offers == 1, "Another offer names him");
    const auto pending = w.call(0x1007f720, {w.contracts, id, c.u32(e.to)});
    require(pending && c.u8(pending + 0x64) == 4, "The pending contract was not marked moved (4)");
    // The transfer history row: him, both clubs, no fee, route 0 (shown as "Free").
    require(c.u32(w.transfers + 0x99c) == e.history_count + 1, "No transfer history row");
    const auto row = c.u32(w.transfers + 0x994) + e.history_count * 0x28;
    require(c.u32(row) == id && c.u32(row + 0x10) == c.u32(e.to) && c.u32(row + 0x14) == c.u32(e.from) &&
            c.u32(row + 0x18) == 0 && c.u8(row + 0x1c) == 0, "The history row is not a free move between the clubs");
}

// A verifier that accepts a broken state is useless: each corruption must be caught.
void negative_controls(World& w, const Expected& e) {
    auto& c = w.c;
    const auto contract = w.primary(e.person);
    const auto check_fails = [&](const char* what, auto&& corrupt, auto&& restore) {
        corrupt();
        bool failed = false;
        try { verify(w, e); } catch (const std::runtime_error&) { failed = true; }
        restore();
        require(failed, std::string("The verifier accepted ") + what);
    };
    const auto wage = c.u32(contract + 0xc);
    check_fails("a wrong wage", [&] { c.put32(contract + 0xc, wage + 1); }, [&] { c.put32(contract + 0xc, wage); });
    unsigned slot = 0;
    while (slot < 50 && c.u32(e.to + 0x98 + slot * 4) != e.person) ++slot;
    require(slot < 50, "He is not in the new squad");
    check_fails("a squad without him", [&] { c.put32(e.to + 0x98 + slot * 4, 0); },
                [&] { c.put32(e.to + 0x98 + slot * 4, e.person); });
    const auto squad = c.u8(contract + 0x60);
    check_fails("another squad role", [&] { c.put8(contract + 0x60, (squad & 0xf0) | ((squad + 1) & 0xf)); },
                [&] { c.put8(contract + 0x60, squad); });
    const auto bonus = c.u32(contract + 0x14);
    check_fails("a bonus", [&] { c.put32(contract + 0x14, 100); }, [&] { c.put32(contract + 0x14, bonus); });
    verify(w, e);
}

void prepare(State& s, Clock& clock) {
    s.code_fragment_observer = &clock;
    guest::Cpu c(s);
    c.set(2, c.u32(c.sp() + 0x14));
    s.budget = s.executed + 4000000000ull;
}
}

int main(int argc, char** argv) {
    try {
        require(argc == 2, "Expected a full-world snapshot");
        Files files;
        Clock clock;
        auto state = std::make_unique<State>();
        load_match_snapshot(*state, argv[1]);
        auto& s = *state;
        prepare(s, clock);
        guest::Cpu c(s);
        s.platform = std::make_shared<NativePlatform>(files.path / "game", files.path / "working", AudioMode::offline,
                                                     EventMode::isolated);
        initialize_native_debugging(false);
        World w(s);
        const auto refuse = [&](std::uint32_t person, std::uint32_t club) {
            return unchanged(s, "A refusal check", [&] { return debug_move_player_refusal(s, person, club); });
        };

        // The first movable player of a CPU club, and a CPU club of the same nation that would take him.
        std::uint32_t mover = 0, from = 0, to = 0;
        for (std::uint32_t i = 0; i < w.people_count && !to; ++i) {
            const auto person = w.person(i);
            if (!c.u32(person + 0x14) || c.u8(person + 0x62) != 0xb || !c.u32(person + 0x24)) continue;
            if (debug_move_player_refusal(s, person, 0) != MoveRefusal::none) continue;
            const auto current = c.u32(person + 0x24);
            for (std::uint32_t k = 0; k < w.playing && !to; ++k) {
                const auto club = w.club(k);
                if (club == current || c.u32(club + 0x2c) != c.u32(current + 0x2c)) continue;
                if (debug_move_player_refusal(s, person, club) == MoveRefusal::none) { mover = person; from = current; to = club; }
            }
        }
        require(to != 0, "No movable player in the capture");

        // The write check catches a changed byte.
        {
            const auto byte = c.u8(mover + 0x62);
            bool caught = false;
            try { unchanged(s, "Control", [&] { c.put8(mover + 0x62, byte ^ 1); return 0; }); }
            catch (const std::runtime_error&) { caught = true; }
            c.put8(mover + 0x62, byte);
            require(caught, "The write check missed a changed byte");
        }
        // Refusals, each without a write or a draw.
        require(refuse(mover, 0) == MoveRefusal::none && refuse(mover, to) == MoveRefusal::none, "The mover was refused");
        require(refuse(mover, from) == MoveRefusal::same_club, "Same club not refused");
        require(refuse(mover, w.club(w.club_count - 1)) == MoveRefusal::destination_not_a_club, "A national team accepted");
        require(refuse(mover, w.club(w.playing)) == MoveRefusal::destination_not_a_club, "The first national team accepted");
        require(refuse(mover, to + 4) == MoveRefusal::destination_not_a_club, "A misaligned club accepted");
        require(refuse(mover + 4, to) == MoveRefusal::not_a_player, "A misaligned person accepted");
        std::uint32_t human = 0, human_player = 0, staff = 0, loaned = 0, bid = 0;
        for (std::uint32_t k = 0; k < w.playing && !human; ++k) if (w.human(w.club(k))) human = w.club(k);
        require(human != 0, "The capture has no human club");
        require(refuse(mover, human) == MoveRefusal::human_destination, "A human destination accepted");
        for (std::uint32_t i = 0; i < w.people_count; ++i) {
            const auto person = w.person(i);
            if (!staff && !c.u32(person + 0x14) && c.u32(person + 0x24)) staff = person;
            if (!c.u32(person + 0x14) || c.u8(person + 0x62) != 0xb) continue;
            if (!human_player && c.u32(person + 0x24) == human && w.primary(person) && !w.secondary(person)) human_player = person;
            if (!loaned && w.secondary(person)) loaned = person;
        }
        for (std::uint32_t i = 0; i < c.u32(w.transfers + 4) && !bid; ++i)
            if (const auto offer = c.u32(c.u32(w.transfers) + i * 4)) {
                const auto person = w.person(c.u32(offer + 0xc));
                if (c.u32(person + 0x14) && c.u8(person + 0x62) == 0xb && w.primary(person) && !w.secondary(person) &&
                    c.u32(person + 0x24) && !w.human(c.u32(person + 0x24))) bid = person;
            }
        require(staff && human_player && loaned && bid, "The capture lacks a staff member, a human's player, a loan or a bid");
        require(refuse(staff, to) == MoveRefusal::not_a_player, "Non-playing staff accepted");
        require(refuse(human_player, 0) == MoveRefusal::human_current_club, "A human's player accepted");
        require(refuse(loaned, 0) == MoveRefusal::on_loan, "A loaned player accepted");
        require(refuse(bid, 0) == MoveRefusal::pending_transfer, "A player with an offer accepted");
        // A refused move and a move with the option off write nothing.
        select_native_debugging_features(1u << unsigned(DebugFeature::move_player));
        require(!unchanged(s, "A refused move", [&] { return debug_move_player(s, mover, from); }), "A refused move ran");
        select_native_debugging_features(0);
        require(!unchanged(s, "A move with the option off", [&] { return debug_move_player(s, mover, to); }),
                "The move ran with the option off");
        select_native_debugging_features(1u << unsigned(DebugFeature::move_player));
        // A move that fails after the offer and its contract are filed puts every byte back, draws nothing and does not throw.
        debug_move_player_fail_after_filing = true;
        require(unchanged(s, "A failing move", [&] { return debug_move_player_result(s, mover, to); }) == MoveRefusal::other_refused &&
                !debug_move_player_fail_after_filing, "A forced failure was not rolled back or answered");
        // Control: the same check does notice a write that is left behind.
        bool noticed = false;
        try { unchanged(s, "A leaking move", [&] { s.memory.write<1>(w.person(0) + 0x10, std::uint8_t(c.u8(w.person(0) + 0x10) ^ 1)); return true; }); }
        catch (const std::exception&) { noticed = true; }
        require(noticed, "The unchanged check missed a left-behind write");
        s.memory.write<1>(w.person(0) + 0x10, std::uint8_t(c.u8(w.person(0) + 0x10) ^ 1));

        // The terms the club gives him, from an identical second world (the refusals drew nothing).
        auto oracle_state = std::make_unique<State>();
        load_match_snapshot(*oracle_state, argv[1]);
        auto& o = *oracle_state;
        prepare(o, clock);
        World ow(o);
        require(ow.rng_cursor() == w.rng_cursor() && ow.rng_seed() == w.rng_seed(), "The worlds' generators differ");
        // As 0x10081b10: roles 1 and 2, each in its own record, the lower answer (role 1 on a tie).
        const auto first = ow.c.sp() - 0xa00, second = ow.c.sp() - 0x900;
        ow.call(0x103721f0, {first});
        const auto first_quote = ow.call(0x10374f50, {first, mover, to, 0xffffffff, 1, 0xb, 0, 0});
        ow.call(0x103721f0, {second});
        const auto second_quote = ow.call(0x10374f50, {second, mover, to, 0xffffffff, 2, 0xb, 0, 0});
        const bool second_lower = std::int32_t(second_quote) < std::int32_t(first_quote);
        const auto terms = second_lower ? second : first;
        const auto role = second_lower ? 2u : 1u;
        const auto quote = second_lower ? second_quote : first_quote;
        // The wage is not the terms routine's: it is the mean of the neighbours' wages by ability in the destination's squad,
        // found here by a plain scan of the people table (a player with a primary contract with that club, not him).
        std::string wage_note;
        struct Peer { std::int32_t ability; std::uint32_t wage, id; };
        std::vector<Peer> peers;
        for (std::uint32_t i = 0; i < ow.people_count; ++i) {
            const auto other = ow.person(i);
            if (other == mover || !ow.c.u32(other + 0x14)) continue;
            const auto contract = ow.primary(other);
            if (contract && (ow.c.i8(contract + 0x38) >> 2) != 5 && ow.c.u32(contract + 4) == ow.c.u32(to))
                peers.push_back({ow.c.i16(ow.c.u32(other + 0x14) + 4), ow.c.u32(contract + 0xc), i});
        }
        const auto ability = std::int32_t(ow.c.i16(ow.c.u32(mover + 0x14) + 4));
        const auto own_wage = ow.c.u32(ow.primary(mover) + 0xc);
        std::uint32_t wage = own_wage;
        {
            // Walk the squad by ability, best first (ties by id): the last peer at least as able, and the first below.
            std::sort(peers.begin(), peers.end(), [](const Peer& a, const Peer& b) { return a.ability != b.ability ? a.ability > b.ability : a.id < b.id; });
            const Peer* above = nullptr; const Peer* below = nullptr;
            for (const auto& peer : peers) { if (peer.ability >= ability) above = &peer; else { below = &peer; break; } }
            if (above && below) wage = std::uint32_t((std::uint64_t(above->wage) + below->wage) / 2);
            else if (above) wage = above->wage;
            else if (below) wage = below->wage;
        }
        require(debug_move_neighbour_wage([&] { std::vector<MoveWageEntry> v; for (const auto& p : peers) v.push_back({p.ability, p.wage, p.id}); return v; }(),
                                          ability, own_wage) == wage, "The rule and the plain scan disagree on the capture");
        {
            const Peer* above = nullptr; const Peer* below = nullptr;
            for (const auto& peer : peers) { if (peer.ability >= ability) above = &peer; else { below = &peer; break; } }
            wage_note = "wage " + std::to_string(wage) + " from above " + (above ? std::to_string(above->wage) + " (ability " + std::to_string(above->ability) + ")" : std::string("none")) +
                        " and below " + (below ? std::to_string(below->wage) + " (ability " + std::to_string(below->ability) + ")" : std::string("none")) +
                        ", mover ability " + std::to_string(ability) + ", " + std::to_string(peers.size()) + " players";
        }
        // The rule itself, on fixed squads (ability, wage, id): top, middle, bottom, empty and a tie.
        {
            const std::vector<MoveWageEntry> squad{{150, 1000, 1}, {120, 800, 2}, {120, 600, 3}, {90, 300, 4}};
            require(debug_move_neighbour_wage(squad, 200, 5) == 1000, "Above everyone: the best player's wage");
            require(debug_move_neighbour_wage(squad, 130, 5) == 900, "Between 150 and 120: the mean of 1000 and 800");
            require(debug_move_neighbour_wage(squad, 100, 5) == 450, "Between 120 and 90: the mean of 600 and 300");
            require(debug_move_neighbour_wage(squad, 10, 5) == 300, "Below everyone: the worst player's wage");
            require(debug_move_neighbour_wage({}, 100, 777) == 777, "An empty squad keeps his own wage");
            // A tie goes after the equals: the neighbour above is the last equal (id 3, 600), the one below is 300.
            require(debug_move_neighbour_wage(squad, 120, 5) == 450, "A tie did not enter after the equals");
            require(debug_move_neighbour_wage({{100, 7, 1}, {100, 9, 2}}, 100, 5) == 9, "Equal to everyone: the last equal's wage");
            require(debug_move_neighbour_wage({{150, 1, 1}, {90, 2, 2}}, 100, 0) == 1, "Integer division of an odd mean");
            // The check must fail when the rule is wrong: a mean taken over the wrong pair, or a tie placed before the equals.
            require(debug_move_neighbour_wage(squad, 130, 5) != 800 && debug_move_neighbour_wage(squad, 120, 5) != 700,
                    "The fixtures accept a wrong neighbour");
        }
        const auto game_quote = ow.call(0x10081b10, {0, mover, to});
        require(game_quote == quote, "The selection differs from the game's minimum quote");
        // The end: the terms' month, the start's day of the month (at most 28), the fifth season counting this one.
        const auto today = ow.c.toc(-0x7b80);
        const auto end_month = std::int32_t(std::int8_t(ow.call(0x10718360, {terms + 0x30})));
        const auto day = std::min<std::int32_t>(std::int16_t(ow.call(0x107182f0, {terms + 0x28})), 28);
        const auto today_month = std::int32_t(std::int8_t(ow.call(0x10718360, {today})));
        const auto today_day = std::int32_t(std::int16_t(ow.call(0x107182f0, {today})));
        const bool this_year = end_month > today_month || (end_month == today_month && day > today_day);
        const auto end_year = std::uint32_t(ow.c.u16(today + 2)) + (this_year ? 0 : 1) + 4;
        const auto end_date = ow.c.sp() - 0x700;
        ow.call(0x107156f0, {end_date, std::uint32_t(day), std::uint32_t(end_month), end_year, 0xffffffff});
        const Expected e{mover, from, to, wage, std::uint32_t(ow.c.u8(terms + 0x60) & 0xf), std::uint32_t(std::int32_t(ow.c.i16(end_date))), ow.c.u16(end_date + 2),
                         c.u32(w.transfers + 0x99c)};

        const auto cursor = w.rng_cursor();
        const auto seed = w.rng_seed();
        require(debug_move_player(s, mover, to), "The move did not run");
        const auto draws = (std::int64_t(w.rng_cursor()) - std::int64_t(cursor)) / 2;
        verify(w, e);
        negative_controls(w, e);
        require(refuse(mover, 0) == MoveRefusal::pending_transfer, "His concluded offer did not hold a new move back");
        std::cout << "ok: refusals (same club, national teams, misaligned records, human destination and club, staff, "
                     "loan, offer, option off) write and draw nothing; moved person " << c.u32(mover) << " club "
                  << c.u32(from) << " -> " << c.u32(to) << ", wage " << wage << " [" << wage_note << "] (squad role " << role << ", terms byte " << e.role << ", quote " << quote << ")"
                  << ", ends day " << e.end_day << " of "
                  << e.end_year << "; generator draws " << draws << (w.rng_seed() != seed ? " (reseeded)" : "")
                  << "; the verifier rejects a wrong wage, a squad without him, another squad role and a bonus\n";
        s.platform.reset();
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
