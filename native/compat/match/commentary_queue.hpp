#pragma once
#include "event_call.hpp"
#include "event_layout.hpp"
#include "engine/match/commentary.hpp"
#include "match_speed.hpp"
#include <cstring>

namespace cm::aot::match_event::native {
namespace detail {
// The original interleaves stores to three arrays. Batch them only after
// proving that every store can complete without a callback, and publish
// the last group of channel pointers for the following sound service.
inline void reset_channels(guest::Cpu& c, std::uint32_t queue) {
    using Layout = EventLayout;
    constexpr auto count = engine::match::commentary::sound_channels;
    static_assert(count == 16 && Layout::handle(count) == Layout::sound(0));
    auto& memory = c.s.memory;
    auto* channels = GuestRegisterFrame::writable_span(memory, queue + Layout::handle(0), 2 * count);
    auto* starts = GuestRegisterFrame::writable_span(memory, queue + Layout::started(0), 4 * count);
    if (channels && starts) {
        std::memset(channels, 0xff, 2 * count);
        std::memset(starts, 0, 4 * count);
        c.set({{0, 15}, {3, count}, {4, queue + 14}, {5, queue + 13}, {6, queue + 12}, {7, queue + 11},
               {8, queue + 15}, {9, 0}, {10, UINT32_MAX}, {11, 4 * count}, {12, queue + Layout::started(8)}});
        c.compare(0, count, count);
        return;
    }
    c.set(3, 0);
    c.set(11, 0);
    for (unsigned first = 0; first < count; first += 8) {
        const auto base = queue + first;
        const auto times = queue + Layout::started(first);
        c.set({{0, first}, {12, Layout::started(first)}, {5, base}, {10, UINT32_MAX}});
        c.compare(0, first, count);
        c.put8(queue + Layout::handle(first), 0xff);
        c.set({{0, first + 1}, {4, first + 1}, {12, times}});
        c.put8(queue + Layout::sound(first), 0xff);
        c.set({{9, 0}, {5, base + 1}, {0, first + 2}});
        c.put32(times, 0);
        c.set({{8, first + 2}, {4, first + 3}, {0, first + 4}});
        c.put8(queue + Layout::handle(first + 1), 0xff);
        c.set({{7, first + 3}, {6, first + 4}, {4, first + 6}});
        c.put8(queue + Layout::sound(first + 1), 0xff);
        c.set({{0, first + 5}, {5, first + 5}});
        c.put32(times + 4, 0);
        c.set({{0, first + 7}, {8, base + 2}, {7, base + 3}});
        c.put8(queue + Layout::handle(first + 2), 0xff);
        c.set({{6, base + 4}, {5, base + 5}, {4, base + 6}});
        c.put8(queue + Layout::sound(first + 2), 0xff);
        c.set({{8, base + 7}, {11, 4 * (first + 8)}});
        c.put32(times + 8, 0);
        c.set(3, first + 8);
        for (unsigned i = first + 3; i < first + 8; ++i) {
            c.put8(queue + Layout::handle(i), 0xff);
            c.put8(queue + Layout::sound(i), 0xff);
            c.put32(queue + Layout::started(i), 0);
        }
    }
    c.compare(0, count, count);
}

inline void reset_queue(guest::Cpu& c, std::uint32_t queue, std::uint32_t fallback) {
    c.put16(queue + 6, 0);
    c.put16(queue + 8, 0);
    c.put16(queue + 10, 0xffff);
    c.put16(queue + 12, 0);
    c.put16(queue + 14, 0);
    c.put8(queue + 5, 0);
    c.put8(queue + 2, 0);
    c.put8(queue, 1);
    c.put32(queue + 0x4028, UINT32_MAX);
    c.put8(queue + EventLayout::speed, native_match_speed_enabled() ? native_match_speed() : c.r(5));
    c.put8(queue + 1, 0xff);
    c.put8(queue + 3, 0);
    c.put32(queue + EventLayout::duration, 0);
    c.put8(queue + 4, 0);
    // Both text pointers borrow the same empty string. The rest of the
    // sound name, padding and unused packets keep their previous bytes.
    c.put16(fallback, 1);
    c.put16(fallback + 2, 700);
    c.put8(fallback + 4, 0);
    c.put32(fallback + 0x104, c.r(31));
    c.put32(fallback + 0x108, c.r(31));
}
} // namespace detail

inline void construct_queue(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x101fef60, dependencies);
    auto& c = call.cpu;
    const auto queue = c.r(3);
    call.save<32>();
    c.put32(c.sp() - 4, c.r(31));
    c.set({{8, 0}, {7, UINT32_MAX}});
    c.put32(c.sp() - 8, c.r(30));
    c.set({{6, 1}, {5, 125}});
    c.set(9, c.toc(-0x529c));
    c.put32(c.sp() - 12, c.r(29));
    c.set(29, c.r(4));
    c.set(31, c.toc(-0x52a0));
    c.put32(c.sp() - 16, c.r(28));
    c.set(28, queue);
    c.set(30, c.toc(-0x7bb0));
    call.save_link();
    c.set(0, 700);
    call.allocate_frame(0x50);
    detail::reset_queue(c, queue, c.r(9));
    call.event(0x10204d70, 0x101feff4);
    detail::reset_channels(c, queue);
    c.set(0, std::uint32_t(std::int8_t(c.r(29))));
    call.record(c.r(0));
    if (c.r(0)) {
        c.set(29, std::uint32_t(c.i16(c.r(30) + 0x2c58)));
        c.set({{3, c.r(31) + 1}, {4, c.r(31) + 12}});
        call.external(0x10746280, 0x101ff0f8);
        const auto slot = detail::EventLayout::sound(c.r(29));
        c.set({{6, c.r(3)}, {3, c.r(30)}, {5, 2}, {4, queue + slot}, {7, 1}});
        call.external(0x10742740, 0x101ff114);
    }
    c.set(3, queue);
    c.set(0, c.u32(c.sp() + 0x58));
    c.set(1, c.sp() + 0x50);
    c.set_lr(c.r(0));
    for (unsigned i = 1; i <= 4; ++i) c.set(32 - i, c.u32(c.sp() - i * 4));
    c.finish();
}
} // namespace cm::aot::match_event::native
