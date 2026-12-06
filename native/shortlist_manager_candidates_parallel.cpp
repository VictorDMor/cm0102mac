#include "shortlist_manager_candidates_scan.hpp"
#include "guest_scratch.hpp"
#include "guest_worker_pool.hpp"
#include "match_day_driver.hpp"
#include "shortlist_worker_access.hpp"
#include "match_play.hpp"
#include "shortlist_manager_adapter.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <memory>
#include <thread>

// Each worker owns its guest stack, scratch heap, TOC and random stream.
// The shortlist filter holds the shared manager and transfer records during
// the calls that read them: shared while a call only reads, alone for the calls
// that move their cursors or change status bytes (shortlist_worker_access.hpp).
namespace cm::aot::shortlist_manager::candidates {
namespace {
bool enabled() {
    static const bool refused = [] {
        const char* value = std::getenv("CM_SHORTLIST_PARALLEL");
        return value && value[0] == '0' && !value[1];
    }();
    return !refused && match_day_order() == MatchDayOrder::parallel;
}
constexpr std::size_t fewest = 256;                    // below this a scan is judged in place
constexpr std::uint32_t frame_size = 0x1b0;
// What a worker's copy of the frame takes from the game thread's: the scan's locals (not the register saves and
// links below them, which are the worker's own) and the caller's parameter word eligibility reads.
constexpr std::uint32_t locals_from = 0x38, locals_to = 0x140;
constexpr std::array<unsigned, 9> kept{13, 14, 18, 19, 20, 21, 22, 23, 25};
bool said = false;
// The staff score on the workers too (Verdict::score); CM_SHORTLIST_STAFF_AHEAD=0 leaves it in the walk (for
// timing comparisons).
const bool score_ahead = [] { const char* value = std::getenv("CM_SHORTLIST_STAFF_AHEAD"); return !(value && value[0] == '0' && !value[1]); }();
const std::uint32_t score_control = [] { const char* value = std::getenv("CM_SHORTLIST_SCORE_CHECK"); return value && value[0] == '2' ? 1u : 0u; }();
}

void Scan::capture(Verdict& verdict) const {
    for (std::size_t n = 0; n < kept.size(); ++n) verdict.registers[n] = c.r(kept[n]);
    verdict.f29 = c.s.r<8>(guest::reg::fpr(29));
    verdict.f30 = c.s.r<8>(guest::reg::fpr(30));
    const auto bytes = c.s.memory.copy_out(at(0x38), verdict.locals.size());
    std::copy(bytes.begin(), bytes.end(), verdict.locals.begin());
    verdict.current_contract = c.u32(c.toc(slot::current_contract));
}
void Scan::restore(const Verdict& verdict) {
    for (std::size_t n = 0; n < kept.size(); ++n) c.set(kept[n], verdict.registers[n]);
    c.s.wr<8>(guest::reg::fpr(29), verdict.f29);
    c.s.wr<8>(guest::reg::fpr(30), verdict.f30);
    // The locals around the quote object (0x78-0xdc), which the scan's set-up built and judging does not change:
    // its bytes stay the game thread's own.
    c.s.memory.copy_in(at(0x38), std::vector<std::uint8_t>(verdict.locals.begin(), verdict.locals.begin() + (local::quote - 0x38)));
    c.s.memory.copy_in(at(0xdc), std::vector<std::uint8_t>(verdict.locals.begin() + (0xdc - 0x38), verdict.locals.end()));
    // The scratch word judging publishes the candidate's contract in (the worker wrote its own copy).
    c.put32(c.toc(slot::current_contract), verdict.current_contract);
}

bool Scan::condition_current(std::uint32_t person) const {
    // 0x10187a40's stores: the one-time set-up of five small-data bytes (initialize_daily_cache), then the daily
    // update unless the person is null, out of range, without +0x14, or the record's date is today's
    // (prepare_daily_update).
    for (const std::int32_t once : {-0x3947, -0x3948, -0x3949, -0x394a, -0x394c})
        if (c.u8(c.r(2) + std::uint32_t(once)) == 0) return false;
    if (person == 0) return true;
    const auto id = c.i32(person);
    if (id >= c.i32(c.toc(-0x7be4)) || c.u32(person + 0x14) == 0) return true;
    const auto record = c.u32(c.u32(c.toc(slot::injuries))) + std::uint32_t(id) * 0x24;
    const auto today = c.toc(-0x7b80);
    return c.u16(record + 2) == c.u16(today + 2) && c.i16(record) == c.i16(today);
}

void Scan::check_staff_score(std::uint32_t ahead) {
    static const bool on = [] { const char* value = std::getenv("CM_SHORTLIST_SCORE_CHECK"); return value && (value[0] == '1' || value[0] == '2'); }();
    if (!on) return;
    static std::uint64_t checked = 0, differ = 0;
    const auto in_place = staff_score();
    ++checked;
    if (in_place != ahead && ++differ <= 20)
        std::fprintf(stderr, "Staff score differs: person 0x%08x club 0x%08x in place %d, from the worker %d\n", unsigned(person),
                     unsigned(club_address), int(in_place), int(ahead));
    if ((checked & (checked - 1)) == 0 || (checked % 50000) == 0)
        std::fprintf(stderr, "Staff scores checked: %llu, differing: %llu\n", (unsigned long long)checked, (unsigned long long)differ);
}

// The workers' batch. Slices of `per_slice` entries are handed out in the walk's order, and each is published
// when judged, so the walk takes the first verdicts while the workers judge the rest. That is exact because the
// walk's valuations write nothing eligibility reads and read nothing it writes (measured with `--club-sharing`,
// "streaming verdicts", and live on the multi-league holiday); the one record both walk, a transfer list's
// cursor (0x103f83c0), the game thread walks under the transfer records' lock (TransferHold). What judging
// starts from is taken before the walk: the frame's locals and the game's small data, DATE's buffers and the
// scratch word (take_hand_off), which the valuations go on writing.
struct Scan::Batch {
    std::vector<std::unique_ptr<GuestWorker>>* workers = nullptr;
    std::size_t started = 0, slices = 0;
    std::atomic<std::size_t> next_slice{0};
    std::unique_ptr<std::atomic<std::uint8_t>[]> done;   // per slice: 0 pending, 1 judged, 2 failed
    std::atomic<bool> stop{false};                       // a slice failed: no more are handed out
    std::atomic<std::size_t> running{0};                  // jobs not yet ended
    shortlist_workers::SharedRecords shared_records;
    std::vector<std::uint8_t> frame_locals;
    PlayContext hand_off;
    bool finished = false, failed = false;
};
namespace {
constexpr std::size_t per_slice = 64;
// The scan whose batch is in flight (the game thread only): a scan that a valuation reached would first see it
// finish, so two batches never share the workers.
Scan* streaming = nullptr;
// CM_SHORTLIST_STREAM_CONTROL=1: the walk takes the verdicts of each scan's first slice in pairs swapped, a
// negative control the results comparison must catch.
// CM_SHORTLIST_STREAM=0: the walk begins once the whole batch is judged, as before streaming (for comparisons).
const bool stream = [] { const char* value = std::getenv("CM_SHORTLIST_STREAM"); return !(value && value[0] == '0' && !value[1]); }();
const bool swapped_control = [] { const char* value = std::getenv("CM_SHORTLIST_STREAM_CONTROL"); return value && value[0] == '1' && !value[1]; }();
// CM_SHORTLIST_WAIT_STATS=FILE: the walk's waits for verdicts (first slice, later slices), rewritten into FILE every
// 512 waits (a diagnostic; the driven game's stderr is not kept).
struct WaitStats {
    const char* path = std::getenv("CM_SHORTLIST_WAIT_STATS");
    std::uint64_t first_ns = 0, later_ns = 0, first_waits = 0, later_waits = 0;
    void add(bool first, std::uint64_t ns) {  // the game thread only (Scan::verdict_ready)
        if (!path) return;
        (first ? first_ns : later_ns) += ns;
        ++(first ? first_waits : later_waits);
        if ((first_waits + later_waits) % 512 == 0) write();
    }
    void write() const {
        if (!path) return;
        if (FILE* out = std::fopen(path, "w")) {
            std::fprintf(out, "first slice %llu waits %.1f ms, later slices %llu waits %.1f ms\n", (unsigned long long)first_waits,
                         double(first_ns) / 1e6, (unsigned long long)later_waits, double(later_ns) / 1e6);
            std::fclose(out);
        }
    }
    ~WaitStats() { if (path) write(); }
} wait_stats;
}

std::size_t Scan::verdict_index(std::size_t n) const {
    return swapped_control && n < per_slice && (n ^ 1) < verdicts.size() ? n ^ 1 : n;
}

bool Scan::judge_on_workers() {
    // Never under running workers: they hold references to this scan's entries and verdicts.
    finish_workers();
    verdicts.clear(); judged_entries.clear(); next_verdict = 0; ready_slices = 0; batch.reset();
    if (streaming) streaming->finish_workers();
    // Not under a diagnostic that watches the judging or the memory (they follow one thread), nor while the
    // workers play a stretch of matches beside the game thread (match_day_driver.cpp).
    if (!enabled() || play_context(c.s) || plays_in_flight.load(std::memory_order_acquire) > 0 || shortlist_candidate_hook ||
        c.s.memory.date_observer || c.s.memory.read_trace) return false;
    // The entries in the walk's order (Scan::walk, read only).
    for (std::int32_t category = std::int8_t(c.u8(at(local::category))), offset = c.i32(at(local::category_offset));
         category <= c.i32(at(local::last_category)); ++category, offset += 4) {
        const auto list = c.u32(manager + c.u32(at(local::lists_offset)) + std::uint32_t(offset) + 0x18);
        if (c.i32(list) == -1) break;
        const std::int32_t count = c.i32(manager + std::uint32_t(offset) + 0x98);
        for (std::int32_t index = 0; index < count; ++index) judged_entries.push_back(list + std::uint32_t(index) * 12);
    }
    if (judged_entries.size() < fewest) { judged_entries.clear(); return false; }
    auto& workers = guest_workers(c.s);
    verdicts.resize(judged_entries.size());
    batch = std::make_shared<Batch>();
    auto& b = *batch;
    b.workers = &workers;
    b.slices = (judged_entries.size() + per_slice - 1) / per_slice;
    b.done = std::make_unique<std::atomic<std::uint8_t>[]>(b.slices);
    b.frame_locals = c.s.memory.copy_out(at(locals_from), locals_to - locals_from);
    take_hand_off(c.s, b.hand_off);
    const auto excluded = c.u32(at(local::excluded));
    // The streams come from the game's own RNG state as this scan finds it and from the row it fills: the same
    // save and day give the same verdicts.
    const std::uint64_t base = (std::uint64_t(c.u32(cursor_slot)) << 32 | c.u32(salt_slot)) ^ (std::uint64_t(row.address) * UINT64_C(0x9e3779b97f4a7c15));
    const auto row_address_now = row.address, club_address_now = club.address;
    const std::size_t used = std::min<std::size_t>(workers.size(), judged_entries.size() / per_slice);
    const auto job = [&b, &entries = judged_entries, &verdicts = verdicts, excluded, base, row_address_now, club_address_now](State& worker) {
        struct Ended { Batch& b; ~Ended() { b.running.fetch_sub(1, std::memory_order_release); } } ended{b};
        {
            const shortlist_workers::RecordScope record_scope(b.shared_records);
            Cpu w{worker};
            PlayContext context;
            context.toc = b.hand_off.toc;
            context.date = b.hand_off.date;
            context.engine = b.hand_off.engine;
            begin_play(worker, context, base);
            struct End { State& s; PlayContext& context; ~End() { try { end_play(s, context); } catch (...) {} } } end{worker, context};
            guest::Frame own(w, entry, frame_size, {.first_gpr = 13, .gpr_offset = -0x6c, .first_fpr = 29});
            worker.memory.copy_in(own.at(locals_from), b.frame_locals);
            w.put32(own.at(local::excluded), excluded);
            Scan scan(w, own, row_address_now, club_address_now);
            // The RNG's variables are reached through the worker's TOC copy.
            scan.salt_slot = w.toc(slot::random_salt);
            scan.cursor_slot = w.toc(slot::random_cursor);
            while (!b.stop.load(std::memory_order_relaxed)) {
                const auto slice = b.next_slice.fetch_add(1);
                if (slice >= b.slices) break;
                try {
                    for (auto n = slice * per_slice; n < std::min((slice + 1) * per_slice, entries.size()); ++n) {
                        seed_stream(worker, base + n * UINT64_C(0xbf58476d1ce4e5b9));
                        if (!scan.eligible(entries[n])) continue;
                        verdicts[n].eligible = true;
                        scan.capture(verdicts[n]);
                        if (score_ahead && !nonzero(w, std::int8_t(scan.player_row))) {
                            verdicts[n].score = scan.staff_score(score_control);
                            verdicts[n].scored = true;
                        }
                    }
                } catch (...) {
                    b.done[slice].store(2, std::memory_order_release);
                    b.stop.store(true, std::memory_order_release);
                    throw;
                }
                b.done[slice].store(1, std::memory_order_release);
            }
            own.leave();
        }
    };
    std::exception_ptr failure;
    try {
        for (; b.started < used; ++b.started) {
            b.running.fetch_add(1, std::memory_order_relaxed);
            try { workers[b.started]->start(job); } catch (...) { b.running.fetch_sub(1, std::memory_order_relaxed); throw; }
        }
    } catch (...) { failure = std::current_exception(); }
    if (failure && b.started && stream && !said) {
        said = true;
        std::fprintf(stderr, "Shortlist judging: a worker could not start; the others judge the scan\n");
    }
    if (b.started) {
        streaming = this;
        if (!stream) {
            finish_workers();
            if (failure || b.failed) {
                // As before streaming: a failure on the workers has the whole scan judged in place.
                batch.reset();
                verdicts.clear(); judged_entries.clear();
                return false;
            }
        }
    } else {
        // None could start: the scan is judged in place, as without workers.
        b.finished = true;
        batch.reset();
        verdicts.clear(); judged_entries.clear();
        if (!said) { said = true; std::fprintf(stderr, "Shortlist judging on workers failed (no worker started): judged in place\n"); }
        return false;
    }
    return true;
}

bool Scan::verdict_ready(std::size_t n) {
    const auto slice = n / per_slice;
    if (slice < ready_slices) return true;
    if (!batch) return false;
    auto& b = *batch;
    auto& flag = b.done[slice];
    struct Timed {
        bool on;
        std::size_t slice;
        std::chrono::steady_clock::time_point start = on ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
        ~Timed() {
            if (!on) return;
            wait_stats.add(slice == 0, std::uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                std::chrono::steady_clock::now() - start).count()));
        }
    } timed{wait_stats.path && flag.load(std::memory_order_acquire) == 0, slice};
    for (unsigned waits = 0; flag.load(std::memory_order_acquire) == 0;) {
        if (b.finished || b.stop.load(std::memory_order_acquire) || b.running.load(std::memory_order_acquire) == 0) { finish_workers(); break; }
        // Spin briefly, then give the core away; never nap: a slice takes some tens of microseconds.
        if (++waits < 256) {
#if defined(__aarch64__)
            __builtin_arm_isb(15);
#endif
        } else std::this_thread::yield();
    }
    if (flag.load(std::memory_order_acquire) == 1) { ready_slices = slice + 1; return true; }
    // A slice failed or was never judged: the rest of the scan is judged in place, once no worker runs.
    finish_workers();
    verdicts.clear(); judged_entries.clear(); next_verdict = 0; ready_slices = 0;
    return false;
}

void Scan::finish_workers() noexcept {
    if (!batch || batch->finished) return;
    auto& b = *batch;
    b.finished = true;
    if (streaming == this) streaming = nullptr;
    std::exception_ptr failure;
    for (std::size_t n = 0; n < b.started; ++n)
        try { (*b.workers)[n]->wait(); } catch (...) { if (!failure) failure = std::current_exception(); }
    b.failed = failure != nullptr;
    if (failure && !said) {
        // Should not happen; said once. The entries of a failed slice and after it are judged in place.
        said = true;
        try { std::rethrow_exception(failure); }
        catch (const std::exception& error) { std::fprintf(stderr, "Shortlist judging on workers failed (%s): judged in place\n", error.what()); }
        catch (...) { std::fprintf(stderr, "Shortlist judging on workers failed: judged in place\n"); }
    }
}

Scan::TransferHold::TransferHold(Scan& scan) {
    if (!scan.batch || scan.batch->finished) return;
    batch_ = scan.batch.get();
    // In the lock order (transfers, then manager_list): a transfers holder may reach 0x101b1620, which walks the
    // listing list by its cursor (shortlist_worker_access.hpp).
    batch_->shared_records.transfers.lock();
    batch_->shared_records.manager_list.lock();
}
Scan::TransferHold::~TransferHold() {
    if (!batch_) return;
    batch_->shared_records.manager_list.unlock();
    batch_->shared_records.transfers.unlock();
}
}
