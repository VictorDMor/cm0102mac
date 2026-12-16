#pragma once
#include "call.hpp"
#include "engine/random/draw.hpp"
#include "stdlib_core_adapter.hpp"

namespace cm::aot::training::detail {

// The daily update inlines the same small draw nine times. Its bounds
// come from bytes or a load clamped to [0, 200]. Even abs(-128) in the
// widest formula gives 2 * (128 + 7) = 270. The 65535 arm and its nested
// correction call cannot run for a valid result of the integer abs service.
class DayDraw {
protected:
    Call& call;
    guest::Cpu& cpu;

    Word absolute(int value, Word back) {
        cpu.set(3, Word(value));
        call.owned<try_modern_stdlib_core>(0x10775540, back);
        return cpu.r(3);
    }

    template <unsigned Result> int roll(int limit, Word refill) {
        if (!limit) {
            cpu.set(Result, 0);
            return 0;
        }
        call.advance<30>(refill);
        cpu.set({{3, 0xffff0000}, {0, 0xffff0001}});
        cpu.compare(0, limit, -65535);
        cpu.set(3, cpu.u32(cpu.r(30)));
        cpu.compare(0, limit, 0);
        cpu.set(0, cpu.u32(cpu.r(27)));
        const auto sum = cpu.u16(cpu.r(3)) + cpu.r(0);
        const auto value = engine::random::bounded(sum, limit);
        cpu.set({{3, sum}, {0, limit < 0 ? 0u - Word(value) : Word(value)}, {Result, Word(value)}});
        return value;
    }

public:
    explicit DayDraw(Call& call) : call(call), cpu(call.cpu) {}
};
} // namespace cm::aot::training::detail
