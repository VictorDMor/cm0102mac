#pragma once
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <thread>

namespace cm::aot::shortlist_workers {
// A waiter spins briefly, then yields its core, then naps, so a holder that
// lost its core (a loaded machine, a sleeping display) gets it back. A
// std::mutex parked waiters in the kernel, which in a New Game's shortlist
// scans took most of the workers' judging time.
inline void back_off(unsigned& waits) noexcept {
    if (++waits < 256) {
#if defined(__aarch64__)
        __builtin_arm_isb(15);
#else
        std::this_thread::yield();
#endif
    } else if (waits < 512) std::this_thread::yield();
    else std::this_thread::sleep_for(std::chrono::microseconds(50));
}

// A readers-writer lock for sections of a few guest calls that every worker
// enters for every entry it judges. Most entries only read the shared records,
// so readers announce themselves in a slot of their own (no cache line shared
// between readers) and only check that no writer holds or awaits the lock; a
// writer takes the writer flag, which turns new readers away, and waits for the
// announced readers to leave. Writers are rare (a loan row's transfer check, a
// person with an offer marker, a list walk the native search cannot answer).
class ReadersWriterLock {
public:
    static constexpr unsigned slots = 32;
    void lock_shared(unsigned slot) noexcept {
        auto& reading = readers_[slot].reading;
        for (unsigned waits = 0;;) {
            reading.store(true, std::memory_order_seq_cst);
            if (!writer_.load(std::memory_order_seq_cst)) return;
            reading.store(false, std::memory_order_release);
            while (writer_.load(std::memory_order_relaxed)) back_off(waits);
        }
    }
    void unlock_shared(unsigned slot) noexcept { readers_[slot].reading.store(false, std::memory_order_release); }
    void lock() noexcept {
        for (unsigned waits = 0; writer_.exchange(true, std::memory_order_seq_cst);)
            while (writer_.load(std::memory_order_relaxed)) back_off(waits);
        for (auto& reader : readers_)
            for (unsigned waits = 0; reader.reading.load(std::memory_order_seq_cst);) back_off(waits);
    }
    void unlock() noexcept { writer_.store(false, std::memory_order_release); }
private:
    struct alignas(128) Slot { std::atomic<bool> reading{false}; };
    std::array<Slot, slots> readers_{};
    alignas(128) std::atomic<bool> writer_{false};
};

// Lock order: transfers before manager_list. A manager_list holder (the listing
// lookup 0x101b1620 and its error report) never asks for transfers; a transfers
// holder may reach 0x101b1620, which takes manager_list inside it.
// One batch owns the locks. Workers share the guest records; the game thread,
// which walks the scan beside them, takes transfers alone for the one valuation
// call that walks those lists (Scan::TransferHold); nothing else it does
// meanwhile reads what the workers write or writes what they read (measured,
// `--club-sharing`, "streaming verdicts").
// manager_list: MANAGER_MANAGER's listing (0x101b1620's list and cursor).
// transfers: the transfer manager's lists, their cursors and the person rows'
// status bytes.
struct SharedRecords {
    ReadersWriterLock manager_list;
    ReadersWriterLock transfers;
    std::atomic<unsigned> joined{0};
};

inline thread_local SharedRecords* active_records = nullptr;
inline thread_local unsigned active_slot = 0;  // ReadersWriterLock::slots or more: this thread always writes

class RecordScope {
public:
    explicit RecordScope(SharedRecords& records)
        : previous_(active_records), previous_slot_(active_slot) {
        active_records = &records;
        active_slot = records.joined.fetch_add(1, std::memory_order_relaxed);
    }
    ~RecordScope() { active_records = previous_; active_slot = previous_slot_; }
    RecordScope(const RecordScope&) = delete;
    RecordScope& operator=(const RecordScope&) = delete;
private:
    SharedRecords* previous_;
    unsigned previous_slot_;
};

// A worker's hold on one domain: shared from the start, exclusive once
// exclusive() is called (before the first write to the domain's records, and
// before the first read the write depends on). Off the workers it does nothing.
// Callees that find they must write ask for write_access(), which turns the
// thread's hold on that domain exclusive, or takes the domain alone for the
// callee's scope when the thread holds nothing on it.
class Access {
public:
    explicit Access(ReadersWriterLock SharedRecords::* domain) {
        if (!active_records) return;
        if ((outer_ = held(domain))) return;  // nested: the outer hold serves
        lock_ = &(active_records->*domain);
        assert(lock_ != &active_records->transfers || !held(&SharedRecords::manager_list));  // the lock order
        previous_ = innermost();
        innermost() = this;
        if (active_slot < ReadersWriterLock::slots) {
            lock_->lock_shared(active_slot);
            held_ = Held::shared;
        } else {
            lock_->lock();
            held_ = Held::exclusive;
        }
    }
    ~Access() {
        if (!lock_) return;
        if (held_ == Held::shared) lock_->unlock_shared(active_slot);
        else lock_->unlock();
        innermost() = previous_;
    }
    Access(const Access&) = delete;
    Access& operator=(const Access&) = delete;
    // The shared hold is given up before the writer flag is taken: whatever was
    // read before must be read again by the code that follows.
    void exclusive() {
        if (outer_) return outer_->exclusive();
        if (!lock_ || held_ == Held::exclusive || writes_unguarded.load(std::memory_order_relaxed)) return;
        lock_->unlock_shared(active_slot);
        lock_->lock();
        held_ = Held::exclusive;
    }
    bool is_exclusive() const { return outer_ ? outer_->is_exclusive() : held_ == Held::exclusive; }
    // The thread's hold on a domain, if any (its innermost one).
    static Access* held(ReadersWriterLock SharedRecords::* domain) {
        if (!active_records) return nullptr;
        for (auto* access = innermost(); access; access = access->previous_)
            if (access->lock_ == &(active_records->*domain)) return access;
        return nullptr;
    }
    // A test hook (list_search_checks' negative control): when set, exclusive() and write_access() do nothing.
    static inline std::atomic<bool> writes_unguarded{false};
private:
    enum class Held { none, shared, exclusive };
    static Access*& innermost() { static thread_local Access* access = nullptr; return access; }
    ReadersWriterLock* lock_ = nullptr;
    Access* previous_ = nullptr;
    Access* outer_ = nullptr;
    Held held_ = Held::none;
    friend class WriteAccess;
};

// What a callee holds while it writes a domain's records (see Access). It must be
// taken before the callee reads any of those records: turning a shared hold
// exclusive gives the hold up for a moment, so whatever was read before may have
// changed.
class WriteAccess {
public:
    explicit WriteAccess(ReadersWriterLock SharedRecords::* domain) {
        if (!active_records || Access::writes_unguarded.load(std::memory_order_relaxed)) return;
        if (auto* access = Access::held(domain)) access->exclusive();
        else {
            lock_ = &(active_records->*domain);
            assert(lock_ != &active_records->transfers || !Access::held(&SharedRecords::manager_list));  // the lock order
            lock_->lock();
        }
    }
    ~WriteAccess() { if (lock_) lock_->unlock(); }
    WriteAccess(const WriteAccess&) = delete;
    WriteAccess& operator=(const WriteAccess&) = delete;
private:
    ReadersWriterLock* lock_ = nullptr;
};

}
