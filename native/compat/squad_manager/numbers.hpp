#pragma once
#include "call.hpp"

namespace cm::aot::squad_manager {
inline void uses_numbers(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ae570, services);
    auto& c = call.cpu;
    const auto top = c.sp();
    const auto pool = c.r(31), message = c.r(30);
    const bool local =
        !s.memory.read_trace && !s.memory.date_observer && !guest::stack_frame_writes_observed(s.memory, top, 0x70);
    call.save<32>();
    call.spill(31);
    c.compare_logical(0, c.r(4), 0);
    c.set(31, c.toc(slot::text));
    call.spill(30);
    c.set(30, c.toc(slot::message));
    call.push(0x70);
    if (c.cr(0) & 2) {
        call.alert(c.r(31), c.r(30), {0x4b0, 0x40, 0x38, 0x104ae5ac});
        c.set(4, c.toc(slot::running));
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(4), c.r(0));
        return call.restore<30>(0x70);
    }
    const auto enabled = [&]() {
        c.set(4, c.u32(c.r(4) + Club::league));
        c.compare_logical(0, c.r(4), 0);
        if (!c.r(4)) return false;
        c.set(3, c.toc(slot::leagues));
        c.set(0, c.u32(c.r(4)));
        c.set(3, c.u32(c.r(3)));
        c.set(0, 4 * c.r(0));
        c.set(4, c.u32(c.r(3) + c.r(0)));
        c.compare_logical(0, c.r(4), 0);
        if (!c.r(4) || !call.numbers({c.r(4)})) return false;
        c.compare_logical(0, c.r(5), 0);
        if (!c.r(5)) return true;
        // A second requested competition uses the same table. Its entry
        // is dereferenced even when it is null.
        c.set(0, c.u32(c.r(5)));
        c.set(0, 4 * c.r(0));
        c.set(3, c.u32(c.r(3) + c.r(0)));
        return call.numbers({c.r(3)});
    };
    const auto result = enabled();
    // The non-null path makes no calls or stores after its prologue.
    // Keep every store and fault in order. Only callbacks can change
    // these saved words before their matching reads.
    if (!local) return call.restore<30>(0x70, result);
    c.set({{3, result}, {0, c.lr()}, {1, top}, {31, pool}, {30, message}});
    c.finish();
}

// Reading and writing a number both try the active contract first,
// then the alternate one. Only the reader filters by the player's role.
// A child can update the contract's club index during the parent lookup.
template <bool Writing> struct Contracts {
    Call& call;
    guest::Cpu& c;
    static constexpr unsigned person = Writing ? 25 : 27, club = person + 1, clubs = person + 2, manager = person + 3;
    static constexpr unsigned contract = Writing ? 30 : 31;
    bool matches(Word back) {
        c.set(3, c.u32(c.r(contract) + Contract::club));
        c.set(0, c.u32(c.r(club)));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        if (c.r(3) == c.r(0)) return true;
        c.set({{3, c.r(club)}, {4, 0}, {5, 1}});
        call.owned<try_modern_database>(0x100ce320, back);
        c.set(0, c.u32(c.r(contract) + Contract::club));
        c.set(4, c.u32(c.r(clubs)));
        c.set(0, c.r(0) * database::club_table::stride);
        c.set(0, c.r(4) + c.r(0));
        c.compare_logical(0, c.r(0), c.r(3));
        return c.r(0) == c.r(3);
    }
    bool find(bool alternate) {
        c.set(3, c.u32(c.r(manager)));
        if (!Writing || alternate) c.set(4, c.r(person));
        if (alternate)
            call.owned<try_modern_contract_manager>(0x10083110, Writing ? 0x104adf44 : 0x104adddc);
        else
            call.owned<try_modern_contract_manager>(0x10082f20, Writing ? 0x104adef0 : 0x104add78);
        c.set(contract, c.r(3));
        call.record(c.r(contract));
        if (!c.r(contract)) return false;
        if (!Writing && !alternate) {
            c.set(3, c.u8(c.r(person) + Person::role));
            call.owned<try_modern_database>(0x100c7a20, 0x104add88);
            if (!call.byte(3)) return false;
        }
        if (alternate) return matches(Writing ? 0x104adf6c : 0x104ade04);
        return matches(Writing ? 0x104adf18 : 0x104addb0);
    }
    bool find() { return find(false) || find(true); }
};
inline void get_number(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104add10, services);
    auto& c = call.cpu;
    call.save<27>();
    c.set(27, c.r(4));
    call.record(c.r(27));
    c.set(29, c.toc(database::club_table::base_slot));
    c.set(30, c.toc(slot::contracts));
    c.set(28, c.r(5));
    call.push(0x50);
    if (c.cr(0) & 2) return call.finish<27>(0x50, 0);
    c.compare_logical(0, c.r(28), 0);
    if (!c.r(28)) return call.finish<27>(0x50, 0);
    c.compare_logical(0, c.r(27), 0);
    if (c.r(27)) {
        c.set(3, c.toc(slot::people));
        c.set(4, c.u32(c.r(27)));
        c.set(0, c.u32(c.r(3)));
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
        if (std::int32_t(c.r(4)) >= std::int32_t(c.r(0))) {
            c.set(3, c.u32(c.r(27) + Person::player));
            return call.finish<27>(0x50, c.u8(c.r(3) + Person::number));
        }
    }
    const bool found = Contracts<false>{call, c}.find();
    call.finish<27>(0x50, found ? c.u8(c.r(31) + Contract::number) : 0);
}
inline void set_number(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ade40, services);
    auto& c = call.cpu;
    call.save<25>();
    c.set(25, c.r(4));
    call.record(c.r(25));
    c.set(27, c.toc(database::club_table::base_slot));
    c.set(28, c.toc(slot::contracts));
    c.set(26, c.r(5));
    c.set(29, c.toc(slot::message));
    c.set(31, c.r(6));
    c.set(30, c.toc(slot::text));
    call.push(0x80);
    if (!(c.cr(0) & 2)) {
        c.compare_logical(0, c.r(26), 0);
        if (c.r(26)) {
            const auto number = std::int8_t(c.r(31));
            c.set(0, Word(number));
            c.compare(0, number, -rules::maximum_number);
            if (number >= -rules::maximum_number) c.compare(0, number, rules::maximum_number);
            if (!rules::valid_number(number)) {
                call.alert(c.r(30), c.r(29), {0x332, 0x40, 0x38, 0x104adea8});
                c.set(3, c.toc(slot::running));
                c.set(0, 0);
                c.put8(c.r(3), c.r(0));
            } else if (Contracts<true>{call, c}.find()) {
                c.put8(c.r(30) + Contract::number, c.r(31));
            }
        }
    }
    call.finish<25>(0x80, c.r(3));
}
} // namespace cm::aot::squad_manager
