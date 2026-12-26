#pragma once
#include "layout.hpp"
#include "guest_abi.hpp"

namespace cm::aot::officials_manager {
inline Manager current(guest::Cpu& c) {
    return {c.u32(c.toc(-0x7428))};
}

inline void begin_day(guest::Cpu& c, Manager manager, Word back) {
    c.set(3, manager.at);
    c.call_in_place(entry::clear_duties, back);
}

// The vacancy decisions can replace the record array between queries.
// Bind each call to the current manager and the caller's latest row.
struct Grades {
    guest::Cpu& c;
    Manager manager;
    Official official;

    double average(Word back) const {
        invoke(entry::average_grade, back);
        return c.f(1);
    }
    std::int8_t last(Word back) const {
        invoke(entry::last_grade, back);
        return std::int8_t(c.r(3));
    }
    void reset(Word back) const { invoke(entry::reset_grades, back); }

private:
    void invoke(Word target, Word back) const {
        c.set({{3, manager.at}, {4, official.at}});
        c.call_in_place(target, back);
    }
};
} // namespace cm::aot::officials_manager
