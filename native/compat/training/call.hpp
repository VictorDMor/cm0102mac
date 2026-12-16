#pragma once
#include "records.hpp"
#include "training_manager_adapter.hpp"
#include "training_schedule_adapter.hpp"
#include "compat/runtime/pool_call.hpp"
#include "assertion_adapter.hpp"
#include "formatted_output_adapter.hpp"
#include "graph_carbon_adapter.hpp"

namespace cm::aot::training {

struct Alert {
    Word line, name, extension, split_return;
};
struct AlertText {
    Word source, format, title;
};

class Call final : public compat::PoolCall {
public:
    using PoolCall::PoolCall;
    void manager(Word target, Word back) { owned<try_modern_training_manager>(target, back); }
    void schedule(Word target, Word back) { owned<try_modern_training_schedule>(target, back); }
    void stop() {
        cpu.set(3, cpu.toc(slot::running));
        cpu.set(0, 0);
        cpu.put8(cpu.r(3), 0);
    }

    // These routines save individual registers around TOC loads. Unlike
    // stmw/lmw, they move from high to low and leave the transfer cursor alone.
    void spill(unsigned n) { cpu.put32(cpu.sp() - 4 * (32 - n), cpu.r(n)); }
    template <unsigned First> void restore(Word frame, Word result) {
        cpu.set(3, result);
        cpu.set(0, cpu.u32(cpu.sp() + frame + 8));
        cpu.set(1, cpu.sp() + frame);
        cpu.set_lr(cpu.r(0));
        for (unsigned n = 32; n-- > First;) cpu.set(n, cpu.u32(cpu.sp() - 4 * (32 - n)));
        cpu.finish();
    }

    // A returning assertion dialog still clears the game's running flag.
    // Each site owns its two path buffers in the caller's actual frame.
    void report(Word pool, Word message, Alert site, AlertText text = {0x37, 0x4c, 0x59}) {
        auto& c = cpu;
        auto& s = c.s;
        c.set({{3, pool + text.source}, {4, 0}, {5, 0}, {6, c.sp() + site.name}, {7, c.sp() + site.extension}});
        owned<try_modern_assertion>(0x10739890, site.split_return);
        owned<try_modern_graph_carbon>(0x10768810, site.split_return + 4);
        c.set({{5, c.r(3)},
               {3, message},
               {4, pool + text.format},
               {6, c.sp() + site.name},
               {7, c.sp() + site.extension},
               {8, site.line}});
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            site.split_return + 0x20, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
        c.set({{4, message}, {3, pool + text.title}, {5, 0}});
        owned<try_modern_graph_carbon>(0x10769b60, site.split_return + 0x30);
    }

    // Record-form subtraction updates only the low nibble. A following
    // signed comparison is skipped for a negative result.
    bool valid(rules::ManagerSlot owner) {
        record(owner.index);
        if (std::int32_t(owner.index) >= 0) cpu.compare(0, std::int32_t(owner.index), rules::manager_count);
        return owner.valid();
    }

    void check_choice(std::int8_t choice) {
        cpu.set(0, Word(choice));
        record(Word(choice));
        if (choice >= 0) cpu.compare(0, choice, rules::personal_schedules);
    }
};

} // namespace cm::aot::training
