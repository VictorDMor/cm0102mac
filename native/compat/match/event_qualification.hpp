#pragma once
#include "event_call.hpp"
#include "engine/match/qualification.hpp"

namespace cm::aot::match_event::native {
namespace detail {
class Qualification {
    EventCall& call;
    guest::Cpu& c;

    bool sample(bool first) {
        return call.third(first ? 0x101ff224 : 0x101ff4bc, first) == 0;
    }

public:
    explicit Qualification(EventCall& call) : call(call), c(call.cpu) {}
    bool selected() { return sample(true); }
    bool selected_again() { return sample(false); }
    std::uint8_t stage() {
        const auto value = c.u8(c.sp() + 0x80);
        c.set(3, value);
        return value;
    }
    std::int8_t mode(bool stage_enabled) {
        c.set(26, stage_enabled);
        const auto value = std::int8_t(c.r(25));
        c.set(0, std::uint32_t(value));
        c.compare(0, value, value);
        return value;
    }
    std::int16_t for_mode() {
        // A successful substitution leaves the equal comparison visible.
        const auto code = c.i16(c.r(24));
        c.compare(0, code, code);
        return code;
    }
    std::int16_t for_stage() {
        c.set(0, c.r(26));
        call.record(c.r(0));
        return for_mode();
    }
    std::uint8_t phase() {
        const auto value = std::uint8_t(c.r(27));
        const auto relative = std::uint8_t(value - 3);
        if (relative <= 1) {
            c.set(0, relative);
            c.compare_logical(0, relative, 1);
        } else {
            c.set(0, std::uint32_t(std::int8_t(value)));
            c.compare(0, std::int8_t(value), 5);
        }
        return value;
    }
    std::int16_t for_phase() {
        const auto code = c.i16(c.r(24));
        c.set(0, std::uint32_t(code));
        c.compare(0, code, 0x1f4b);
        return code;
    }
    std::int16_t original() const { return c.i16(c.r(24)); }
};
}

inline void qualify_event(State& state, SemanticDependencyDispatch* dependencies = nullptr) {
    detail::EventCall call(state, 0x101ff1d0, dependencies);
    auto& c = call.cpu;
    call.save<24>();
    c.set(31, c.toc(-0x7b84));
    c.set(24, c.r(4));
    c.set(30, c.toc(-0x7b88));
    c.set(25, c.r(6));
    c.set(28, c.toc(-0x7b90));
    c.set(26, 0);
    c.set(29, c.toc(-0x7b8c));
    call.push(0x60);
    c.put32(c.sp() + 0x80, c.r(5));
    detail::Qualification event(call);
    call.finish<24>(0x60, std::uint32_t(engine::match::events::qualify(event)));
}
} // namespace cm::aot::match_event::native
