#pragma once

#include "event_call.hpp"
#include "engine/match/mentions.hpp"

namespace cm::aot::match_event::native {
namespace detail {
class FirstPart {
    EventCall& call;
    guest::Cpu& c;
    const std::uint32_t buffer;
public:
    explicit FirstPart(EventCall& call) : call(call), c(call.cpu), buffer(c.sp() + 0x38) { c.set(3, buffer); }
    std::uint8_t read() {
        const auto ch = c.u8(c.r(4));
        c.set(6, ch);
        c.set(0, std::uint32_t(std::int8_t(ch)));
        call.record(c.r(0));
        if (ch) c.compare(0, std::int8_t(ch), '|');
        return ch;
    }
    void append(std::uint32_t pos, std::uint8_t ch) {
        c.set(0, std::uint32_t(std::int16_t(pos)));
        c.set(7, pos + 1);
        c.put8(buffer + c.r(0), ch);
        c.set(4, c.r(4) + 1);
    }
    void terminate(std::uint32_t pos) {
        c.set(4, buffer);
        c.set(0, std::uint32_t(std::int16_t(pos)));
        c.set(6, 0);
        c.set(3, c.r(5));
        c.put8(buffer + c.r(0), 0);
    }
};
} // namespace detail

inline void first_part_width(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x10206470, dependencies);
    auto& c = call.cpu;
    call.save<32>();
    c.set(7, 0);
    call.push(0x170);
    detail::FirstPart text(call);
    engine::match::commentary::first_part(text);
    call.external(0x1076d1e0, 0x102064c8);
    call.finish<32>(0x170, std::uint32_t(std::int16_t(c.r(3))));
}

inline void named_reference(State& state, SemanticDependencyDispatch* dependencies) {
    using enum engine::match::commentary::Mention;
    detail::EventCall call(state, 0x102064e0, dependencies);
    auto& c = call.cpu;
    call.save<26>();
    c.set(29, c.toc(-0x52c0));
    c.set(26, c.r(3));
    c.set(30, c.toc(-0x7ab4));
    c.set(27, c.r(4));
    c.set(31, c.toc(-0x52a0));
    c.set(28, c.r(5));
    call.push(0x120);
    call.external(0x10727880, 0x1020650c);
    const auto language = std::int8_t(c.r(3)), mode = std::int8_t(c.r(27));
    const auto first = std::int8_t(c.r(28));
    const auto mention = engine::match::commentary::wording(language, mode, first != 0);
    c.compare(0, language, 4);
    if (language == 4 && !mode) c.set(27, 1);
    c.set(0, std::uint32_t(std::int8_t(c.r(27))));
    call.record(c.r(0));
    if (std::int32_t(c.r(0)) > 0) c.compare(0, std::int32_t(c.r(0)), 3);
    if (mention == full || mention == short_name) {
        c.set(0, c.u32(c.r(26) + 0x40));
        c.set(4, c.sp() + 0x38);
        c.set(3, c.u32(c.r(30)));
        c.set(5, 200);
        c.set(0, c.r(0) * 0x2c);
        c.set(6, mention == full ? 5 : 1);
        c.set(3, c.r(3) + c.r(0));
        call.external(0x100cbf60, mention == full ? 0x1020655c : 0x10206590);
        c.set(3, c.r(29));
        c.set(4, c.r(31) + (mention == full ? 0x2f0 : 0x315));
        c.set(5, c.sp() + 0x38);
        call.external(0x10727890, mention == full ? 0x1020656c : 0x102065a0);
    } else {
        c.set(0, std::uint32_t(first));
        call.record(c.r(0));
        c.set(3, c.r(29));
        c.set(4, c.r(31) + (mention == first_label ? 0x42 : 0x4e));
        call.external(0x10727890, mention == first_label ? 0x102065b8 : 0x102065c8);
    }
    call.finish<26>(0x120, c.r(29));
}
} // namespace cm::aot::match_event::native
