#pragma once
#include "call.hpp"
#include "compat/runtime/required_file.hpp"

namespace cm::aot::officials_manager {
namespace start {
// A legacy save without grade rows gets the same bands as a new
// game but retains the allocator's byte for the last match grade.
template <bool NewGame> void initialize_record(Call& call) {
    auto& c = call.cpu;
    const Manager manager{c.r(23)};
    const Word offset = c.r(4);
    const Word rating = c.r(3) + 37;
    c.set(6, c.u32(manager.grades()));
    if constexpr (NewGame) c.set({{12, offset + 4}, {11, offset + 12}, {24, 0}});
    else c.set({{10, offset + 4}, {9, offset + 12}, {11, 0}});
    c.put32(c.r(6) + offset, c.r(5));

    const auto row = [&](unsigned reg) {
        c.set(reg, c.u32(manager.grades()));
        return Record{c.r(reg) + offset};
    };
    if constexpr (NewGame) c.set({{10, offset + 15}, {9, offset + 10}, {7, offset + 8}});
    else c.set({{8, offset + 15}, {7, offset + 10}, {6, offset + 8}});
    const auto first = row(NewGame ? 25 : 12);
    if constexpr (NewGame) c.set({{6, offset + 16}, {8, ~Word{}}});
    c.set(0, rating);
    c.put_f32(first.average(), float(c.f(0)));
    c.put16(row(NewGame ? 12 : 10).matches(), 0);
    c.put8(row(NewGame ? 11 : 9).flags(), 0);
    c.put16(row(NewGame ? 10 : 8).total(), 0);
    c.put16(row(NewGame ? 9 : 7).points(), 0);
    if constexpr (NewGame) c.put8(row(7).last(), 0xff);

    c.set(6, c.u32(c.r(26)));
    const auto value = c.i8(c.r(6) + rating);
    const Word band = rules::grade_band(value);
    c.set(0, value);
    c.compare(0, value, band == 1 ? 18 : band == 2 ? 12 : 5);
    c.set(6, c.u32(manager.grades()));
    c.set({{0, offset + 14}, {7, band}});
    c.put8(c.r(6) + offset + 14, band);
}

template <bool NewGame> void begin(Call& call) {
    auto& c = call.cpu;
    c.set(3, c.r(23));
    call.invoke(entry::group_by_nation, NewGame ? 0x102d0c9c : 0x102d0b98);
    c.set(0, c.u32(c.r(28)));
    c.set(3, c.r(0) * Record::bytes);
    call.heap<0x10775130>(NewGame ? 0x102d0ca8 : 0x102d0ba4);
    c.set(4, 0);
    c.put32(c.r(23), c.r(3));
    c.set_f(0, c.f32(c.r(27)));
    c.set({{3, 0}, {5, 0}});
    for (Word i = 0;;) {
        const auto count = c.i32(c.r(28));
        c.set(0, count);
        c.compare(0, Signed(i), count);
        if (Signed(i) >= count) break;
        initialize_record<NewGame>(call);
        ++i;
        c.set({{4, i * Record::bytes}, {3, i * Official::bytes}, {5, i}});
    }
}
} // namespace start

inline void construct(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::construct, dispatch);
    auto& c = call.cpu;
    call.save<22>();
    c.set(26, c.toc(slot::officials));
    c.set(23, c.r(3));
    c.set(27, c.toc(slot::defaults));
    c.set(24, c.r(4));
    c.set(28, c.toc(slot::count));
    c.set(29, c.toc(slot::source));
    c.set(30, c.toc(-0x50c8));
    c.set(31, c.toc(-0x50c4));
    call.push(0x360);
    while (!compat::required_file<22, 25>(call, 0x102d0b2c)) s.step(0x102d0a80);
    if (call.present(c.r(24))) {
        c.set({{3, c.r(23)}, {4, c.r(24)}});
        call.invoke(entry::read_records, 0x102d0b88);
        c.set(0, std::int8_t(c.r(3)));
        call.record(c.r(0));
        if (!c.r(0)) start::begin<false>(call);
    } else start::begin<true>(call);
    call.finish<22>(0x360, c.r(23));
}
} // namespace cm::aot::officials_manager
