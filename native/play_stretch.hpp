#pragma once
#include "match_play.hpp"

#include <condition_variable>
#include <cstdint>
#include <exception>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

namespace cm::aot {
namespace guest { class Cpu; }

// Background matches whose plays run on the guest workers while the game thread sets up the next ones: the
// parallel match day (match_day_driver.cpp) and the simulated leagues' matches (simulated_stats.cpp). Both are
// Parallel Matches (CLAUDE.md, the approved exception; TASKS.md, "Parallel play phase", "slot -2", "Lever A").

// The generated squads of a background match (TASKS.md, "Parallel Matches: slot -2 shared by every set-up").
// Set-up (VIRTUAL_STAFF 0x10430090 with slot -2) fills clubs short of loaded players with generated persons, always
// in the same 50 records past the loaded ones: persons count+800 up (0x70 bytes, home from +800, away from +825),
// each with its attribute record at the same index of the 0x48-byte table (person+0x14 points to it); the clubs'
// squad lists (+0x98, 50 words) and the match object point to them. When set-ups run ahead of the plays, each
// match plays on its own copy of the records: its match object and its clubs' squad lists point there for the play,
// and the owners that turn a person's id into its record (TACTICS, FORMATION, the engine's contact events) go
// through person_in_play (match_play.hpp). Nothing else of a play reaches the real slot (CM_MATCH_SLOT_CHECK in the
// driver; measured live: no other read of the staff table's base in 744 plays). The records a match generated go
// back to the real slot, as its play left them, before its post-match work, which runs in the original's order. The
// generator writes every byte of the records it uses but the padding, and leaves the others alone, so the records
// another match did not generate stay as the original's order leaves them.
namespace generated_squads {
// At most this many matches are set up ahead of their plays.
inline constexpr std::size_t places = 32;
inline constexpr std::uint32_t slot_first = 800, attributes_size = 0x48;
inline constexpr std::uint32_t people_bytes = slot_records * person_size, attributes_bytes = slot_records * attributes_size;
inline constexpr std::uint32_t match_object_size = 0xe0bc, squad_list = 0x98;
// A match's fixture record (the one set-up is given, fixture + 4 in the day's list): its clubs.
inline constexpr std::uint32_t record_home = 0x1c, record_away = 0x20;
struct SlotCopy {
    std::uint32_t copy = 0;              // 0: the match points to no generated person
    std::uint32_t people = 0, attributes = 0;
    std::uint64_t generated = 0;         // bit n: record n is one of this match's own
    SlotView view() const { return {people, copy}; }
};
// The generated persons' slot as the tables stand (their sizes do not change during a match day).
std::pair<std::uint32_t, std::uint32_t> slot(guest::Cpu&);
// The slot's records the record's clubs list in their squads: its own generated persons.
std::uint64_t generated_persons(guest::Cpu&, std::uint32_t record, std::uint32_t people);
// The copies' range (GuestScratch::slot_copies), mapped on first use; nothing else may have mapped any of it.
void map_copies(State&);
// After a match's set-up: the slot copied to place `index`, and the match object's and its clubs' pointers moved there.
SlotCopy keep(guest::Cpu&, std::uint32_t record, std::uint32_t match, std::size_t index);
// Before the match's post-match work: the persons it generated, as its play left them, back in the real slot, and
// its pointers moved back there.
void give_back(guest::Cpu&, std::uint32_t record, std::uint32_t match, SlotCopy&);
// A private fixture record per place, beside the copies (for callers that set up every match on one record).
std::uint32_t record_place(std::size_t index);
inline constexpr std::uint32_t record_size = 0x68;
}

// One match of a stretch: set up on the game thread, played on a worker, finished on the game thread.
struct StretchMatch {
    std::uint32_t record = 0;      // the fixture record set-up was given
    std::uint32_t match = 0;       // the match object
    std::uint32_t stream = 0;      // its place in the caller's list: with the stretch's base, its RNG stream
    std::uint32_t extra = 0;       // the caller's own
    std::unique_ptr<PlayContext> play;    // parallel only
    generated_squads::SlotCopy slot;
};

// A stretch of matches handed to the workers as their set-ups return; their post-match work waits for the
// stretch's last play and runs in the caller's order. A play starts from its own hand-off (take_hand_off: the TOC
// and small data, DATE's buffers and MATCH_ENG's word as its set-up left them) and its own copy of the generated
// squads, and the game thread takes the league's turn while plays are in flight (LeagueTurn). A match's RNG stream
// comes from the game's cursor and salt when the stretch's first set-up returns and from its `stream`, so the
// result does not depend on which worker plays it, on how many there are, or on how far the set-ups have gone.
// Destroying the stretch (also when anything throws) cancels and waits for every worker, lowers plays_in_flight
// and gives every pending match its real slot back.
class PlayStretch {
public:
    // The play of one match on a worker (`w` on the worker's State, its play phase begun).
    using Play = void (*)(guest::Cpu& w, const StretchMatch&);
    // `parallel`: plays on the workers; otherwise the caller plays the matches itself on the game thread
    // (the driver's `phases`), and the stretch only keeps their generated squads.
    PlayStretch(guest::Cpu& game, bool parallel, Play play);
    ~PlayStretch();
    PlayStretch(const PlayStretch&) = delete;
    PlayStretch& operator=(const PlayStretch&) = delete;

    std::vector<StretchMatch>& pending() { return matches; }
    bool full() const { return matches.size() >= generated_squads::places; }
    bool active() const { return flight.active; }
    // A club of a pending match plays in this record: the stretch must be finished before its set-up.
    bool clashes(std::uint32_t home, std::uint32_t away) const;
    // After a match's set-up: its generated squads kept, and (parallel) its play handed to the workers. False when
    // a play of the stretch has failed: no more set-ups; finish_plays throws the error.
    bool add(std::uint32_t record, std::uint32_t match, std::uint32_t stream, std::uint32_t extra);
    // parallel: waits for the stretch's plays (the first error is thrown).
    void finish_plays();
    // Before a match's post-match work: its generated squads back in the real slot.
    void give_back(StretchMatch& match) { generated_squads::give_back(c, match.record, match.match, match.slot); }
    // After the post-match work of every pending match.
    void clear() { matches.clear(); }

private:
    guest::Cpu& c;
    const bool parallel;
    const Play play;
    std::vector<StretchMatch> matches;
    struct InFlight {
        std::mutex lock;
        std::condition_variable wake;
        std::size_t ready = 0, taken = 0;    // matches handed off; matches a worker has taken
        bool closed = false, cancelled = false;
        bool active = false;                 // plays_in_flight raised for this stretch
        std::size_t started = 0;             // workers running the stretch's job
        std::uint64_t base = 0;
        std::uint64_t mapped_end = 0;        // the game's heap is mapped up to here for the running workers
    } flight{};
    void map_heap_ahead();
    void start_workers();
    std::exception_ptr wait_workers(bool cancel) noexcept;
    std::exception_ptr stop_workers(bool cancel) noexcept;
    void play_one(State& worker, StretchMatch&);
    void worker_job(State& worker);
};
}
