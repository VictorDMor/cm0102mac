#pragma once
#include "call.hpp"
#include "engine/training/coaching.hpp"
#include "guest_fpu.hpp"
#include <cstring>

namespace cm::aot::training {

struct CoachRow {
    Word address;
    static constexpr Word size = 12;
    [[nodiscard]] Word id(guest::Cpu& c) const { return c.u32(address); }
    [[nodiscard]] Word area(std::int8_t index) const { return address + 4 + Word(index); }
};
static_assert(CoachRow::size * rules::coach_count == Manager::record_size);

namespace detail {
// Every rating takes a private copy of the six divisors. The source
// can overlap the frame. Read all six before the first store, and keep
// individual transfers whenever an observer or partial fault can see them.
inline void copy_divisors(guest::Cpu& c) {
    constexpr unsigned parts[]{9, 8, 7, 6, 5, 0};
    static_assert(std::size(parts) == rules::coach_count);
    constexpr auto size = rules::coach_count * sizeof(Word);
    const auto source = c.r(10), destination = c.sp() + 0x38;
    auto& memory = c.s.memory;
    const auto* from = GuestRegisterFrame::readable_span(memory, source, size);
    auto* to = GuestRegisterFrame::writable_span(memory, destination, size);
    if (from && to) {
        std::memmove(to, from, size);
        for (unsigned i = 0; i < rules::coach_count; ++i) c.set(parts[i], read_be<4>(to + 4 * i));
        return;
    }
    for (unsigned i = 0; i < rules::coach_count; ++i) c.set(parts[i], c.u32(c.r(10) + 4 * i));
    for (unsigned i = 0; i < rules::coach_count; ++i) c.put32(c.sp() + 0x38 + 4 * i, c.r(parts[i]));
}

// The divisor uses a single-precision table on the caller's stack. The
// first conversion truncates before the double-precision percentage scale.
inline int coaching_percentage(guest::Cpu& c, rules::Coaching group) {
    guest::Fpu fp(c);
    Word points = Word(group.total);
    if (group.contributors) {
        c.set({{3, 0x43300000}, {0, points ^ 0x80000000}});
        c.set(4, c.toc(slot::coefficients));
        c.put32(c.sp() + 0x6c, c.r(0));
        c.set(0, group.contributors);
        c.set_f(2, c.f64(c.r(4) + 8));
        c.set(0, 4 * group.contributors);
        c.put32(c.sp() + 0x68, c.r(3));
        c.set(3, c.sp() + 0x34);
        c.set_f(0, c.f32(c.r(3) + c.r(0)));
        c.set_f(1, fp.fsubs(c.f64(c.sp() + 0x68), c.f(2)));
        c.put64(c.sp() + 0x60, fp.fctiwz(0, fp.fdivs(c.f(1), c.f(0))));
        points = c.u32(c.sp() + 0x64);
        c.set(31, points);
    }
    c.set(0, Word(std::int16_t(points)));
    c.set(4, c.toc(slot::coefficients));
    c.set({{3, c.r(0) ^ 0x80000000}, {0, 0x43300000}});
    c.put32(c.sp() + 0x5c, c.r(3));
    c.set(3, rules::minimum_coaching);
    c.set_f(1, c.f64(c.r(4) + 8));
    c.put32(c.sp() + 0x58, c.r(0));
    c.set_f(2, c.f64(c.r(4) + 0x10));
    const auto value = fp.fsub(c.f64(c.sp() + 0x58), c.f(1));
    c.put64(c.sp() + 0x50, fp.fctiwz(0, fp.fmul(c.f(2), value)));
    const auto scaled = std::int16_t(c.u32(c.sp() + 0x54));
    c.set(0, Word(scaled));
    c.compare(0, scaled, rules::minimum_coaching);
    return rules::Coaching::rating(scaled);
}
} // namespace detail

inline void coaching_rating(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d4e40, services);
    auto& c = call.cpu;
    const Club club{c.r(4)};
    const auto area = std::int8_t(c.r(5));
    call.save<32>();
    call.spill(31);
    c.set(10, c.toc(slot::divisors));
    c.compare_logical(0, club.address, 0);
    call.spill(30);
    c.set({{31, 0}, {30, 0}});
    call.spill(29);
    c.set(29, c.r(5));
    call.push(0x80);
    detail::copy_divisors(c);
    if (!club.address) return call.restore<29>(0x80, 0);
    const auto manager = club.manager(c);
    c.set(4, manager);
    c.compare_logical(0, manager, 0);
    if (!manager) return call.restore<29>(0x80, rules::standard_coaching);
    c.set(5, c.toc(slot::people));
    const auto id = c.u32(manager);
    c.set(6, id);
    const auto people = c.u32(c.r(5));
    c.set({{5, people}, {0, people - rules::manager_count}});
    c.compare(0, std::int32_t(id), std::int32_t(c.r(0)));
    if (!rules::uses_personal_schedules(people, id)) return call.restore<29>(0x80, rules::standard_coaching);

    call.manager(0x103d5d50, 0x103d4ed0);
    const auto grid = c.r(3);
    rules::Coaching group;
    c.set({{4, grid}, {6, Word(area)}, {8, 0}, {7, 0}});
    for (unsigned i = 0; i < rules::coach_count; ++i) {
        const CoachRow row{grid + CoachRow::size * i};
        c.set(0, i);
        c.compare(0, i, rules::coach_count);
        const auto member = row.id(c);
        c.set(0, member);
        c.compare(0, std::int32_t(member), -1);
        if (member != 0xffffffffu) {
            c.set({{5, Word(area) + CoachRow::size * i}, {0, row.area(area) - grid}});
            const auto score = c.u8(row.area(area));
            c.set({{5, score}, {0, Word(std::int8_t(score))}});
            call.record(c.r(0));
            group.include(std::int8_t(score));
            c.set({{30, group.contributors}, {31, Word(group.total)}});
        }
        c.set({{7, CoachRow::size * (i + 1)}, {4, row.address + CoachRow::size}, {8, i + 1}});
    }
    c.compare(0, rules::coach_count, rules::coach_count);
    c.set(0, group.contributors);
    call.record(group.contributors);
    call.restore<29>(0x80, Word(detail::coaching_percentage(c, group)));
}
} // namespace cm::aot::training
