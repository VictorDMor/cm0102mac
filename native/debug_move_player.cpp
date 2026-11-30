// Debugging action "Move Player" (debug_move_player.hpp).
//
// The chain, all of it the game's own routines except the marked writes:
//   terms     as the player's minimum quote 0x10081b10 does: 0x103721f0 and 0x10374f50 (draft, person, club, -1, role,
//             0xb, 0, 0) for squad roles 1 and 2, each in its own draft, keeping the one with the lower answer (role 1
//             on a tie); the routine the move itself calls for a stand-in contract. Then the clause options
//             (0x10374b60), bonuses (0x10374b80) and release amount (0x10380700) are cleared; written here: the
//             one-off amount +8 (booked to the buyer's ledger at completion) set to 0 and the end date.
//   offer     0x10411e60 and 0x104163d0 build a zero-fee offer for the person from the club; 0x103e25d0 files it in
//             the offer table; 0x1007f200 files the draft as the pending contract of that offer (as 0x103e3170 does,
//             without the player's review: notify 0).
//   agreement written here: the pending contract's state +0x64 = 2 (what the review 0x10081bd0 writes when the
//             player accepts) and the offer's stage +0x34 = 14 (both sides agreed, as 0x103e80e0 leaves it).
//   completion the steps 0x103e8280 takes for an agreed offer that is due: 0x103ebf50 (takes him off other bids),
//             0x10082ea0 (drops a deferred contract), 0x10407460 (the news that he agreed), 0x103efaa0 (the move:
//             contract, squads, shortlists, history rows, finances, news; marks the contract 4, the offer 0x14).
// With no fee and the offer's taken flag (+0x37) clear, the move's route byte is 0 and its history row reads "Free"
// (route 4, Bosman, needs the flag and an end-of-contract kind).
#include "debug_move_player.hpp"
#include "aot_runtime.hpp"
#include "calendar.hpp"
#include "club_control.hpp"
#include "guest_abi.hpp"
#include "match_debugging.hpp"
#include <algorithm>
#include <array>
#include <initializer_list>
#include <iterator>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace cm::aot {
namespace {
constexpr std::uint32_t person_size = 0x70, club_size = 0x248;
constexpr std::uint8_t player_role = 0xb;
constexpr std::int32_t no_club_kind = 5;

// Calls into the game from between UI operations: the interrupted caller's registers are kept, the calls run on
// a frame below the caller's stack pointer, and scratch records live between the two.
class GuestScope {
public:
    explicit GuestScope(State& state)
        : s(state), registers(s.registers), unique(s.unique), pc(s.pc) {
        const auto sp = std::uint32_t(s.r<4>(4));
        if (sp < 0x10000) throw std::runtime_error("Move Player: invalid caller stack");
        base = (sp - 0x1000) & ~0xfu;
        (void)s.memory.copy_out(base, 0x1000);  // the area must be mapped
        s.wr<4>(4, base);
        s.memory.write<4>(base, sp);  // back chain
    }
    ~GuestScope() { s.registers = registers; s.unique = unique; s.pc = pc; }
    GuestScope(const GuestScope&) = delete;
    GuestScope& operator=(const GuestScope&) = delete;

    std::uint32_t call(std::uint32_t entry, std::initializer_list<std::uint32_t> values) {
        guest::Cpu c(s);
        unsigned reg = 3;
        for (const auto value : values) c.set(reg++, value);
        try { c.call(entry, return_sentinel); }
        catch (const std::exception& error) {
            throw std::runtime_error("Move Player call " + hex_address(entry) + " at " + hex_address(s.pc) + ": " + error.what());
        }
        return c.r(3);
    }
    // Scratch records: 0x100-byte cells from base + 0x100 (the callee saves its link at base + 8).
    std::uint32_t scratch(unsigned index) const { return base + 0x100 + index * 0x100; }

private:
    State& s;
    decltype(State::registers) registers;
    decltype(State::unique) unique;
    std::uint32_t pc, base = 0;
};

struct World {
    guest::Cpu c;
    std::uint32_t people, people_count, clubs, club_count, playing_clubs, contracts, transfers, found_cell, index_rows;
    explicit World(State& s) : c(s) {
        people = c.u32(c.toc(-0x7be0));
        people_count = c.u32(c.toc(-0x7be4));
        clubs = c.u32(c.toc(-0x7be8));
        club_count = c.u32(c.toc(-0x7b50));
        const auto national = 2 * c.u32(c.toc(-0x7b04));
        playing_clubs = national < club_count ? club_count - national : 0;
        contracts = c.u32(c.toc(-0x7b7c));
        transfers = c.u32(c.toc(-0x7b40));
        found_cell = c.toc(-0x7b78);
        index_rows = c.u32(c.toc(-0x7b9c));
    }
    bool is_person(std::uint32_t person) const {
        if (!people || person < people || (person - people) % person_size) return false;
        const auto index = (person - people) / person_size;
        return index < people_count && c.u32(person) == index;
    }
    std::uint32_t club_index(std::uint32_t club) const {
        if (!clubs || club < clubs || (club - clubs) % club_size) return 0xffffffff;
        const auto index = (club - clubs) / club_size;
        return index < club_count ? index : 0xffffffff;
    }
    std::uint32_t club_at(std::uint32_t index) const { return clubs + index * club_size; }
    std::uint32_t status_row(std::uint32_t id) const { return c.u32(transfers + 0x9a0) + id * 10; }
};

// Either test of 0x1014c2e0 the move itself makes (with and without the managers' absences); nullopt when the
// original would report an internal error.
std::optional<bool> human_club(const State& s, std::uint32_t club) {
    const auto plain = club_control::human_controlled(s, club, 0, 1, 0, 0);
    const auto present = club_control::human_controlled(s, club, 1, 1, 0, 0);
    if (!plain || !present) return std::nullopt;
    return *plain || *present;
}

// Whether a guest list (0x10738e00 steps it through its cursor at +0xc) holds a row whose first word is `id`;
// the cursor is put back.
bool list_names(State& s, GuestScope& g, std::uint32_t list, std::uint32_t id) {
    if (!list) return false;
    guest::Cpu c(s);
    // The cursor goes back even when a guest call throws.
    struct Cursor {
        guest::Cpu& c; std::uint32_t list, saved;
        ~Cursor() { c.put32(list + 0xc, saved); }
    } cursor{c, list, c.u32(list + 0xc)};
    c.put32(list + 0xc, c.u32(list + 4));
    for (unsigned guard = 0; guard < 1000000; ++guard) {
        const auto row = g.call(0x10738e00, {list});
        if (!row) break;
        if (c.u32(row) == id) return true;
    }
    return false;
}

MoveRefusal player_refusal(State& s, World& w, GuestScope& g, std::uint32_t person, std::uint32_t& current) {
    auto& c = w.c;
    if (!w.is_person(person) || c.u32(person + 0x14) == 0 || c.u8(person + 0x62) != player_role)
        return MoveRefusal::not_a_player;
    if (!w.contracts || !w.transfers || !w.clubs) return MoveRefusal::other_refused;
    const auto id = c.u32(person);
    const auto contract = g.call(0x10082f20, {w.contracts, person});
    if (!contract || (c.i8(contract + 0x38) >> 2) == no_club_kind || c.u32(contract + 4) >= w.playing_clubs)
        return MoveRefusal::no_club_contract;
    current = w.club_at(c.u32(contract + 4));
    if (g.call(0x10083110, {w.contracts, person}) != 0 || c.u32(person + 0x24) != current) return MoveRefusal::on_loan;
    const auto human = human_club(s, current);
    if (!human) return MoveRefusal::other_refused;
    if (*human) return MoveRefusal::human_current_club;
    // Offers: one for him, or one listing him in an exchange (the status row counts those, byte 2).
    const auto slots = c.u32(w.transfers), size = c.u32(w.transfers + 4);
    for (std::uint32_t i = 0; slots && i < size; ++i)
        if (const auto offer = c.u32(slots + i * 4); offer && c.u32(offer + 0xc) == id) return MoveRefusal::pending_transfer;
    if (c.u8(w.status_row(id) + 2) != 0) return MoveRefusal::pending_transfer;
    // Pending contracts (their count, byte 8 of his contract index row), deferred ones, and due moves.
    if (w.index_rows && c.u8(w.index_rows + id * 100 + 8) != 0) return MoveRefusal::pending_transfer;
    if (list_names(s, g, c.u32(w.contracts + 0x38), id)) return MoveRefusal::pending_transfer;
    if (list_names(s, g, w.transfers + 0xa5c, id)) return MoveRefusal::pending_transfer;
    return MoveRefusal::none;
}

MoveRefusal refusal(State& s, World& w, GuestScope& g, std::uint32_t person, std::uint32_t destination) {
    auto& c = w.c;
    std::uint32_t current = 0;
    if (const auto player = player_refusal(s, w, g, person, current); player != MoveRefusal::none) return player;
    if (!destination) return MoveRefusal::none;
    if (w.club_index(destination) >= w.playing_clubs) return MoveRefusal::destination_not_a_club;
    if (destination == current) return MoveRefusal::same_club;
    const auto human = human_club(s, destination);
    if (!human) return MoveRefusal::other_refused;
    if (*human) return MoveRefusal::human_destination;
    // The game's own tests. 0x103fa290 (nations, registration and the window's months, through 0x103f83c0) and
    // 0x103f4fd0 (room in the squad, no trimming) leave the found-contract cell and may clear a stale flag of
    // his status row: both are put back.
    const auto found = c.u32(w.found_cell);
    const auto row = s.memory.copy_out(w.status_row(c.u32(person)), 10);
    bool allowed = g.call(0x103fa290, {w.transfers, destination, person, 0}) & 0xff;
    if (allowed) {
        const auto offer = g.scratch(1);
        g.call(0x10411e60, {offer});
        g.call(0x104163d0, {offer, person, destination});
        allowed = g.call(0x103f4fd0, {w.transfers, destination, offer, 0, 0}) != 0;
    }
    c.put32(w.found_cell, found);
    s.memory.copy_in(w.status_row(c.u32(person)), row);
    return allowed ? MoveRefusal::none : MoveRefusal::other_refused;
}

// The contract's end, as the game writes one a human negotiates (0x10097fc0: 0x107156f0 from the start date's day
// of the month, at most 28, and a month and year): the month the club's own terms chose (0x10374f50 picks the
// end of the season the club plays by), in the fifth season counting the current one, i.e. four years after the
// first such date after today.
void set_end_date(GuestScope& g, guest::Cpu& c, std::uint32_t terms) {
    const auto start = terms + 0x28, end = terms + 0x30, today = c.toc(-0x7b80);
    const auto day = std::min<std::int32_t>(std::int16_t(g.call(0x107182f0, {start})), 28);
    const auto month = std::int32_t(std::int8_t(g.call(0x10718360, {end})));
    const auto today_month = std::int32_t(std::int8_t(g.call(0x10718360, {today})));
    const auto today_day = std::int32_t(std::int16_t(g.call(0x107182f0, {today})));
    const bool this_year = month > today_month || (month == today_month && day > today_day);
    const auto year = std::uint32_t(c.u16(today + 2)) + (this_year ? 0 : 1) + 4;
    g.call(0x107156f0, {end, std::uint32_t(day), std::uint32_t(month), year, 0xffffffff});
}
}

MoveRefusal debug_move_player_refusal(State& s, std::uint32_t person, std::uint32_t destination_club) {
    World w(s);
    GuestScope g(s);
    return refusal(s, w, g, person, destination_club);
}

std::uint32_t debug_move_neighbour_wage(std::vector<MoveWageEntry> squad, std::int32_t ability, std::uint32_t current_wage) {
    if (squad.empty()) return current_wage;
    std::ranges::sort(squad, [](const MoveWageEntry& a, const MoveWageEntry& b) {
        return a.ability != b.ability ? a.ability > b.ability : a.id < b.id;
    });
    // He enters after every player at least as able as he is.
    const auto below = std::ranges::find_if(squad, [&](const MoveWageEntry& e) { return e.ability < ability; });
    if (below == squad.begin()) return below->wage;
    const auto above = std::prev(below);
    if (below == squad.end()) return above->wage;
    return std::uint32_t((std::uint64_t(above->wage) + below->wage) / 2);
}

namespace {
// Every mapped byte, to put back when the move stops half-way (the game's own routines have no undo).
struct MemoryBackup {
    State& s;
    std::vector<std::pair<std::uint32_t, std::vector<std::uint8_t>>> parts;
    explicit MemoryBackup(State& state) : s(state) {
        for (const auto& [start, size] : s.memory.mapped_ranges())
            parts.emplace_back(std::uint32_t(start), s.memory.copy_out(std::uint32_t(start), std::size_t(size)));
    }
    void restore() {
        for (const auto& [start, bytes] : parts) s.memory.copy_in(start, bytes);
    }
};

// The players holding a primary contract with club id `buyer` (loaned-in players hold theirs elsewhere), apart from `person`.
std::vector<MoveWageEntry> club_players(World& w, GuestScope& g, std::uint32_t person, std::uint32_t buyer) {
    auto& c = w.c;
    std::vector<MoveWageEntry> out;
    for (std::uint32_t i = 0; i < w.people_count; ++i) {
        const auto other = w.people + i * person_size;
        if (other == person || !c.u32(other + 0x14)) continue;
        const auto contract = g.call(0x10082f20, {w.contracts, other});
        if (!contract || (c.i8(contract + 0x38) >> 2) == no_club_kind || c.u32(contract + 4) != buyer) continue;
        out.push_back({c.i16(c.u32(other + 0x14) + 4), c.u32(contract + 0xc), i});
    }
    return out;
}

void perform_move(World& w, GuestScope& g, std::uint32_t person, std::uint32_t destination) {
    auto& c = w.c;
    const auto own = g.call(0x10082f20, {w.contracts, person});
    const auto current_wage = own ? c.u32(own + 0xc) : 0;
    const auto id = c.u32(person), buyer = c.u32(destination);
    const auto local = g.scratch(1);
    // The terms the club would give him: the player's minimum quote (0x10081b10) drafts them for squad roles 1
    // and 2 and keeps the lower answer (the first on a tie); the same here, each in its own record.
    const auto first = g.scratch(0), second = g.scratch(2);
    g.call(0x103721f0, {first});
    const auto first_quote = g.call(0x10374f50, {first, person, destination, 0xffffffff, 1, player_role, 0, 0});
    g.call(0x103721f0, {second});
    const auto second_quote = g.call(0x10374f50, {second, person, destination, 0xffffffff, 2, player_role, 0, 0});
    const auto terms = std::int32_t(second_quote) < std::int32_t(first_quote) ? second : first;
    for (std::uint32_t option = 0; option < 5; ++option) g.call(0x10374b60, {terms, option});
    for (std::uint32_t bonus = 0; bonus < 3; ++bonus) g.call(0x10374b80, {terms, bonus});
    g.call(0x10380700, {terms, 0});
    c.put32(terms + 8, 0);
    set_end_date(g, c, terms);
    // The wage: not the terms routine's own figure but the mean of the neighbours' by ability in the club's squad.
    c.put32(terms + 0xc, debug_move_neighbour_wage(club_players(w, g, person, buyer), c.i16(c.u32(person + 0x14) + 4), current_wage));
    // The offer and its pending contract.
    g.call(0x10411e60, {local});
    g.call(0x104163d0, {local, person, destination});
    g.call(0x103e25d0, {w.transfers, local, terms});
    const auto slot = c.u32(local + 0x28), serial = c.u32(local + 0x2c);
    g.call(0x1007f200, {w.contracts, terms, slot, serial, player_role, 0, 0, 0});
    g.call(0x10411f10, {local, 0xffffffff});
    const auto offer = slot < c.u32(w.transfers + 4) ? c.u32(c.u32(w.transfers) + slot * 4) : 0;
    const auto pending = g.call(0x1007f720, {w.contracts, id, buyer});
    if (debug_move_player_fail_after_filing) {
        debug_move_player_fail_after_filing = false;
        throw std::runtime_error("Move Player: forced failure after filing");
    }
    if (!offer || c.u32(offer + 0xc) != id || c.u32(offer + 8) != buyer || !pending)
        throw std::logic_error("Move Player: the offer or its contract was not filed");
    c.put8(pending + 0x64, 2);
    c.put8(offer + 0x34, 14);
    // The completion of an agreed offer that is due (0x103e8280's tail).
    g.call(0x103ebf50, {w.transfers, offer});
    g.call(0x10082ea0, {w.contracts, id});
    g.call(0x10407460, {w.transfers, offer});
    g.call(0x103efaa0, {w.transfers, offer});
}
}

MoveRefusal debug_move_player_result(State& s, std::uint32_t person, std::uint32_t destination) {
    if (!native_debugging_feature(DebugFeature::move_player)) return MoveRefusal::other_refused;
    World w(s);
    GuestScope g(s);
    if (const auto why = refusal(s, w, g, person, destination); why != MoveRefusal::none) return why;
    MemoryBackup backup(s);
    try {
        perform_move(w, g, person, destination);
        return MoveRefusal::none;
    } catch (const std::exception&) {
        backup.restore();
        return MoveRefusal::other_refused;
    }
}

bool debug_move_player(State& s, std::uint32_t person, std::uint32_t destination) {
    return debug_move_player_result(s, person, destination) == MoveRefusal::none;
}

std::string_view debug_move_refusal_text(unsigned language, MoveRefusal refusal) {
    if (refusal == MoveRefusal::none) return {};
    // English, US English, French, German, Italian, Spanish, Danish, Dutch, Norwegian, Portuguese and Swedish (the
    // game's single-byte text); the rows follow MoveRefusal from not_a_player.
    static constexpr std::array<std::array<std::string_view, 9>, 11> words{{
        {"Not a player", "No contract with a club", "His club is managed by a human", "That club is managed by a human", "He already plays for that club", "Not a club", "He is on loan", "A transfer or contract is pending", "The game's transfer rules refuse it"},
        {"Not a player", "No contract with a club", "His club is managed by a human", "That club is managed by a human", "He already plays for that club", "Not a club", "He is on loan", "A transfer or contract is pending", "The game's transfer rules refuse it"},
        {"Pas un joueur", "Aucun contrat avec un club", "Son club est g\351r\351 par un humain", "Ce club est g\351r\351 par un humain", "Il joue d\351j\340 dans ce club", "Pas un club", "Il est pr\352t\351", "Un transfert ou un contrat est en attente", "Les r\350gles de transfert du jeu l'interdisent"},
        {"Kein Spieler", "Kein Vertrag mit einem Verein", "Sein Verein wird von einem Menschen gef\374hrt", "Dieser Verein wird von einem Menschen gef\374hrt", "Er spielt bereits f\374r diesen Verein", "Kein Verein", "Er ist ausgeliehen", "Ein Transfer oder Vertrag steht aus", "Die Transferregeln des Spiels verbieten es"},
        {"Non \350 un giocatore", "Nessun contratto con un club", "Il suo club \350 gestito da un umano", "Quel club \350 gestito da un umano", "Gioca gi\340 in quel club", "Non \350 un club", "\310 in prestito", "Un trasferimento o contratto \350 in sospeso", "Le regole di trasferimento del gioco lo vietano"},
        {"No es un jugador", "Sin contrato con un club", "Su club lo dirige un humano", "Ese club lo dirige un humano", "Ya juega en ese club", "No es un club", "Est\341 cedido", "Hay un traspaso o contrato pendiente", "Las reglas de traspaso del juego lo impiden"},
        {"Ikke en spiller", "Ingen kontrakt med en klub", "Hans klub styres af et menneske", "Den klub styres af et menneske", "Han spiller allerede for den klub", "Ikke en klub", "Han er udl\345nt", "En transfer eller kontrakt afventer", "Spillets transferregler afviser det"},
        {"Geen speler", "Geen contract bij een club", "Zijn club wordt door een mens beheerd", "Die club wordt door een mens beheerd", "Hij speelt al voor die club", "Geen club", "Hij is uitgeleend", "Een transfer of contract is in behandeling", "De transferregels van het spel weigeren het"},
        {"Ikke en spiller", "Ingen kontrakt med en klubb", "Klubben hans styres av et menneske", "Den klubben styres av et menneske", "Han spiller allerede for den klubben", "Ikke en klubb", "Han er utl\345nt", "En overgang eller kontrakt venter", "Spillets overgangsregler avviser det"},
        {"N\343o \351 um jogador", "Sem contrato com um clube", "O clube dele \351 controlado por um humano", "Esse clube \351 controlado por um humano", "Ele j\341 joga nesse clube", "N\343o \351 um clube", "Ele est\341 emprestado", "H\341 uma transfer\352ncia ou contrato pendente", "As regras de transfer\352ncia do jogo recusam"},
        {"Ingen spelare", "Inget kontrakt med en klubb", "Hans klubb styrs av en m\344nniska", "Den klubben styrs av en m\344nniska", "Han spelar redan f\366r den klubben", "Ingen klubb", "Han \344r utl\345nad", "En \366verg\345ng eller ett kontrakt v\344ntar", "Spelets \366verg\345ngsregler avvisar det"}}};
    const auto index = unsigned(refusal) - unsigned(MoveRefusal::not_a_player);
    return index < 9 ? words[language < words.size() ? language : 0][index] : std::string_view{};
}
}
