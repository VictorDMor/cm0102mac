#pragma once
#include "call.hpp"

namespace cm::aot::training {

namespace detail {
// The game unrolls the first eight personal schedules and uses one
// shared call site for the final two. A manager's table base is fixed
// per owner, but both the population and the id stay live per call.
inline void defaults_for(Call& call, Manager training, Word manager) {
    auto& c = call.cpu;
    Word person = 0;
    for (Word i = 0; i < rules::personal_schedules; ++i) {
        if (i >= 8) {
            c.set({{22, i}, {0, i}});
            c.compare(0, i, rules::personal_schedules);
        }
        const auto people = c.u32(c.r(26));
        c.set(3, people);
        if (i == 0) {
            c.set(0, manager);
            c.set(29, c.u32(c.r(23)));
            const auto offset = (people - 1 - manager) * Person::stride;
            person = c.r(29) + offset;
            c.set({{3, people - 1}, {0, people - 1 - manager}, {28, offset}});
        }
        if (i >= 8) c.set(5, i);
        const auto id = c.u32(person);
        if (i != 0) c.set({{4, id}, {0, people - 1}});
        const auto owner = rules::manager_slot(people, id);
        c.set(i < 8 ? 0 : 3, owner.index);
        if (!call.valid(owner)) {
            const auto site = std::min(i, 8u);
            call.report(c.r(31), c.r(27),
                        {0x68d, 0x180 - 0x20 * site, 0x78 - 8 * site, i < 8 ? 0x103d4900 + i * 0x8c : 0x103d4d6c});
            c.set(3, 0);
            c.put8(c.r(25), 0);
        } else {
            // The last two calls have an additional range test. Both
            // indices (8, 9) are valid by construction.
            if (i >= 8) call.check_choice(std::int8_t(i));
            const auto schedule = rules::personal_schedule(owner, std::int8_t(i));
            c.set({{0, Word(schedule.index) * Manager::schedule_size}, {3, training.schedule(schedule)}});
        }
        c.set({{4, i}, {5, Word(rules::personal_template(i))}});
        call.schedule(0x103d5f70, i < 8 ? 0x103d4958 + 0x8c * i : 0x103d4de4);
    }
    c.set({{22, rules::personal_schedules}, {0, rules::personal_schedules}});
    c.compare(0, rules::personal_schedules, rules::personal_schedules);
}
} // namespace detail

inline void default_schedules(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d4820, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    call.save<22>();
    c.set(23, c.toc(slot::staff_table));
    c.set(30, training.address);
    c.set(26, c.toc(slot::people));
    c.set(4, 0);
    c.set(25, c.toc(slot::running));
    c.set(5, 0);
    c.set(27, c.toc(slot::messages));
    c.set(31, c.toc(slot::literals));
    call.push(0x1d0);
    for (Word i = 0; i < rules::shared_schedules; ++i) {
        c.set({{3, training.schedule({int(i)})}, {4, i}, {5, i}});
        call.schedule(0x103d5f70, 0x103d4854 + 0x10 * i);
    }
    for (Word owner = 0;; ++owner) {
        c.set({{24, owner}, {0, owner}});
        c.compare(0, owner, rules::manager_count);
        if (owner == rules::manager_count) break;
        detail::defaults_for(call, training, owner);
    }
    for (Word i = 0;; ++i) {
        c.set({{22, i}, {23, i * Manager::schedule_size}, {0, i}});
        c.compare(0, i, rules::schedule_count);
        if (i == rules::schedule_count) break;
        c.set(3, training.schedule({int(i)}));
        call.schedule(0x103d6350, 0x103d4e18);
    }
    call.finish<22>(0x1d0, c.r(3));
}

} // namespace cm::aot::training
