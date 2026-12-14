#pragma once

#include "event_call.hpp"
#include "event_layout.hpp"
#include "engine/match/commentary.hpp"
#include "engine/match/emission.hpp"
#include "match_presentation.hpp"

namespace cm::aot::match_event::native {
namespace detail {
namespace commentary = cm::engine::match::commentary;

class SoundChannels {
    EventCall& call;
    guest::Cpu& c;
    const std::uint32_t queue, mask, now;

public:
    explicit SoundChannels(EventCall& call)
        : call(call), c(call.cpu), queue(c.r(26)), mask(c.r(27)), now(c.r(3)) {
        c.set(31, now);
    }

    bool enabled(unsigned index) {
        c.set(28, index);
        c.set(29, 4 * index);
        c.set(0, index);
        c.compare(0, index, commentary::sound_channels);
        c.set(5, index);
        c.set(0, std::uint32_t(c.i8(mask + index)));
        call.record(c.r(0));
        return c.r(0) != 0;
    }

    bool elapsed(unsigned index) {
        const auto at = EventLayout::started(index);
        c.set(3, at);
        const auto stored = c.u32(queue + EventLayout::duration);
        c.set(0, stored);
        const auto duration = commentary_presentation_duration(c.s, queue, stored);
        c.set(0, duration);
        const auto start = c.u32(queue + at);
        c.set(4, start);
        c.set(0, start + duration);
        c.compare_logical(0, now, now > start + duration ? start + duration : start);
        return commentary::outside_wait(now, start, duration);
    }

    std::int8_t handle(unsigned index, bool elapsed) {
        c.set(3, elapsed);
        c.set(25, EventLayout::handle(index));
        c.set(0, 0u - std::uint32_t(elapsed));
        c.set(4, c.u8(queue + c.r(25)));
        const auto handle = std::int8_t(c.r(4));
        c.set(0, std::uint32_t(handle));
        c.compare(0, handle, handle == -1 ? -1 : -2);
        c.set(24, elapsed);
        return handle;
    }

    bool playing() {
        c.set(3, c.r(30));
        call.external(0x10742b00, 0x10203798);
        c.set(0, std::uint32_t(std::int8_t(c.r(3))));
        call.record(c.r(0));
        return c.r(0) != 0;
    }

    void release() {
        c.set(4, c.u8(queue + c.r(25)));
        c.set(3, c.r(30));
        call.external(0x10742b80, 0x102037b4);
        c.set(0, 0xffffffff);
        c.put8(queue + c.r(25), 0xff);
    }
};
} // namespace detail

inline void commentary_ready(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x102036f0, dependencies);
    auto& c = call.cpu;
    call.save<24>();
    c.set(30, c.toc(-0x7bb0));
    c.set(26, c.r(3));
    c.set(27, c.r(4));
    call.push(0x60);
    call.external(0x10746a30, 0x10203710);
    detail::SoundChannels sound(call);
    const bool ready = detail::commentary::ready(sound);
    if (ready) c.compare(0, detail::commentary::sound_channels, detail::commentary::sound_channels);
    else call.record(0);
    call.finish<24>(0x60, ready);
}

inline void event_type(State& state) {
    GuestNativeScope scope(state, 0x101ff180);
    guest::Cpu c(state);
    namespace events = cm::engine::match::events;
    const auto index = events::catalog_index(std::int16_t(c.r(4)));
    const bool known = events::known_index(index);
    c.set(3, std::uint32_t(index));
    c.set(0, known);
    c.compare(0, known, 0);
    if (known) {
        c.set(0, index * 20);
        c.set(3, c.toc(-0x5298));
        c.set(0, std::uint32_t(c.i8(c.r(3) + c.r(0))));
    }
    c.set(3, c.r(0));
    c.finish();
}

inline void destroy_queue(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x101ff140, dependencies);
    auto& c = call.cpu;
    c.set(0, c.lr());
    c.put32(c.sp() - 4, c.r(31));
    c.set(31, c.r(3));
    call.record(c.r(31));
    call.push(0x40);
    if (c.r(31)) {
        const auto flag = std::int16_t(c.r(4));
        c.set(0, std::uint32_t(flag));
        call.record(c.r(0));
        if (flag > 0) call.external(0x107735a0, 0x101ff164);
    }
    c.set(3, c.r(31));
    c.set(0, c.u32(c.sp() + 0x48));
    c.set(1, c.sp() + 0x40);
    c.set_lr(c.r(0));
    c.set(31, c.u32(c.sp() - 4));
    c.finish();
}
} // namespace cm::aot::match_event::native
