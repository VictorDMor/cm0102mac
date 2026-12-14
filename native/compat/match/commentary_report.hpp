#pragma once
#include "commentary_tokens.hpp"

namespace cm::aot::match_event::native {
namespace detail {

// Reports clamp an excessive variant in the packet itself. A negative
// variant and a row outside the usual range still use signed addressing.
inline bool report_line(EventCall& call) {
    auto& c = call.cpu;
    if (c.cr(0) & 2) return false;
    c.compare_logical(0, c.r(26), 0);
    if (!c.r(26)) return false;
    const auto code = c.i16(c.r(27));
    const auto row = engine::match::events::catalog_index(code);
    c.set({{0, std::uint32_t(row)}, {3, EventLayout::offset(row)}});
    c.set(5, c.r(4) + c.r(3));
    c.set(0, c.u32(c.r(5) + 8));
    c.set(5, c.r(5) + 8);
    c.compare_logical(0, c.r(0), 0);
    if (!c.r(0)) return false;
    c.set(3, c.r(4) + c.r(3));
    c.set(0, std::uint32_t(c.i16(c.r(27) + 2)));
    const int last = c.i16(c.r(3) + 12) - 1;
    c.set(3, std::uint32_t(last));
    c.compare(0, std::int32_t(c.r(0)), last);
    if (std::int32_t(c.r(0)) > last) c.put16(c.r(27) + 2, c.r(3));
    c.set(0, std::uint32_t(c.i16(c.r(27) + 2)));
    c.set(3, c.u32(c.r(5)));
    c.set(0, EventLayout::line(std::int32_t(c.r(0))));
    c.set(3, c.r(3) + c.r(0));
    c.set(3, c.u32(c.r(3) + 0x108));
    c.compare_logical(0, c.r(3), 0);
    if (!c.r(3)) return false;
    c.set(0, std::uint32_t(std::int16_t(c.r(7))));
    call.record(c.r(0));
    c.set(31, c.r(3));
    return true;
}
} // namespace detail

inline void expand_report(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x10203800, dependencies);
    auto& c = call.cpu;
    const auto back = c.lr();
    call.save<13>();
    c.set(27, c.r(4));
    call.record(c.r(27));
    c.set(28, c.toc(-0x52ac));
    c.set(23, c.toc(-0x7bbc));
    c.set(26, c.r(5));
    c.set(15, c.toc(-0x7be8));
    c.set(24, c.r(6));
    c.set(13, c.toc(-0x7bac));
    c.set(14, c.toc(-0x7ba8));
    c.set(25, c.toc(-0x52a0));
    c.set(4, c.toc(-0x5298));
    call.push(0x18f0);
    detail::CommentaryTokens<false> text(call);
    if (!detail::report_line(call) || !engine::match::commentary::select_part(text))
        return call.finish<13>(0x18f0, 0);
    try {
        engine::match::commentary::expand(text);
    } catch (const detail::RedirectedToken& branch) {
        return call.resume(branch.target, back);
    }
    call.finish<13>(0x18f0, c.r(3));
}
} // namespace cm::aot::match_event::native
