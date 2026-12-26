#include "fixture.hpp"
#include "compat/officials_manager/sort.hpp"

namespace cm::checks::officials_manager {
namespace {
void competitions_order() {
    auto s = input(0x102d58f0, official, other);
    guest::Cpu c(*s);
    for (auto [a, b] : {std::pair{-1,-1}, {4,0}, {2,-1}, {1,4}, {1,3}, {3,1}, {1,1}}) {
        c.put32(official + 12, a);
        c.put32(other + 12, b);
        check_variants(*s, owner::compare_competitions);
    }
    c.put32(other + 12, 2);
    c.put16(competitions + 132, 0x8000);
    c.put16(competitions + 240, 0x7fff);
    check_variants(*s, owner::compare_competitions);
    suite.compare(*s, owner::compare_competitions, {.change = replace(official + 12, other + 12, 3)});
    c.put32(maximum + 4, invalid);
    suite.compare(*s, owner::compare_competitions, {.fault = true});
}

void ranking(Word entry, Rewrite order) {
    auto s = input(entry, official, other);
    guest::Cpu c(*s);
    c.put32(nation + 104, 0x80000000);
    c.put32(nation + 360, 0x7fffffff);
    check_variants(*s, order);
    c.put32(nation + 104, 0x7fffffff);
    check_variants(*s, order);
    c.put8(official + 40, -1);
    c.put16(official + 26, 150);
    c.put8(other + 40, 2);
    check_variants(*s, order);
    c.put16(other + 26, 0x7fff);
    check_variants(*s, order);
    c.put8(official + 40, 0x80);
    c.put16(official + 26, 0x8000);
    check_variants(*s, order);
    suite.compare(*s, order, {.change = replace(official + 40, other + 40, 0)});
    c.put32(other + 12, invalid);
    suite.compare(*s, order, {.fault = true});
}
} // namespace

void check_sort() {
    competitions_order();
    ranking(0x102d5970, owner::compare_ascending);
    ranking(0x102d59e0, owner::compare_descending);
}
} // namespace cm::checks::officials_manager
