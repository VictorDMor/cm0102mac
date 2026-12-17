#pragma once
#include "profile.hpp"
#include "template_search.hpp"
#include "ability.hpp"

namespace cm::aot::virtual_staff {
inline void generate_player(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10431370, services);
    auto& c = call.cpu;
    const auto stop = c.lr();
    call.save<18>();
    c.set(3, c.toc(slot::players));
    c.set(26, c.r(4));
    c.set(18, c.toc(-0x7534));
    c.set(27, c.r(5));
    c.set(24, c.toc(-0x7b38));
    c.set(28, c.r(7));
    c.set(25, c.toc(-0x4ab4));
    c.set(29, c.r(8));
    c.set(19, c.toc(slot::date));
    c.set({{30, c.r(9)}, {31, c.r(10)}});
    call.push(0xb0);
    Profile profile{{call, c}};
    profile.initialize();
    TemplateSearch candidates{{call, c}};
    if (!candidates.choose(stop)) return;
    candidates.copy();
    Ability ability{{call, c}};
    ability.apply();
    call.finish<18>(0xb0, c.r(3));
}
} // namespace cm::aot::virtual_staff
