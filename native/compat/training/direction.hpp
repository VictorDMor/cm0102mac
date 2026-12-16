#pragma once
#include "positions.hpp"
#include "engine/training/retraining.hpp"

namespace cm::aot::training {

inline void start_retraining(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d51d0, services);
    auto& c = call.cpu;
    const Manager training{c.r(3)};
    const Position row{c.r(4)};
    const bool learning = std::int8_t(c.r(5)) != 0;
    call.save<26>();
    c.set(28, row.address);
    c.set(4, c.toc(slot::staff_table));
    c.set(27, training.address);
    c.set(26, c.toc(slot::messages));
    c.set(30, c.toc(slot::literals));
    c.set(29, c.r(5));
    call.push(0x80);

    const auto id = row.person(c);
    c.set(0, id);
    const auto base = c.u32(c.r(4));
    const Person person{base + Person::stride * id};
    c.set({{3, base}, {0, Person::stride * id}, {31, person.address}});
    const auto player = person.player(c);
    c.set(3, player);
    c.compare_logical(0, player, 0);
    if (!player) {
        call.report(c.r(30), c.r(26), {0x808, 0x40, 0x38, 0x103d522c});
        call.stop();
        c.put8(row.address + 7, 0);
        return call.finish<26>(0x80, c.r(3));
    }

    const auto request = row.requested(c);
    c.set(30, Word(request));
    call.owned<try_modern_tactics>(0x10117490, 0x103d5278);
    const auto current = std::int16_t(c.r(3));
    const auto fit = rules::affinity(request, current);
    // Preserve the last position test if the age load faults.
    if (request != 1) c.set(3, Word(current));
    if (fit.tested_positions) {
        c.compare(0, request, request);
        c.set(0, fit.contributing_position);
        call.record(c.r(0));
    } else if (request == 1 || current == 1)
        c.compare(0, 1, 1);
    else
        c.compare(0, request, request == 64 ? 64 : 2);
    c.set(26, Word(fit.points));
    const auto age = std::int8_t(c.u16(person.address + 0x5c));
    const auto band = rules::age_band(age);
    c.set(0, Word(age));
    c.compare(0, age, band.limit);
    const auto base_score = fit.points + band.bonus;
    c.set({{26, Word(base_score)}, {3, training.address}, {4, person.address}, {5, Word(request)}});
    call.manager(0x103d55a0, 0x103d545c);
    const auto aptitude = std::int8_t(c.r(3));
    const auto period = rules::starting_progress(base_score, aptitude);
    const auto score = base_score + 2 * (aptitude - 10);
    const auto initial = period.points(learning);
    c.set({{3, Word(aptitude)}, {26, Word(score)}, {0, Word(initial)}});
    c.compare(0, score, period.threshold);
    c.put8(row.address + 7, std::uint8_t(initial));
    call.finish<26>(0x80, c.r(3));
}

} // namespace cm::aot::training
