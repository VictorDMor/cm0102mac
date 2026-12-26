#pragma once
#include "engine/match/attendance.hpp"
#include "engine/random/draw.hpp"
#include "match_attendance_adapter.hpp"
#include "native_fp.hpp"
#include "semantic_dependency_dispatch.hpp"

namespace cm::aot::match_attendance {
using Word = std::uint32_t;
using Int = std::int32_t;
namespace rules = cm::engine::match::attendance;
namespace random = cm::engine::random;
inline constexpr Word calculate_entry = entries[0], draw_entry = entries[1], travel_entry = entries[2];

struct Call {
    guest::Cpu c;
    SemanticDependencyDispatch* services;
    native_fp::Arithmetic arithmetic{c};

    Call(State& s, SemanticDependencyDispatch* port) : c(s), services(port) {}

    // The owner table honours partial builds, nested original selections and
    // probes. Isolated checks stop at the same link and supply the dependency.
    void invoke(Word target, Word back) {
        if (!services) return c.call_in_place(target, back);
        c.link(back);
        c.s.pc = target;
        services->call(c.s, target, back);
    }
    void finish(guest::Frame& frame, Word result) {
        c.set(3, result);
        frame.leave();
        c.finish();
    }
    void convert(unsigned slot, Word offset, double value) {
        c.put64(c.sp() + offset, arithmetic.fctiwz(slot, value));
    }
    void integer(Word offset, Word value) {
        c.put64(c.sp() + offset, 0x4330000000000000ULL | (value ^ 0x80000000u));
    }
    void compare(double a, double b) {
        c.set_cr(0, a < b ? 8 : a > b ? 4 : a == b ? 2 : 1);
    }
};
} // namespace cm::aot::match_attendance
