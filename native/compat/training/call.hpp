#pragma once
#include "records.hpp"
#include "training_manager_adapter.hpp"
#include "training_schedule_adapter.hpp"
#include "compat/runtime/pool_call.hpp"
#include "compat/runtime/source_alert.hpp"

namespace cm::aot::training {
using Alert = compat::AlertSite;
using compat::AlertText;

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

    // A returning assertion dialog still clears the game's running flag.
    // Each site owns its two path buffers in the caller's actual frame.
    void report(Word pool, Word message, Alert site, AlertText text = {0x37, 0x4c, 0x59}) {
        compat::source_alert(*this, pool, message, site, text);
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
