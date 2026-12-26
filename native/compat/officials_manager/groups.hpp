#pragma once
#include "draw.hpp"

namespace cm::aot::officials_manager {
namespace grades {
inline void select_nation(Call& call, Word competition, Word refill, Word correction) {
    auto& c = call.cpu;
    c.set(3, c.u32(competition + 8));
    if (call.present(c.r(3))) {
        c.set(0, c.u32(c.r(3) + 104));
        return;
    }
    c.set(3, c.toc(slot::nations));
    const auto count = c.i32(c.r(3));
    c.set(29, count);
    c.compare(0, count, 0);
    if (!count) {
        c.set({{30, 0}, {0, 0}});
        return;
    }
    c.set(3, c.toc(-0x7b88));
    c.set(4, c.u32(c.r(31)));
    c.set(0, c.u32(c.r(3)));
    const auto next = c.r(4) + 2;
    c.set(3, next);
    c.compare_logical(0, next, c.r(0));
    c.put32(c.r(31), next);
    if (next > c.r(0)) {
        c.set(0, c.toc(-0x7b8c));
        c.put32(c.r(31), c.r(0));
        call.refill(refill, c.r(30));
    }
    SelectionDraw(call, c.r(31), c.r(30)).select(count, 30, correction);
    c.set(0, c.r(30));
}

// The first matching row wins. The loop still reloads the group on
// every remaining iteration, including the last count check.
template <unsigned Found, unsigned First, unsigned Size>
void find_group(Call& call, Manager manager, Word competition) {
    auto& c = call.cpu;
    const Word offset = c.r(0) * Group::bytes;
    c.set({{6, offset}, {7, 0}, {4, 0}});
    for (Word i = 0;; ++i) {
        c.set(0, c.u32(manager.groups()));
        const Group group{c.r(0) + offset};
        c.set(3, group.at);
        const Signed count = c.i16(group.length());
        c.set(0, count);
        c.compare(0, Signed(i), count);
        if (Signed(i) >= count) break;
        c.set(0, c.r(Found));
        call.record(c.r(0));
        if (!c.r(Found)) {
            const Word row = group.at + i * Group::stride;
            c.set(5, row);
            c.set(3, c.u32(competition));
            c.set(0, c.u32(row + 32));
            c.compare(0, Signed(c.r(3)), Signed(c.r(0)));
            if (c.r(3) == c.r(0)) {
                if constexpr (First) c.set(First, c.u32(row + 20));
                c.set(Found, 1);
                c.set(Size, c.u32(row + 24));
            }
        }
        c.set({{4, (i + 1) * Group::stride}, {7, i + 1}});
    }
    c.set(0, c.r(Found));
    call.record(c.r(0));
    if (!c.r(Found)) {
        const Group group{c.r(3)};
        if constexpr (First) c.set(First, c.u32(group.first()));
        c.set(Size, c.u32(group.size()));
    }
}

inline void append_grade(guest::Cpu& c, Word source, Word destination) {
    // Only 17 of the 20 bytes are assigned. The average is a real
    // float conversion, and overlapping rows observe the earlier stores.
    c.put32(destination, c.r(0));
    c.set_f(0, c.f32(source + 4));
    c.put_f32(destination + 4, float(c.f(0)));
    for (Word field : {8, 10, 12}) {
        c.set(0, c.i16(source + field));
        c.put16(destination + field, c.r(0));
    }
    for (Word field : {14, 15, 16}) {
        c.set(0, c.u8(source + field));
        c.put8(destination + field, c.r(0));
    }
}

inline void copy(Call& call, Manager manager, Word output) {
    auto& c = call.cpu;
    const Word first = c.r(27), count = c.r(28);
    c.compare(0, Signed(count), 0);
    c.set({{8, 0}, {6, 0}, {3, count}});
    if (Signed(count) <= 0) return;
    const Word pairs = count / 2;
    c.set(0, pairs);
    call.record(pairs);
    call.counter(pairs);
    for (Word i = 0; i < count; ++i) {
        const bool second = i % 2;
        const bool tail = !second && i + 1 == count;
        if (tail) call.counter(1);
        const Word target = output + i * Record::bytes;
        if (!second) c.set(4, (first + i) * Record::bytes);
        c.set(7, target);
        if (second) c.set(6, (i + 1) * Record::bytes);
        c.set(0, c.u32(manager.grades()));
        if (!second) c.set({{6, (i + 1) * Record::bytes}, {8, i + 1}});
        const Word source = c.r(0) + c.r(4);
        c.set(5, source);
        c.set(0, c.u32(source));
        if (!second && !tail) c.set({{4, (first + i + 1) * Record::bytes}, {8, i + 2}});
        append_grade(c, source, target);
        if (second || tail) call.counter((count - i - 1) / 2);
        if (second && i + 2 >= count) {
            c.set(3, count & 1);
            call.record(c.r(3));
        }
    }
}
} // namespace grades

inline void copy_grades(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::copy_grades, dispatch);
    auto& c = call.cpu;
    const Manager manager{c.r(3)};
    const Word competition = c.r(4), output = c.r(5);
    call.save<23>();
    c.set(24, competition);
    call.record(competition);
    c.set(30, c.toc(-0x7b90));
    c.set(31, c.toc(-0x7b84));
    c.set({{23, manager.at}, {25, output}, {26, 0}});
    call.push(0x80);
    if (!call.active(competition, 0x102d5294)) return call.finish<23>(0x80, 0);
    grades::select_nation(call, competition, 0x102d52f8, 0x102d53c4);
    grades::find_group<26, 27, 28>(call, manager, competition);
    grades::copy(call, manager, output);
    call.finish<23>(0x80, std::int16_t(c.r(28)));
}

inline void grade_count(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::grade_count, dispatch);
    auto& c = call.cpu;
    const Manager manager{c.r(3)};
    const Word competition = c.r(4);
    call.save<25>();
    c.set(26, competition);
    call.record(competition);
    c.set(30, c.toc(-0x7b90));
    c.set(31, c.toc(-0x7b84));
    c.set({{25, manager.at}, {27, 0}});
    call.push(0x70);
    if (!call.active(competition, 0x102d5660)) return call.finish<25>(0x70, 0);
    grades::select_nation(call, competition, 0x102d56c4, 0x102d5790);
    grades::find_group<27, 0, 28>(call, manager, competition);
    c.compare(0, Signed(c.r(28)), 100);
    call.finish<25>(0x70, rules::visible_count(c.r(28)));
}
} // namespace cm::aot::officials_manager
