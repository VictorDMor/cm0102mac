#pragma once
#include "compat/runtime/pooled_draw.hpp"

namespace cm::aot::match_event::native {
inline void sample_event_jitter(State& s, SemanticDependencyDispatch* services) {
    compat::pooled_draw<0x101ff5f0, -0x52a4>(s, services);
}
} // namespace cm::aot::match_event::native
