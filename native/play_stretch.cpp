#include "play_stretch.hpp"
#include "guest_abi.hpp"
#include "guest_scratch.hpp"
#include "guest_worker_pool.hpp"

#include <algorithm>
#include <stdexcept>
#include <tuple>

namespace cm::aot {
using guest::Cpu;

namespace generated_squads {
namespace {
// The copies: a fixed range of guest memory outside the game's heap, one place per match of a stretch; after them
// one fixture record per place.
constexpr std::uint32_t copies_start = GuestScratch::slot_copies, copy_size = 0x2400;
constexpr std::uint32_t records_start = copies_start + copy_size * places, record_stride = 0x80;
static_assert(people_bytes + attributes_bytes <= copy_size && record_size <= record_stride);
static_assert(records_start + record_stride * places <= GuestScratch::slot_copies + GuestScratch::slot_copies_size);
static_assert(GuestScratch::slot_copies >= 0x71000000 + 0x100000 * GuestScratch::limit &&
              GuestScratch::slot_copies + GuestScratch::slot_copies_size <= GuestScratch::start(0));

std::uint32_t read_word(const std::vector<std::uint8_t>& bytes, std::uint32_t at) {
    return std::uint32_t(bytes[at]) << 24 | std::uint32_t(bytes[at + 1]) << 16 | std::uint32_t(bytes[at + 2]) << 8 | bytes[at + 3];
}
void write_word(std::vector<std::uint8_t>& bytes, std::uint32_t at, std::uint32_t value) {
    for (unsigned n = 0; n < 4; ++n) bytes[at + n] = std::uint8_t(value >> (24 - 8 * n));
}
// Rewrites each word of the range that holds the start of a record of either table to the same record of the other place.
void repoint(Cpu& c, std::uint32_t start, std::uint32_t size, std::uint32_t people_from, std::uint32_t people_to,
             std::uint32_t attributes_from, std::uint32_t attributes_to) {
    auto bytes = c.s.memory.copy_out(start, size);
    for (std::uint32_t at = 0; at + 4 <= size; at += 4) {
        const auto value = read_word(bytes, at);
        if (value - people_from < people_bytes && (value - people_from) % person_size == 0) write_word(bytes, at, value - people_from + people_to);
        else if (value - attributes_from < attributes_bytes && (value - attributes_from) % attributes_size == 0)
            write_word(bytes, at, value - attributes_from + attributes_to);
    }
    c.s.memory.copy_in(start, bytes);
}
// The match object and its clubs' squad lists.
void repoint_match(Cpu& c, std::uint32_t record, std::uint32_t match, std::uint32_t people_from, std::uint32_t people_to,
             std::uint32_t attributes_from, std::uint32_t attributes_to) {
    repoint(c, match, match_object_size, people_from, people_to, attributes_from, attributes_to);
    for (const auto club_at : {record_home, record_away})
        repoint(c, c.u32(record + club_at) + squad_list, slot_records * 4, people_from, people_to, attributes_from, attributes_to);
}
}

std::pair<std::uint32_t, std::uint32_t> slot(Cpu& c) {
    return {c.u32(c.toc(-0x7be0)) + (c.u32(c.toc(-0x7be4)) + slot_first) * person_size,
            c.u32(c.toc(-0x7b38)) + (c.u32(c.toc(-0x74d4)) + slot_first) * attributes_size};
}
std::uint64_t generated_persons(Cpu& c, std::uint32_t record, std::uint32_t people) {
    std::uint64_t generated = 0;
    for (const auto club_at : {record_home, record_away})
        for (std::uint32_t n = 0; n < slot_records; ++n) {
            const auto person = c.u32(c.u32(record + club_at) + squad_list + 4 * n) - people;
            if (person < people_bytes && person % person_size == 0) generated |= std::uint64_t{1} << (person / person_size);
        }
    return generated;
}
void map_copies(State& s) {
    bool mapped = false;
    for (const auto& [address, bytes] : s.memory.mapped_ranges()) {
        if (address + bytes <= copies_start || address >= copies_start + GuestScratch::slot_copies_size) continue;
        if (address != copies_start || bytes != GuestScratch::slot_copies_size) throw std::logic_error("The generated squads' copies overlap other guest memory");
        mapped = true;
    }
    if (!mapped) s.memory.map(copies_start, GuestScratch::slot_copies_size);
}
SlotCopy keep(Cpu& c, std::uint32_t record, std::uint32_t match, std::size_t index) {
    SlotCopy kept;
    std::tie(kept.people, kept.attributes) = slot(c);
    kept.generated = generated_persons(c, record, kept.people);
    if (!kept.generated) return kept;
    if (index >= places) throw std::logic_error("More set-ups ahead of their plays than places for their generated squads");
    map_copies(c.s);
    kept.copy = copies_start + std::uint32_t(index) * copy_size;
    auto people = c.s.memory.copy_out(kept.people, people_bytes);
    for (std::uint32_t at = 0x14; at < people_bytes; at += person_size) {
        const auto row = read_word(people, at) - kept.attributes;
        if (row < attributes_bytes) write_word(people, at, kept.copy + people_bytes + row);
    }
    c.s.memory.copy_in(kept.copy, people);
    c.s.memory.copy_in(kept.copy + people_bytes, c.s.memory.copy_out(kept.attributes, attributes_bytes));
    repoint_match(c, record, match, kept.people, kept.copy, kept.attributes, kept.copy + people_bytes);
    return kept;
}
void give_back(Cpu& c, std::uint32_t record, std::uint32_t match, SlotCopy& kept) {
    if (!kept.copy) return;
    const auto copy_attributes = kept.copy + people_bytes;
    for (std::uint32_t n = 0; n < slot_records; ++n) {
        if (!(kept.generated >> n & 1)) continue;
        auto person = c.s.memory.copy_out(kept.copy + n * person_size, person_size);
        const auto row = read_word(person, 0x14) - copy_attributes;
        if (row < attributes_bytes) {
            write_word(person, 0x14, kept.attributes + row);
            c.s.memory.copy_in(kept.attributes + row, c.s.memory.copy_out(copy_attributes + row, attributes_size));
        }
        c.s.memory.copy_in(kept.people + n * person_size, person);
    }
    repoint_match(c, record, match, kept.copy, kept.people, copy_attributes, kept.attributes);
    kept.copy = 0;
}
std::uint32_t record_place(std::size_t index) {
    if (index >= places) throw std::logic_error("More set-ups ahead of their plays than places for their records");
    return records_start + std::uint32_t(index) * record_stride;
}
}

PlayStretch::PlayStretch(Cpu& game, bool parallel_plays, Play play_match) : c(game), parallel(parallel_plays), play(play_match) {
    matches.reserve(generated_squads::places);
    // Mapped before any worker runs beside the set-ups.
    if (parallel) generated_squads::map_copies(c.s);
}
// Whatever threw during the stretch (set-up, play, post-match): no worker is left running (plays in flight are
// cancelled and waited for) and no match object or squad list is left pointing into the copies.
PlayStretch::~PlayStretch() {
    stop_workers(true);
    for (auto& match : matches)
        try { give_back(match); } catch (...) {}
}

bool PlayStretch::clashes(std::uint32_t home, std::uint32_t away) const {
    for (const auto& match : matches)
        for (const auto club_at : {generated_squads::record_home, generated_squads::record_away})
            if (const auto club = c.u32(match.record + club_at); club == home || club == away) return true;
    return false;
}

// A worker checks its block copies and fills (Memory::copy_out, copy_in, clear) against the ranges mapped when it
// started, and the set-ups beside it grow the game's heap (the later matches' objects land there). So the heap is
// mapped ahead before workers start (mapped, untouched pages: nothing a guest reads changes), and a set-up that
// grows it past that restarts them on the new mappings (results do not depend on it). The growth itself
// (Memory::map in that set-up) still runs beside the workers: their range lists are their own copies, and the
// shared page table entries they read only move to a later end (aligned 64-bit stores).
void PlayStretch::map_heap_ahead() {
    constexpr std::uint64_t heap_ahead = 0x1000000, heap_limit = 0x30000000;
    const auto end = std::min<std::uint64_t>(std::uint64_t(c.s.heap_end) + heap_ahead, heap_limit);
    if (end > c.s.heap_end) c.s.memory.map(c.s.heap_end, end - c.s.heap_end);
    flight.mapped_end = std::max<std::uint64_t>(end, c.s.heap_end);
}
void PlayStretch::start_workers() {
    map_heap_ahead();
    flight.closed = false;
    for (auto& worker : guest_workers(c.s)) {
        worker->start([this](State& state) { worker_job(state); });
        ++flight.started;
    }
}
// Closes (or cancels) the stretch for the running workers and waits for them: closed, they first play every match
// handed off. The first error is returned.
std::exception_ptr PlayStretch::wait_workers(bool cancel) noexcept {
    {
        const std::lock_guard held(flight.lock);
        (cancel ? flight.cancelled : flight.closed) = true;
    }
    flight.wake.notify_all();
    std::exception_ptr failure;
    auto& list = guest_workers(c.s);
    for (std::size_t n = 0; n < flight.started && n < list.size(); ++n)
        try { list[n]->wait(); } catch (...) { if (!failure) failure = std::current_exception(); }
    flight.started = 0;
    return failure;
}
std::exception_ptr PlayStretch::stop_workers(bool cancel) noexcept {
    if (!flight.active) return nullptr;
    const auto failure = wait_workers(cancel);
    flight.active = false;
    plays_in_flight.fetch_sub(1, std::memory_order_acq_rel);
    return failure;
}
void PlayStretch::play_one(State& worker, StretchMatch& match) {
    Cpu w{worker};
    const auto view = match.slot.view();
    const SlotViewScope slot_scope(&view);
    begin_play(worker, *match.play, flight.base ^ (std::uint64_t(match.stream) + 1) * UINT64_C(0x9e3779b97f4a7c15));
    // Ends the play on every path; its own failure (a play that ended on another TOC) is not thrown over another.
    struct End {
        State& s; PlayContext& play; int unwinding = std::uncaught_exceptions();
        ~End() noexcept(false) { try { end_play(s, play); } catch (...) { if (std::uncaught_exceptions() == unwinding) throw; } }
    } end{worker, *match.play};
    play(w, match);
}
// Each worker takes the next match handed off until the stretch is closed and none is left, or cancelled. A play
// that throws cancels the rest; the game thread finds the error at its next hand-off or at finish_plays.
void PlayStretch::worker_job(State& worker) {
    for (;;) {
        StretchMatch* match;
        {
            std::unique_lock held(flight.lock);
            flight.wake.wait(held, [&] { return flight.cancelled || flight.closed || flight.taken < flight.ready; });
            if (flight.cancelled || flight.taken >= flight.ready) return;
            match = matches.data() + flight.taken++;
        }
        try { play_one(worker, *match); }
        catch (...) {
            { const std::lock_guard held(flight.lock); flight.cancelled = true; }
            flight.wake.notify_all();
            throw;
        }
    }
}
bool PlayStretch::add(std::uint32_t record, std::uint32_t match, std::uint32_t stream, std::uint32_t extra) {
    if (full()) throw std::logic_error("A stretch outgrew its pending list");
    const auto* storage = matches.data();
    matches.push_back({record, match, stream, extra, parallel ? std::make_unique<PlayContext>() : nullptr, {}});
    if (matches.data() != storage && flight.active) throw std::logic_error("The pending matches moved under the workers");
    matches.back().slot = generated_squads::keep(c, record, match, matches.size() - 1);
    if (!parallel) return true;
    take_hand_off(c.s, *matches.back().play);
    if (!flight.active) {
        if (guest_workers(c.s).empty()) throw std::logic_error("No guest worker to play the matches on");
        flight.ready = flight.taken = 0;
        flight.closed = flight.cancelled = false;
        flight.base = std::uint64_t(c.u32(c.toc(-0x7b84))) << 32 | c.u32(c.toc(-0x7b90));   // the cursor and the salt
        plays_in_flight.fetch_add(1, std::memory_order_acq_rel);
        flight.active = true;
        start_workers();
    } else if (c.s.heap_end > flight.mapped_end) {
        // This set-up outgrew the mapping the workers know: they finish what they hold, then start again.
        if (const auto failure = wait_workers(false)) std::rethrow_exception(failure);
        start_workers();
    }
    bool failed;
    {
        const std::lock_guard held(flight.lock);
        flight.ready = matches.size();
        failed = flight.cancelled;
    }
    flight.wake.notify_one();
    return !failed;
}
void PlayStretch::finish_plays() {
    if (!parallel || (matches.empty() && !flight.active)) return;
    if (!flight.active) throw std::logic_error("Matches set up but never handed to the workers");
    if (const auto failure = stop_workers(false)) std::rethrow_exception(failure);
    if (flight.taken != matches.size()) throw std::logic_error("A stretch ended with matches nobody played");
    for (const auto& match : matches) report_private_writes(*match.play);
}
}
