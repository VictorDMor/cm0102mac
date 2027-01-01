#pragma once
#include "compat/runtime/library_owner.hpp"
#include "guest_abi.hpp"
#include "scoped_owner.hpp"
#include "guest_frame_observation.hpp"
#include "semantic_dependency_dispatch.hpp"
#include "match_turbo.hpp"
#include "routine_check.hpp"

namespace cm::aot::compat {

// These calls save the registers before reading their TOC cells, then
// publish the link and stack pointer. The ordinary Frame saves the link
// at a different point. Keep partial saves and restores visible on faults.
class NativeCall {
    GuestNativeScope scope;
    SemanticDependencyDispatch* dependencies;

protected:
    // Leaf routines can save a register range without moving LR to r0.
    template<unsigned First, bool Restore> void transfer(std::uint32_t reserved = 0) {
        const auto address = cpu.sp() - reserved - 4 * (32 - First);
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

    bool needs_dispatch() const {
        return dependencies || dispatch_probe || routine_checker || match_pc_profile_enabled();
    }

    template<auto Owner> void linked(std::uint32_t target, std::uint32_t back, bool direct) {
        cpu.link(back);
        cpu.s.pc = target;
        if (dependencies) return dependencies->call(cpu.s, target, back);
        if (!direct || !Owner(cpu.s, target) || cpu.s.pc != back) run_until(cpu.s, back);
    }

public:
    guest::Cpu cpu;
    NativeCall(State& s, std::uint32_t entry, SemanticDependencyDispatch* dependencies)
        : scope(s, entry), dependencies(dependencies), cpu(s) {}

    template<unsigned First> void save() {
        cpu.set(0, cpu.lr());
        if constexpr (First < 32) transfer<First, false>();
    }
    // Individual saves run from high registers to low. Unlike stmw/lmw
    // they leave the transfer cursor untouched. An owner with per-instruction
    // stops can retain each checkpoint, even in the middle of a restore.
    void spill(unsigned reg) { cpu.put32(cpu.sp() - 4 * (32 - reg), cpu.r(reg)); }
    template<unsigned First> void restore_frame(std::uint32_t bytes, auto checkpoint) {
        checkpoint();
        cpu.set(0, cpu.u32(cpu.sp() + bytes + 8));
        checkpoint();
        cpu.set(1, cpu.sp() + bytes);
        checkpoint();
        cpu.set_lr(cpu.r(0));
        for (unsigned n = 32; n-- > First;) {
            checkpoint();
            cpu.set(n, cpu.u32(cpu.sp() - 4 * (32 - n)));
        }
        checkpoint();
        cpu.finish();
    }
    template<unsigned First> void restore(std::uint32_t bytes) {
        restore_frame<First>(bytes, [] {});
    }
    template<unsigned First> void restore(std::uint32_t bytes, std::uint32_t result) {
        cpu.set(3, result);
        restore<First>(bytes);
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
        if (needs_dispatch()) [[unlikely]] return external(target, back);
        const auto stack = cpu.sp();
        linked<Owner>(target, back, true);
        if (cpu.sp() != stack) throw std::logic_error("Native call returned on a different stack: " + hex_address(target));
    }
    // A child may transfer back to its own return address. A list
    // constructor can run as a leaf before a dispatcher opens a scope.
    // Enter the selected owner with an explicit scope for those calls.
    template <auto Owner> void member(std::uint32_t target, std::uint32_t back, bool resume, bool observed) {
        if (needs_dispatch() || resume) return linked<Owner>(target, back, false);
        auto& s = cpu.s;
        if (observed || native_scope_probe || s.memory.observer || s.memory.read_trace || s.memory.date_observer) {
            cpu.link(back);
            s.pc = target;
            return compat::run_scoped_owner(s, back, Owner);
        }
        owned<Owner>(target, back);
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
};
} // namespace cm::aot::compat
