#pragma once
#include "native_call.hpp"
#include "rng_core_adapter.hpp"

namespace cm::aot::compat {

class PoolCall : public NativeCall {
public:
    using NativeCall::NativeCall;

    // Four consecutive registers hold salt, base, end and cursor. A
    // correction can reuse the earlier cursor and compares after the store.
    template<unsigned Cursor> void advance(std::uint32_t back, bool reuse = false) {
        advance<Cursor>(back, reuse, [] {});
    }
    template<unsigned Cursor> void advance(std::uint32_t back, bool reuse, auto before_publish) {
        if (!reuse) cpu.set(3, cpu.u32(cpu.r(Cursor)));
        cpu.set(0, cpu.u32(cpu.r(Cursor - 1)));
        const auto next = cpu.r(3) + 2;
        cpu.set(3, next);
        before_publish();
        if (!reuse) cpu.compare_logical(0, next, cpu.r(0));
        cpu.put32(cpu.r(Cursor), next);
        if (reuse) cpu.compare_logical(0, next, cpu.r(0));
        if (next <= cpu.r(0)) return;
        cpu.put32(cpu.r(Cursor), cpu.r(Cursor - 2));
        auto& s = cpu.s;
        service<0x1077b770, try_modern_rng_core, rng_core_entries>(
            back, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
        cpu.set(0, cpu.r(3) & 0xffff);
        cpu.put32(cpu.r(Cursor - 3), cpu.r(0));
    }
};
} // namespace cm::aot::compat
