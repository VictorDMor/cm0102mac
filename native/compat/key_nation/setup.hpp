#pragma once
#include "regions.hpp"
#include "domestic.hpp"
#include "memory_primitives_adapter.hpp"

namespace cm::aot::key_nation {
inline void setup(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10190180, services);
    auto& c = call.cpu;
    call.save<16>();
    c.set(31, c.toc(-0x7b98));
    c.set(29, c.toc(-0x7bbc));
    c.set(16, c.toc(-0x7520));
    c.set(30, c.toc(slot::table));
    c.set(18, c.toc(slot::message));
    c.set(17, c.toc(slot::text));
    call.push(0x3c0);
    c.set(0, c.u32(c.r(31)));
    if (!call.nonnull(0)) {
        call.alert(c.r(17), c.r(18), {0x36, 0x360, 0x358, 0x101901cc});
        call.fail();
    } else {
        c.set({{3, c.r(30)}, {4, 0}, {5, Calendar::bytes * rules::count}});
        call.service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
            0x10190220, s.memory_primitives_original, s.memory_primitives_entry_original,
            s.memory_primitives_original_resume, s.memory_primitives_observer);
        seeding::Regional{call, c}.run();
        seeding::nations(call);
    }
    call.finish<16>(0x3c0, c.r(3));
}
} // namespace cm::aot::key_nation
