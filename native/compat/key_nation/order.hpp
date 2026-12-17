#pragma once
#include "call.hpp"
#include "engine/key_nation/order.hpp"
#include "utils_adapter.hpp"
#include <utility>
#include "qsort4x_adapter.hpp"
namespace cm::aot::key_nation {
namespace selection {
inline constexpr int name_mode = -0x64c8;
struct Ordering {
    Call& call;
    guest::Cpu& c;
    Word names(Word a, Word b, Word back) {
        c.set({{3, a}, {4, b}, {5, 1}, {6, 0}});
        call.owned<try_modern_utils>(0x107465f0, back);
        return c.r(3);
    }
    Word compare() {
        if (c.cr(0) & 2) return 1;
        if (!call.nonnull(4)) return UINT32_MAX;
        c.set(6, c.u8(c.r(3)));
        c.set(3, c.r(5) + Calendar::region);
        c.set(7, c.u8(c.r(4)));
        auto left = std::int8_t(c.r(6)), right = std::int8_t(c.r(7));
        c.set({{4, Word(left) * Calendar::bytes}, {0, Word(right) * Calendar::bytes}});
        c.set(9, c.u32(c.r(5) + c.r(4)));
        c.set(4, c.u32(c.r(3) + c.r(4)));
        c.compare_logical(0, c.r(9), 0);
        c.set(8, c.u32(c.r(3) + c.r(0)));
        c.set(5, c.u32(c.r(5) + c.r(0)));
        const rules::Key a{left, bool(c.r(9)), bool(c.r(4))}, b{right, bool(c.r(5)), bool(c.r(8))};
        const auto decision = rules::order(a, b);
        using enum rules::Order;
        if (a.vacant() && b.vacant()) {
            // The final comparison for two unranked rows tests the left
            // index against 2, and only then the right index against 1.
            c.set(0, Word(decision != equal || left == 2 ? right : left));
        }
        switch (decision) {
        case equal:
            c.compare_logical(0, 0, 0);
            return 0;
        case first:
            c.compare_logical(0, a.vacant() && !b.vacant(), 0);
            return UINT32_MAX;
        case last:
            c.compare_logical(0, !a.vacant() && !b.vacant(), 0);
            return 1;
        case compare_regions:
            c.compare_logical(0, c.r(8), 0);
            return names(c.r(4) + 0x10, c.r(8) + 0x10, 0x10193280);
        case compare_nations: {
            c.compare_logical(0, c.r(5), 0);
            c.set(3, c.toc(name_mode));
            c.set(3, c.u8(c.r(3)));
            const auto offset = Nation::field(call.byte(3));
            return names(c.r(9) + offset, c.r(5) + offset, 0x101932d0);
        }
        }
        std::unreachable();
    }
    // Publish the identity permutation in groups of eight. The partial
    // register state at each byte matters when a store crosses a page.
    void batch() {
        const auto i = c.r(10);
        const auto put = [&](Word n) { c.put8(c.r(31) + n, n); };
        c.set({{0, i}, {8, i + 5}, {6, i + 1}});
        put(i);
        c.set({{0, i + 1}, {4, i + 2}});
        put(i + 1);
        c.set({{0, i + 2}, {5, i + 3}, {9, i + 4}});
        put(i + 2);
        c.set({{0, i + 3}, {7, i + 5}, {6, i + 6}});
        put(i + 3);
        c.set({{0, i + 4}, {4, i + 7}, {5, i + 6}});
        put(i + 4);
        c.set({{0, i + 7}, {10, i + 8}});
        put(i + 5);
        put(i + 6);
        put(i + 7);
    }
    void initialize() {
        auto more = [&](int limit) {
            c.set(0, c.r(10));
            c.compare(0, std::int32_t(c.r(0)), limit);
            return c.cr(0) & 8;
        };
        while (more(rules::count - 8)) {
            c.s.step(0x10192f4c);
            batch();
        }
        while (more(rules::count)) {
            c.s.step(0x10192fbc);
            c.put8(c.r(31) + c.r(0), c.r(10));
            c.set(10, c.r(10) + 1);
        }
    }
};
} // namespace selection

inline void compare_nations(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10193010, services);
    auto& c = call.cpu;
    call.save<32>();
    c.compare_logical(0, c.r(3), 0);
    call.save_link();
    c.set(5, c.toc(slot::table));
    call.allocate_frame(0x40);
    selection::Ordering order{call, c};
    call.restore<32>(0x40, order.compare());
}
inline void ordered_nations(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10192f30, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(-0x5428));
    c.set(10, 0);
    call.push(0x40);
    selection::Ordering{call, c}.initialize();
    c.set(7, c.toc(selection::name_mode));
    c.set(4, rules::count);
    c.set(6, c.toc(-0x542c));
    c.set(5, 1);
    c.put8(c.r(7), c.r(3));
    c.set(3, c.r(31));
    call.owned<try_modern_qsort4x>(0x10768300, 0x10192ff0);
    call.restore<31>(0x40, c.r(31));
}
} // namespace cm::aot::key_nation
