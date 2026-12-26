#pragma once
#include "layout.hpp"
#include "allocator_adapter.hpp"
#include "compat/runtime/source_alert.hpp"
#include "compat/runtime/pool_call.hpp"
#include "comp_util_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "guest_fpu.hpp"
#include "fixture_filter_adapter.hpp"
#include "main_program_adapter.hpp"
#include "qsort4x_adapter.hpp"

namespace cm::aot::officials_manager {
class Call final : public compat::PoolCall {
public:
    using PoolCall::PoolCall;

    bool present(Word pointer) {
        cpu.compare_logical(0, pointer, 0);
        return pointer != 0;
    }

    bool active(Word competition, Word back) {
        if (!competition) return false;
        cpu.set(4, cpu.toc(slot::leagues));
        cpu.set(3, cpu.u32(competition));
        cpu.set(4, cpu.u32(cpu.r(4)));
        cpu.set(0, cpu.r(3) * 4);
        cpu.set(4, cpu.u32(cpu.r(4) + cpu.r(0)));
        if (!present(cpu.r(4))) return false;
        const auto kind = cpu.i8(cpu.r(4) + 66);
        cpu.set(0, kind);
        cpu.compare(0, kind, 4);
        if (kind != 4) cpu.compare(0, kind, 2);
        if (!rules::eligible_kind(kind)) return false;
        owned<try_modern_comp_util>(0x104646d0, back);
        cpu.set(0, std::int8_t(cpu.r(3)));
        record(cpu.r(0));
        return cpu.r(0) != 0;
    }
    void refill(Word back, Word salt) {
        auto& s = cpu.s;
        service<0x1077b770, try_modern_rng_core, rng_core_entries>(
            back, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
        cpu.set(0, cpu.r(3) & 0xffff);
        cpu.put32(salt, cpu.r(0));
    }
    void counter(Word value) { cpu.s.wr<4>(guest::reg::ctr, value); }

    template <Word Entry> void heap(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
    }
    void release(Word back) {
        auto& s = cpu.s;
        service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }

    bool friendly(Word back) {
        const auto& d = fixture_filter_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_fixture_filter>(0x10494d20, back, d.resume == 0x10494d20, d.observer);
        cpu.set(0, std::int8_t(cpu.r(3)));
        record(cpu.r(0));
        return cpu.r(0) != 0;
    }
    void sort(Word back) { owned<try_modern_qsort4x>(0x10768300, back); }

    void invoke(Word target, Word back) {
        const auto& d = officials_manager_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_officials_manager>(target, back, d.resume == target, d.observer);
    }
    // The source and the output register are read again after each
    // localization or formatting call.
    template <unsigned Pool, unsigned Message> void alert(compat::AlertSite site) {
        compat::source_alert_from(*this, [&] { return cpu.r(Pool); }, [&] { return cpu.r(Message); },
                                  site, {0x3f, 0x55, 0x62});
    }
    template <unsigned Pool, unsigned Message> void fatal(compat::AlertSite site) {
        alert<Pool, Message>(site);
        cpu.set(4, cpu.toc(slot::running));
        cpu.set({{0, 0}, {3, ~Word{}}});
        cpu.put8(cpu.r(4), 0);
        owned<try_modern_main_program>(0x1076f7d0, site.split_return + 0x44);
    }
};
} // namespace cm::aot::officials_manager
