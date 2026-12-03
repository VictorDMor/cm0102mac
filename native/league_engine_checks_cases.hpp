#pragma once
// Shared by the league engine checker's case lists (league_engine_checks_cases*.cpp).
#include "league_engine_checks.hpp"
#include <string>

namespace cm::aot::league_engine_checks::cases {
inline constexpr std::uint32_t new_block = 0x10775130, glue = 0x10781320, read_file = 0x10775fe0, write_file = 0x10776360;
inline constexpr std::uint32_t fresh_base = scratch_base + 0x1000, fresh_stride = 0x200;
inline std::vector<Write> pattern(std::uint32_t at, std::uint32_t bytes, std::uint32_t seed = 0xa5a5a5a5u) {
    std::vector<Write> writes;
    for (std::uint32_t offset = 0; offset < bytes; offset += 4) writes.push_back(w32(at + offset, seed + offset * 0x01010101u));
    return writes;
}
inline std::vector<Write> joined(std::vector<Write> a, const std::vector<Write>& b) { a.insert(a.end(), b.begin(), b.end()); return a; }
inline std::string num(std::uint32_t v) { return std::to_string(v); }
inline Series series_at(unsigned n) { return Series(n); }
// The entry points a setup chains: the original routines of one series.
inline std::function<void(State&)> after_new_season(Series series) {
    return [series](State& s) {
        const auto object = world().series[series].object;
        original_call(s, entry_of(series, Role::new_season), {object});
    };
}
// The season's set-up and then `n` stage advances.
inline std::function<void(State&)> after_advances(Series series, unsigned n) {
    return [series, n](State& s) {
        const auto object = world().series[series].object;
        original_call(s, entry_of(series, Role::new_season), {object});
        for (unsigned k = 0; k < n; ++k) original_call(s, entry_of(series, Role::advance_stage), {object});
    };
}
}
