#pragma once
#include "compat/runtime/pool_call.hpp"
#include "match_eng_adapter.hpp"
#include "match_event_adapter.hpp"

namespace cm::aot::match_event::native::detail {
class EventCall : public compat::PoolCall {
public:
    using PoolCall::PoolCall;
    void event(std::uint32_t target, std::uint32_t back) { owned<try_modern_match_event>(target, back); }
    void engine(std::uint32_t target, std::uint32_t back) { owned<try_modern_match_eng>(target, back); }

    std::int32_t third(std::uint32_t back, bool read_phase = false) {
        auto& c = cpu;
        // Qualification reads the phase after stepping the cursor but before its store.
        advance<31>(back, false, [&] {
            if (read_phase) c.set(27, c.u8(c.sp() + 0x81));
        });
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
