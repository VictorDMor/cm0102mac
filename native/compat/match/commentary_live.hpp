#pragma once
#include "commentary_caption.hpp"
#include "commentary_sample.hpp"

namespace cm::aot::match_event::native {
namespace detail {

inline bool caption_enabled(EventCall& call) {
    auto& c = call.cpu;
    using namespace engine::match::events;
    const auto code = c.i16(c.r(24));
    const auto row = catalog_index(code);
    c.set({{0, std::uint32_t(row)}, {3, 0}, {4, std::uint32_t(row)}});
    call.record(c.r(4));
    c.put16(c.sp() + 0x206c, c.r(0));
    // The sign test precedes the store. The upper bound uses the live index.
    if (!(c.cr(0) & 8)) {
        constexpr auto count = past_last_code - first_code;
        c.compare(0, std::int32_t(c.r(4)), count);
        if (std::int32_t(c.r(4)) < count) c.set(3, 1);
    }
    c.compare(0, std::int32_t(c.r(3)), 0);
    if (c.r(3)) {
        c.set(3, EventLayout::offset(std::int32_t(c.r(4))));
        c.set(0, c.toc(-0x5298));
        c.set(3, c.r(0) + c.r(3));
        c.set(0, std::uint32_t(c.i8(c.r(3) + 1)));
    } else c.set(0, 1);
    c.compare(0, std::int32_t(c.r(0)), 0);
    return !c.r(0);
}

inline void present_line(EventCall& call) {
    auto& c = call.cpu;
    if (c.cr(0) & 2) return;
    c.compare_logical(0, c.r(27), 0);
    if (!c.r(27)) return;
    c.set(0, std::uint32_t(c.i16(c.sp() + 0x20fa)));
    c.compare(0, std::int32_t(c.r(0)), -1);
    if (c.r(0) == UINT32_MAX) return;
    CommentarySample sample(call);
    sample.prepare();
    if (caption_enabled(call) && !CommentaryCaption(call).render()) return;
    sample.finish();
}
} // namespace detail

inline void expand_live(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x102021e0, dependencies);
    auto& c = call.cpu;
    const auto back = c.lr();
    call.save<13>();
    c.set(24, c.r(4));
    call.record(c.r(24));
    c.set(13, c.toc(-0x7be8));
    c.set(22, c.toc(-0x52a0));
    c.set({{27, c.r(5)}, {23, c.r(3)}, {25, c.r(6)}, {26, c.r(10)}});
    call.push(0x20d0);
    c.set(14, c.u8(c.sp() + 0x210b));
    c.put16(c.sp() + 0x20fa, c.r(7));
    c.put32(c.sp() + 0x20fc, c.r(8));
    c.put8(c.sp() + 0x2103, c.r(9));
    try {
        detail::present_line(call);
    } catch (const detail::RedirectedToken& branch) {
        return call.resume(branch.target, back);
    }
    call.finish<13>(0x20d0, c.r(3));
}
} // namespace cm::aot::match_event::native
