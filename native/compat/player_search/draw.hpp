#pragma once
#include "search.hpp"
#include "compat/runtime/pooled_draw.hpp"

namespace cm::aot::player_search {
inline void draw(State& s, Port* port) {
    compat::pooled_draw<0x102ec510, -0x507c>(s, port);
}
} // namespace cm::aot::player_search
