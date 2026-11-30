#pragma once
// Debugging action "Move Player": a player contracted to a CPU club joins another CPU club at once, on a free
// transfer, with the contract the game itself would draw up for him at that club (the terms of his minimum quote
// 0x10081b10: 0x10374f50 for squad roles 1 and 2, the lower), five seasons long and with no bonuses or clauses.
// The move runs through the game's own filing and completion routines (debug_move_player.cpp).
#include <cstdint>
#include <string_view>
#include <vector>

namespace cm::aot {
struct State;

enum class MoveRefusal {
    none,
    not_a_player,            // not a person of the table, no player record (+0x14), or not in a player's role (0xb)
    no_club_contract,        // no primary contract, a contract of kind 5 (no club), or one with a national team
    human_current_club,      // the club holding the contract is a human's (0x1014c2e0, with or without absences)
    human_destination,
    same_club,
    destination_not_a_club,  // not a record of the clubs table, or one of the national teams at its end
    on_loan,                 // a secondary (loan) contract, or the person plays for another club than his contract's
    pending_transfer,        // an offer for him in the offer table, an exchange listing him, a pending or deferred
                             // contract, or a move the transfer manager has due for him
    other_refused,           // the game's own rules: nations and registration (0x103fa290), squad room (0x103f4fd0)
};

// What would stop the move, without writing guest memory (the stack below the caller's frame aside) or drawing
// from the generator. `destination_club` 0 asks only about the player's side.
MoveRefusal debug_move_player_refusal(State&, std::uint32_t person, std::uint32_t destination_club);
// Performs the move when the Move Player option is on and nothing refuses it; otherwise returns false and writes
// nothing.
bool debug_move_player(State&, std::uint32_t person, std::uint32_t destination_club);
// The same, answering why: `none` when he moved. A failure after the first write (the game's filing or completion
// stops) puts every mapped byte back as it was and answers `other_refused`; it never throws.
MoveRefusal debug_move_player_result(State&, std::uint32_t person, std::uint32_t destination_club);
// For checks only: makes the move fail once, after the offer and pending contract are filed.
inline bool debug_move_player_fail_after_filing = false;
// The wage rule: the mean of the two neighbours' wages where the player's ability would enter the club's players
// sorted by ability (best first; ties: by id, and he goes after the equals, so the neighbour above may be an
// equal); the single neighbour's wage at either end; `current_wage` for an empty list; integer division.
struct MoveWageEntry { std::int32_t ability; std::uint32_t wage; std::uint32_t id; };
std::uint32_t debug_move_neighbour_wage(std::vector<MoveWageEntry> squad, std::int32_t ability, std::uint32_t current_wage);
// A short reason in the game's language (11 languages, the game's single-byte text); empty for none.
std::string_view debug_move_refusal_text(unsigned language, MoveRefusal);
}
