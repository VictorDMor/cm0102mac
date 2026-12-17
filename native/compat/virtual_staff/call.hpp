#pragma once
#include "selection.hpp"
#include "compat/runtime/pool_call.hpp"
#include "compat/runtime/source_alert.hpp"
#include "utility_object_adapter.hpp"
#include "memory_primitives_adapter.hpp"
#include "tactics_adapter.hpp"
#include "virtual_staff_adapter.hpp"
#include "record_list_adapter.hpp"
#include "compat/record_list/layout.hpp"
#include "guest_frame_observation.hpp"
#include "compat/runtime/scoped_owner.hpp"

namespace cm::aot::virtual_staff {
namespace slot {
inline constexpr int texts = -0x4ab0, even_name = -0x4aac, odd_name = -0x4aa8;
inline constexpr int people = -0x7be4, players = -0x74d4, messages = -0x7ba8, running = -0x7bac;
inline constexpr int discipline = -0x7aa4, injuries = -0x7ba0, date = -0x7b80, national = -0x7a64;
inline constexpr int tactics = -0x7a6c, managers = -0x7bb0;
} // namespace slot
struct Manager {
    static constexpr Word reservations = 0x18, matches = 0x5c;
};
class Call final : public compat::PoolCall {
public:
    using PoolCall::PoolCall;

    bool can_draw_locally() const {
        const auto& s = cpu.s;
        return !needs_dispatch() && !native_scope_probe && !s.rng_observer && !s.rng_trace &&
               library_selected<0x1077b770, rng_core_entries>(s.rng_original, s.rng_original_resume,
                                                              s.rng_entry_original);
    }
    // A child may transfer back to its own return address. A list
    // constructor can run as a leaf before a dispatcher opens a scope.
    // Enter the selected owner with an explicit scope for those calls.
    template <auto Owner> void member(Word target, Word back, bool resume, bool observed) {
        if (needs_dispatch() || resume) return linked<Owner>(target, back, false);
        auto& s = cpu.s;
        if (observed || native_scope_probe || s.memory.observer || s.memory.read_trace || s.memory.date_observer) {
            cpu.link(back);
            s.pc = target;
            return compat::run_scoped_owner(s, back, Owner);
        }
        owned<Owner>(target, back);
    }
    void staff(Word target, Word back) {
        const auto& d = virtual_staff_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_virtual_staff>(target, back, d.resume == target, d.observer);
    }
    void list(Word target, Word back) {
        const auto& d = record_list_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_record_list>(target, back, d.resume == target, d.observer);
    }
    void lifetime(Word target, Word back) {
        const auto& d = utility_object_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_utility_object>(target, back, d.original_body == target, d.observer);
    }
    void rewind(Word manager, bool displacing = false) {
        const record_list::List records{manager + Manager::matches};
        cpu.set(0, cpu.u32(records.first()));
        if (displacing) cpu.set(29, 0);
        cpu.put32(records.current(), cpu.r(0));
    }
    void next(Word manager, Word back) {
        cpu.set(3, manager + Manager::matches);
        list(0x10738e00, back);
    }
    void bases(Word back) {
        cpu.set({{7, cpu.sp() + 0x3c}, {8, cpu.sp() + 0x38}});
        staff(0x10431e30, back);
    }
    void reload_bases(Word manager, Word at) {
        cpu.set(4, cpu.u32(at));
        cpu.set(3, manager);
        cpu.set(5, cpu.u32(cpu.sp() + 0x3c));
        cpu.set(6, cpu.u32(cpu.sp() + 0x38));
    }
    bool temporary(Word at, unsigned count = 31) {
        auto& c = cpu;
        c.set(5, c.u32(at));
        c.compare_logical(0, c.r(5), 0);
        if (!c.r(5)) return false;
        c.set(3, c.u32(c.r(5)));
        c.set(0, c.u32(c.r(count)));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(3)) >= std::int32_t(c.r(0));
    }
    void detach(Word team, Word at, Word first, unsigned object = 30) {
        auto& c = cpu;
        c.set(3, c.u32(c.r(object)));
        c.set({{4, team}, {6, 1}, {7, 1}});
        tactics(first);
        c.set(3, c.u32(c.r(object)));
        c.set(4, team);
        c.set(5, c.u32(at));
        c.set({{6, 0}, {7, 1}});
        tactics(first + 0x18);
    }
    void alert(compat::AlertSite site) { compat::source_alert(*this, cpu.r(31), cpu.r(30), site, {0x37, 0x49, 0x56}); }
    void clear(Word back) {
        auto& s = cpu.s;
        service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
            back, s.memory_primitives_original, s.memory_primitives_entry_original, s.memory_primitives_original_resume,
            s.memory_primitives_observer);
    }
    void tactics(Word back) { owned<try_modern_tactics>(0x103afb90, back); }
    void half(unsigned reg) {
        cpu.set(0, Word(std::int16_t(cpu.r(reg))));
        record(cpu.r(0));
    }
    void byte(unsigned reg) {
        cpu.set(0, Word(std::int8_t(cpu.r(reg))));
        record(cpu.r(0));
    }
};
} // namespace cm::aot::virtual_staff
