#pragma once
#include "club.hpp"
#include "positions.hpp"
#include "engine/training/coaching.hpp"
#include "contract_manager_adapter.hpp"
#include "engine/training/daily.hpp"
#include "memory_primitives_adapter.hpp"

namespace cm::aot::training::detail {

// The stack cells also serve as output arguments. A callback may replace
// a pointer, a count or an earlier adjustment before the next read.
class Day {
    Call& call;
    guest::Cpu& c;
    Manager training;
    Person person;
    std::int16_t forced;
    Word frame;
    static constexpr Word lower = 0x38, upper = 0x39, rows = 0x3c, changes = 0x58;
    static constexpr Word prune = 0xd8, schedule = 0xdc, assignment = 0xe0, elapsed = 0xe4;
    static constexpr Word count = 0xe8, reciprocal = 0xec;
    Word local(Word offset) const { return frame + offset; }
    Word saved(Word offset) const { return c.u32(local(offset)); }
    void load_row() { c.set(3, saved(assignment)); }
    bool error(Alert alert) {
        call.report(c.r(13), c.r(14), alert);
        c.set(0, 0);
        c.put8(c.r(20), 0);
        return false;
    }

    bool select();
    Club contract_club(Word contract, unsigned output);
    Club club_at(Word back, unsigned output);
    bool human_club(bool joining);
    void switch_to_personal();
    void leave_personal();
    bool personal();
    bool begin();
    int load_for(unsigned area);
    std::int8_t existing(unsigned area);
    bool participate(unsigned area, std::int8_t keeper);
    void update_attributes();
    void update_positions();

public:
    Day(Call& call, Manager training, Person person, std::int16_t forced)
        : call(call), c(call.cpu), training(training), person(person), forced(forced), frame(c.sp()) {}
    void run() {
        if (!select() || !begin()) return;
        update_attributes();
        update_positions();
        c.set({{3, training.address}, {4, person.address}, {5, local(changes)}});
        call.manager(0x103d30d0, 0x103d20e0);
        c.set(0, Word(c.i8(local(prune))));
        call.record(c.r(0));
        if (c.r(0)) {
            c.set(3, training.address);
            call.manager(0x103d5c60, 0x103d20f4);
        }
    }
};

} // namespace cm::aot::training::detail
