#pragma once
#include "leagues.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::setup_start {
// AUTO_SETUP tries a country name separately. This fallback uses substring
// searches and stops on the first region, even if its country test fails.
struct RegionFilter : Launch {
    using Launch::Launch;
    Word country{}, text{};
    bool contains(Word offset, Word back) {
        return present(invoke<0x1077dda0>(back, {text, pool + offset}));
    }
    bool member(std::initializer_list<int> nations) {
        for (auto item = nations.begin(); item != nations.end(); ++item) {
            const auto key = load(3, *item);
            if (item == nations.begin()) keep(4, c.u32(country + 0x68));
            const auto candidate = c.u32(key);
            c.compare(0, std::int32_t(c.r(4)), std::int32_t(candidate));
            if (c.r(4) == candidate) return true;
        }
        return false;
    }
    bool matches() {
        if (contains(0x261b, 0x103559d0)) return true; // ALL
        bool europe = contains(0x261f, 0x103559ec) || contains(0x2628, 0x10355a00);
        if (!europe) {
            const auto first = invoke<0x1077dda0>(0x10355a14, {text, pool + 0x2630});
            c.compare_logical(0, first, text);
            europe = first == text;
        }
        if (europe)
            return member({-0x7a10, -0x7a1c, -0x7578, -0x7574, -0x757c, -0x7a00, -0x7a18,
                           -0x7a14, -0x7af4, -0x7a28, -0x7510, -0x79fc, -0x75b0, -0x7598});
        if (contains(0x2637, 0x10355b1c)) return member({-0x758c, -0x7590, -0x75a8}); // Eastern Europe
        if (contains(0x2646, 0x10355b74)) return member({-0x7514, -0x7504, -0x7594, -0x750c}); // Scandinavia
        if (contains(0x2652, 0x10355bdc)) return member({-0x7b68, -0x7508, -0x7a20}); // Americas
        return contains(0x265b, 0x10355c34) && member({-0x7650, -0x7a24}); // Asia
    }
    void run() {
        save<32>();
        spill(31);
        pool = load(31, -0x4e18);
        spill(30);
        text = keep(30, c.r(4));
        spill(29);
        country = keep(29, c.r(3));
        push(0x50);
        restore<29>(0x50, matches());
    }
};
inline void matchesRegion(State& s, Port* port) { RegionFilter(s, 0x103559a0, port).run(); }

inline void compareNationalities(State& s, Port* port) {
    Launch call(s, 0x10355c90, port);
    auto& c = call.c;
    call.save<32>();
    call.push(0x40);
    const auto left = call.keep(3, c.u32(c.r(3)));
    const auto right = call.keep(4, c.u32(c.r(4)));
    if (!call.present(left)) c.set(3, 1); // This includes two empty slots.
    else if (!call.present(right)) c.set(3, Word(-1));
    else {
        c.set({{3, left + 0xfb}, {4, right + 0xfb}, {5, 1}, {6, 0}});
        call.owned<try_modern_utils>(0x107465f0, 0x10355cd0);
    }
    call.restore<32>(0x40);
}
} // namespace cm::aot::setup_start
