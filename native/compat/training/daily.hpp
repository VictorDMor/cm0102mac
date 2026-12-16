#pragma once
#include "day_context.hpp"
#include "day_schedule.hpp"
#include "day_attributes.hpp"
#include "day_positions.hpp"

namespace cm::aot::training {

inline void update_player(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d0990, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Person person{c.r(4)};
    const auto forced = std::int16_t(c.r(5));
    call.save<13>();
    c.set(16, person.address);
    call.record(person.address);
    c.set(26, c.toc(slot::coefficients));
    c.set(27, c.toc(-0x7b90));
    c.set(15, training.address);
    c.set(28, c.toc(-0x7b8c));
    c.set(17, c.r(5));
    c.set(29, c.toc(-0x7b88));
    c.set(22, 0xffffffff);
    c.set(30, c.toc(-0x7b84));
    c.set(23, 0xffffffff);
    c.set(21, c.toc(slot::people));
    c.set(18, 0);
    c.set(20, c.toc(slot::running));
    c.set(14, c.toc(slot::messages));
    c.set(13, c.toc(slot::literals));
    call.save_link();
    c.set(0, 0);
    call.allocate_frame(0x140);
    detail::Day(call, training, person, forced).run();
    call.finish<13>(0x140, c.r(3));
}
} // namespace cm::aot::training
