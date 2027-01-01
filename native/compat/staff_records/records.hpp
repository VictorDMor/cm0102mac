#pragma once
#include "staff_records_adapter.hpp"
#include "compat/runtime/pool_call.hpp"
#include "compat/runtime/source_alert.hpp"
#include "file_llist_adapter.hpp"
#include "main_program_adapter.hpp"
#include "record_list_adapter.hpp"

namespace cm::aot::staff_records {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;
using Call = compat::PoolCall;

// Two linked files share the same pair of offsets per key. The second
// file uses smaller records. Current manager totals live in a third,
// in-memory array with sixteen extra places for human managers.
struct Records {
    Word address;
    static constexpr Word staff = 0, clubs = 4, totals = 8, staffIndex = 12, clubIndex = 16;
    static constexpr Word month = 20, year = 22, stride = 220, slots = 16;
    Word stream(bool club) const { return address + (club ? clubs : staff); }
    Word index(bool club) const { return address + (club ? clubIndex : staffIndex); }
};

struct Method : Call {
    using Call::Call;
    guest::Cpu& c = cpu;
    const Records records{c.r(3)};

    void alert(unsigned source, unsigned message, compat::AlertSite site) {
        compat::source_alert_from(*this, [&] { return c.r(source); }, [&] { return c.r(message); },
                                  site, {0x63, 0x75, 0x82});
    }
    void stop(unsigned flagRegister, bool clearResult) {
        c.set(flagRegister, c.toc(-0x7bac));
        c.set(0, 0);
        if (clearResult) c.set(3, 0);
        c.put8(c.r(flagRegister), 0);
    }
};
} // namespace cm::aot::staff_records
