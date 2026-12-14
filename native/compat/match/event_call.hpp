#pragma once
#include "compat/runtime/library_owner.hpp"
#include "guest_abi.hpp"
#include "match_eng_adapter.hpp"
#include "match_event_adapter.hpp"
#include "match_turbo.hpp"
#include "routine_check.hpp"
#include <algorithm>

namespace cm::aot::match_event::native::detail {

// These calls save the registers before reading their TOC cells, then
// publish the link and stack pointer. The ordinary Frame saves the link
// at a different point. Keep partial saves and restores visible on faults.
class EventCall {
    GuestNativeScope scope;
    SemanticDependencyDispatch* dependencies;

    template<unsigned First, bool Restore> void transfer() {
        const auto address = cpu.sp() - 4 * (32 - First);
        if (GuestRegisterFrame::try_transfer<First, Restore>(cpu.s, address)) return;
        constexpr unsigned effective_address = 2432;
        cpu.s.wr<4>(effective_address, address);
        for (unsigned n = First; n < 32; ++n) {
            const auto at = std::uint32_t(cpu.s.r<4>(effective_address));
            if constexpr (Restore) cpu.set(n, cpu.u32(at));
            else cpu.put32(at, cpu.r(n));
            cpu.s.wr<4>(effective_address, cpu.s.r<4>(effective_address) + 4);
        }
    }

public:
    guest::Cpu cpu;
    EventCall(State& s, std::uint32_t entry, SemanticDependencyDispatch* dependencies)
        : scope(s, entry), dependencies(dependencies), cpu(s) {}

    template<unsigned First> void save() {
        cpu.set(0, cpu.lr());
        if constexpr (First < 32) transfer<First, false>();
    }
    void save_link() { cpu.put32(cpu.sp() + 8, cpu.r(0)); }
    void allocate_frame(std::uint32_t bytes) {
        const auto caller = cpu.sp();
        cpu.put32(caller - bytes, caller);
        cpu.set(1, caller - bytes);
        scope.frame(cpu.sp());
    }
    void push(std::uint32_t bytes, unsigned signed_byte_register = 0) {
        save_link();
        if (signed_byte_register) {
            cpu.set(0, std::uint32_t(std::int8_t(cpu.r(signed_byte_register))));
            record(cpu.r(0));
        }
        allocate_frame(bytes);
    }
    template<unsigned First> void finish(std::uint32_t bytes, std::uint32_t result) {
        cpu.set(3, result);
        cpu.set(0, cpu.u32(cpu.sp() + bytes + 8));
        cpu.set(1, cpu.sp() + bytes);
        cpu.set_lr(cpu.r(0));
        if constexpr (First < 32) transfer<First, true>();
        cpu.finish();
    }
    void external(std::uint32_t target, std::uint32_t back) {
        if (!dependencies) return cpu.call_in_place(target, back);
        cpu.link(back);
        cpu.s.pc = target;
        dependencies->call(cpu.s, target, back);
    }
    // A writable jump table can send control to a generated continuation.
    // Preserve the existing LR and frame, even with a dependency port.
    void resume(std::uint32_t target, std::uint32_t stop) {
        cpu.s.pc = target;
        if (dependencies) return dependencies->resume(cpu.s, target, stop);
        run_until(cpu.s, stop);
    }

    // A normal call to another C++ owner skips page dispatch. Probes and
    // original selectors retain the guest call boundary, including nested
    // calls at the same return address. A changed LR must still be followed.
    template<auto Owner> void owned(std::uint32_t target, std::uint32_t back) {
        if (dependencies || dispatch_probe || routine_checker || match_pc_profile_enabled()) [[unlikely]]
            return external(target, back);
        const auto stack = cpu.sp();
        cpu.link(back);
        cpu.s.pc = target;
        if (!Owner(cpu.s, target) || cpu.s.pc != back) run_until(cpu.s, back);
        if (cpu.sp() != stack) throw std::logic_error("Event call returned on a different stack: " + hex_address(target));
    }
    // Library hooks count a declined call. A forced or resumed original
    // must reach its page once, with the same observer and return context.
    template<std::uint32_t Entry, auto Owner, const auto& Entries>
    void service(std::uint32_t back, bool original, const auto& overrides, std::uint32_t resume,
                 const auto* observer) {
        if (observer || !library_selected<Entry, Entries>(original, resume, overrides)) [[unlikely]]
            return external(Entry, back);
        owned<Owner>(Entry, back);
    }
    void event(std::uint32_t target, std::uint32_t back) { owned<try_modern_match_event>(target, back); }
    void engine(std::uint32_t target, std::uint32_t back) { owned<try_modern_match_eng>(target, back); }

    static std::uint32_t high(std::uint32_t a, std::uint32_t b) {
        return std::uint32_t((std::int64_t(std::int32_t(a)) * std::int32_t(b)) >> 32);
    }
    void carry(std::uint32_t value, unsigned shift) {
        cpu.s.wr<1>(guest::reg::xer_ca, std::int32_t(value) < 0 && (value & ((1u << shift) - 1)));
    }

    // Record-form operations keep the unused high nibble.
    void record(std::uint32_t value) {
        const auto upper = cpu.cr(0) & 0xf0;
        cpu.compare(0, std::int32_t(value), 0);
        cpu.set_cr(0, cpu.cr(0) | upper);
    }
    // The event pipeline holds its four pool addresses in adjacent saved
    // registers. The first qualification sample also reads the phase before
    // publishing the new cursor. A correction can reuse the earlier cursor.
    template<unsigned Cursor> void advance(std::uint32_t back, bool reuse = false, bool read_phase = false) {
        if (!reuse) cpu.set(3, cpu.u32(cpu.r(Cursor)));
        cpu.set(0, cpu.u32(cpu.r(Cursor - 1)));
        const auto next = cpu.r(3) + 2;
        cpu.set(3, next);
        if (read_phase) cpu.set(27, cpu.u8(cpu.sp() + 0x81));
        if (!reuse) cpu.compare_logical(0, next, cpu.r(0));
        cpu.put32(cpu.r(Cursor), next);
        if (reuse) cpu.compare_logical(0, next, cpu.r(0));
        if (next <= cpu.r(0)) return;
        cpu.put32(cpu.r(Cursor), cpu.r(Cursor - 2));
        external(0x1077b770, back);
        cpu.set(0, cpu.r(3) & 0xffff);
        cpu.put32(cpu.r(Cursor - 3), cpu.r(0));
    }
    std::int32_t third(std::uint32_t back, bool read_phase = false) {
        advance<31>(back, false, read_phase);
        auto& c = cpu;
        c.set(5, c.u32(c.r(31)));
        c.set(3, 0x55550000);
        c.set(4, c.u32(c.r(28)));
        c.set(0, 0x55555556);
        const auto sum = c.u16(c.r(5)) + c.r(4);
        c.set(4, sum);
        // The high word remains in r3 if the subsequent packet read faults.
        c.set(3, std::uint32_t((std::int64_t(std::int32_t(sum)) * 0x55555556) >> 32));
        const auto remainder = std::int32_t(sum) % 3;
        c.set(0, std::uint32_t(remainder));
        record(c.r(0));
        return remainder;
    }
};
} // namespace cm::aot::match_event::native::detail
