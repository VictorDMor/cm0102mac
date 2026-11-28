#pragma once
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

namespace cm::aot::shortlist_workers {
// A lock for sections of a few guest calls, a microsecond or so, that every
// worker takes for every entry it judges. A std::mutex parks a waiter in the
// kernel and wakes it with another call; in a New Game's shortlist scans that
// took most of the workers' judging time, far more than the sections. A
// waiter here spins briefly, then yields its core, then naps, so a holder
// that lost its core (a loaded machine, a sleeping display) gets it back.
class SpinLock {
public:
    void lock() noexcept {
        for (unsigned waits = 0; held_.exchange(true, std::memory_order_acquire);) {
            while (held_.load(std::memory_order_relaxed)) {
                if (++waits < 256) {
#if defined(__aarch64__)
                    __builtin_arm_isb(15);
#else
                    std::this_thread::yield();
#endif
                } else if (waits < 512) std::this_thread::yield();
                else std::this_thread::sleep_for(std::chrono::microseconds(50));
            }
        }
    }
    void unlock() noexcept { held_.store(false, std::memory_order_release); }
private:
    std::atomic<bool> held_{false};
};

// One batch owns the locks. Workers share the guest records, and the game
// thread waits for the batch before walking or mutating those records itself.
struct SharedRecords {
    SpinLock manager_list;
    SpinLock transfers;
};

inline thread_local SharedRecords* active_records = nullptr;

class RecordScope {
public:
    explicit RecordScope(SharedRecords& records) : previous_(active_records) { active_records = &records; }
    ~RecordScope() { active_records = previous_; }
    RecordScope(const RecordScope&) = delete;
    RecordScope& operator=(const RecordScope&) = delete;
private:
    SharedRecords* previous_;
};

inline std::unique_lock<SpinLock> lock(SpinLock SharedRecords::* domain) {
    if (active_records) return std::unique_lock(active_records->*domain);
    return {};
}
}
