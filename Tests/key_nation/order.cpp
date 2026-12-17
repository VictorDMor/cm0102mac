#include "fixture.hpp"
#include "compat/key_nation/order.hpp"
namespace cm::checks::nations {
namespace {
constexpr Word sort = 0x10192f30, cmp = 0x10193010, mode = fixture + 0x2400;
void permutation() {
    auto s = input(sort);
    guest::Cpu c(*s);
    c.put32(toc - 0x542c, 0x885477);
    c.put32(toc - 0x64c8, mode);
    c.put32(toc - 0x5428, cells);
    const auto reply = [](State& s, Word t, unsigned) {
        guest::Cpu c(s);
        require(t == 0x10768300 && c.r(3) == cells && c.r(4) == 34 && c.r(5) == 1 && c.r(6) == 0x885477 &&
                    c.r(7) == mode,
                "Ordering service");
        for (unsigned i = 0; i < 34; ++i) require(c.u8(cells + i) == i, "Identity order");
        c.put8(cells, 33);
        c.put8(cells + 33, 0);
        return 0x23567u;
    };
    for (auto v : {0u, 0x80u, 0x12345678u}) {
        c.set(3, v);
        auto out =
            suite.compare(*s, owner::ordered_nations, {.reply = reply, .mutation = true, .repeat_unobserved = true});
        require(out->r<4>(12) == cells && out->memory.read<1>(mode) == (v & 255) && out->memory.read<1>(cells) == 33,
                "Ordered indices");
    }
    suite.compare(*s, owner::ordered_nations, {.reply = reply, .stop_at = 1});
    suite.compare(*s, owner::ordered_nations,
                  {.reply = reply, .on_write = replace_at(cells + 8, cells + 9, UINT32_MAX)});
    for (unsigned remaining = 0; remaining < 34; ++remaining) {
        c.put32(toc - 0x5428, fixture + 0x6000 - remaining);
        suite.compare(*s, owner::ordered_nations, {.fault = true, .repeat_unobserved = true});
    }
}
void comparator() {
    auto s = input(cmp);
    guest::Cpu c(*s);
    c.put32(toc - 0x64c8, mode);
    for (auto l : {0u, cells})
        for (auto r : {0u, cells + 1}) {
            c.set({{3, l}, {4, r}});
            suite.compare(*s, owner::compare_nations, {.mutation = true});
        }
    constexpr Word other = fixture + 0x2500, region = fixture + 0x2700;
    for (int a : {-1, 0, 1, 2, 3, 33})
        for (int b : {-1, 0, 1, 2, 3, 33}) {
            c.put8(cells, a);
            c.put8(cells + 1, b);
            auto out = suite.compare(*s, owner::compare_nations, {.mutation = true, .repeat_unobserved = true});
            const auto expected = a >= 0 && a < 3 && b >= 0 && b < 3 ? ((a > b) - (a < b)) : 0;
            require(out->r<4>(12) == Word(expected), "Empty calendar order");
        }
    c.put8(cells, 3);
    c.put8(cells + 1, 33);
    for (Word a = 0; a <= 3; ++a)
        for (Word b = 0; b <= 3; ++b)
            for (Word alt : {0u, 1u, 0xffu}) {
                c.put8(mode, alt);
                c.put32(row(3), a & 1 ? nation : 0);
                c.put32(row(3) + 4, a & 2 ? continent : 0);
                c.put32(row(33), b & 1 ? other : 0);
                c.put32(row(33) + 4, b & 2 ? region : 0);
                const auto reply = [=](State& s, Word t, unsigned) {
                    guest::Cpu c(s);
                    const auto field = alt ? 0xe1 : 0xae;
                    const auto regional = a & 2;
                    require(t == 0x107465f0 && c.r(3) == (regional ? continent + 0x10 : nation + field) &&
                                c.r(4) == (regional ? region + 0x10 : other + field) && c.r(5) == 1 && !c.r(6),
                            "Name comparator");
                    return 0xfffffa23u;
                };
                auto out = suite.compare(*s, owner::compare_nations,
                                         {.reply = reply, .mutation = true, .repeat_unobserved = true});
                if (a && b && (a & 2) == (b & 2)) {
                    require(out->r<4>(12) == 0xfffffa23u, "Unnormalized comparator");
                    if (!alt) suite.compare(*s, owner::compare_nations, {.reply = reply, .stop_at = 1});
                }
            }
    c.put32(row(3) + 4, 0);
    auto out = suite.compare(*s, owner::compare_nations, {.change = replace_at(row(3), row(3), 0)});
    require(out->r<4>(12) == UINT32_MAX, "Vacant row sorts first");
    c.set(4, invalid);
    suite.compare(*s, owner::compare_nations, {.fault = true});
    c.set(4, cells + 1);
    c.put32(toc - 0x7b44, fixture + 0x6000 - 33 * 0x4c - 4);
    suite.compare(*s, owner::compare_nations, {.fault = true});
}
} // namespace
void check_order() {
    permutation();
    comparator();
}
} // namespace cm::checks::nations
