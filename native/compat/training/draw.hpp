#pragma once
#include "compat/runtime/pooled_draw.hpp"

namespace cm::aot::training {
inline void draw(State& s, SemanticDependencyDispatch* services) {
    compat::pooled_draw<0x103d2110, -0x4c7c>(s, services);
}
} // namespace cm::aot::training
