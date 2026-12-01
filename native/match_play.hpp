#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace cm::aot {
struct State;
namespace guest { class Cpu; }

// The play phase of one background match on a guest worker (TASKS.md, "Parallel play phase"): what makes the
// worker's context private, and the shared writes the phase holds back for the game thread.
// Private, set up by begin_play: the worker's copy of the game's TOC (r2 points into it), its RNG stream (the
// pool cursor, the salt and the C runtime's state, all seeded from `seed`), and its copies of the scratch
// statics that plays of one day were measured to share (DATE's buffers, one word of MATCH_ENG).
// Held back, replayed by replay_deferred in fixture order after the phase:
//  - TACTICS 0x103af130, the formation results of a finished fixture;
//  - INJURY 0x10186cd0, the contact notes: merged here by the original's rule so the play gets the bytes it
//    would get from the real list (were the person's entry new there, as it is unless a stale one survived);
//  - OFFICIALS_MANAGER 0x102d4590, the referee's grade.
struct PlayContext {
    struct Result { std::uint32_t tactics, fixture; };
    struct Note { std::uint32_t key; std::uint8_t kind, strength; };
    struct Grade { std::uint32_t officials; std::array<std::uint8_t, 8> record; };
    std::vector<Result> results;
    std::vector<Note> notes;
    std::vector<Grade> grades;
    // What the play starts from, taken on the game thread when the match's set-up returns (take_hand_off): the
    // game's TOC and small data (r2 - 0x8000 up), DATE's static buffers and MATCH_ENG's word at 0x1091e154. The
    // game thread may go on with other set-ups while the play runs, so the play never reads those from the game.
    std::vector<std::uint8_t> toc;
    std::array<std::uint8_t, 0x58> date{};
    std::uint32_t engine = 0;
    // Offsets from r2 of the words of the TOC copy the play left changed, other than its RNG state: small
    // data the play wrote, which stays with the copy. The game thread reports each offset once.
    std::vector<std::int32_t> private_writes;
    // INJURY 0x10186cd0 on a worker.
    void note(guest::Cpu&, std::uint32_t key_at, std::uint32_t kind_at, std::uint32_t strength_at);
};
// On the game thread, when the match's set-up returns: the state its play starts from (PlayContext::toc above).
void take_hand_off(const State& game, PlayContext&);
// On the worker's thread, around one match: the State must own a scratch range (guest_scratch.hpp). Without a
// hand-off in the context, begin_play takes it from the game's memory (sound only while the game thread waits).
void begin_play(State& worker, PlayContext&, std::uint64_t seed);
void end_play(State& worker, PlayContext&);
// Between begin_play and end_play: restarts the worker's RNG stream from another seed (one stream per unit of
// work, so results do not depend on how the units were shared out).
void seed_stream(State& worker, std::uint64_t seed);
// On the game thread, after a stretch: names on stderr each small-data word a play wrote that was not seen before.
void report_private_writes(const PlayContext&);
// On the game thread: the held-back calls of one match. `cells` is the address of 16 free bytes of guest memory.
void replay_deferred(guest::Cpu&, const PlayContext&, std::uint32_t cells);
// The generated persons of a play (match_day_driver.cpp, "slot -2"): while a view is set on this thread, a person
// record the play finds by its id (the staff table's base plus id times 0x70) is the play's own copy when it lies
// in the generated persons' slot. The owners that turn ids into records during a play go through person_in_play.
// The slot: 50 person records of 0x70 bytes.
inline constexpr std::uint32_t slot_records = 50, person_size = 0x70;
struct SlotView { std::uint32_t people = 0, copy = 0; };
inline thread_local const SlotView* slot_view = nullptr;
inline std::uint32_t person_in_play(std::uint32_t record) {
    const auto* view = slot_view;
    if (!view || record - view->people >= slot_records * person_size) [[likely]] return record;
    return record - view->people + view->copy;
}
class SlotViewScope {
public:
    explicit SlotViewScope(const SlotView* view) : saved(slot_view) { slot_view = view && view->copy ? view : nullptr; }
    ~SlotViewScope() { slot_view = saved; }
    SlotViewScope(const SlotViewScope&) = delete;
    SlotViewScope& operator=(const SlotViewScope&) = delete;
private:
    const SlotView* saved;
};
// Raised on the game thread while plays run on the workers beside it (the parallel match driver's stretches).
inline std::atomic<int> plays_in_flight{0};
// For the league's routines a play enters (the order of the standings and the title check work in buffers
// the league owns): one play at a time, and the game thread waits its turn too while plays are in flight.
// Does nothing otherwise.
class LeagueTurn {
public:
    explicit LeagueTurn(const State&);
    ~LeagueTurn();
    LeagueTurn(const LeagueTurn&) = delete;
    LeagueTurn& operator=(const LeagueTurn&) = delete;
private:
    bool held;
};
}
