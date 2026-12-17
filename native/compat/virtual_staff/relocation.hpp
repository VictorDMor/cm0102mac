#pragma once
#include "call.hpp"
#include "contract_manager_adapter.hpp"
#include "records.hpp"
#include "engine/virtual_staff/positions.hpp"
#include "engine/virtual_staff/pool.hpp"

namespace cm::aot::virtual_staff {
static_assert(generated_squads::slot_first == rules::block(-2, true, true).offset);
static_assert(slot_records == rules::side_size * 2);

// Assignment leaves the three padding bytes of each date intact, as
// well as the final two bytes of each record. Copy forward in field
// order, including when the two guest records overlap.
inline void copy_person(Call& call) {
    auto& c = call.cpu;
    c.set(26, c.u32(c.r(22)));
    const Person source{c.r(26)};
    c.set(3, c.sp() + 0x38);
    c.set(4, c.u32(c.r(29)));
    c.set(0, c.u32(source.address));
    c.set({{5, source.address + Person::dates}, {27, c.r(4) + c.r(25)}});
    const Person dest{c.r(27)};
    c.put32(dest.address, c.r(0));
    c.set(4, dest.address + Person::dates);
    for (Word i = 4; i < Person::dates; i += 4) {
        c.set(0, c.u32(source.address + i));
        c.put32(dest.address + i, c.r(0));
    }
    for (Word i = 0; i < Person::tail - Person::dates; i += 8) {
        if (i)
            c.set({{3, c.sp() + 0x38 + i},
                   {4, dest.address + Person::dates + i},
                   {5, source.address + Person::dates + i}});
        call.owned<try_modern_contract_manager>(0x10082c10, 0x1043211c + 2 * i);
    }
    c.set(0, Word(c.i16(source.address + Person::tail)));
    c.put16(dest.address + Person::tail, c.r(0));
    for (Word i = Person::tail + 2; i < Person::bytes - 2; ++i) {
        c.set(0, c.u8(source.address + i));
        c.put8(dest.address + i, c.r(0));
    }
    // A table pointer can change during the copy or the ID store.
    c.set(3, c.u32(c.r(29)));
    c.put32(c.r(3) + c.r(25), c.r(20));
    c.set(0, c.u32(c.r(29)) + c.r(25));
    c.put32(c.r(22), c.r(0));
}

inline void copy_attributes(Call& call) {
    auto& c = call.cpu;
    c.set(3, c.u32(c.r(22)));
    c.set(0, c.u32(c.r(28)));
    c.set(4, Person{c.r(3)}.attributes(c));
    c.set(3, c.r(0) + c.r(24));
    const Attributes source{c.r(4)}, dest{c.r(3)};
    const auto next = [&]() {
        c.set({{0, c.r(25) + Person::player}, {25, c.r(25) + Person::bytes}, {20, c.r(20) + 1}});
    };
    if (const auto* copied = dest.copy_from(c, source)) {
        next();
        c.set(5, copied[Attributes::payload - 2]);
        c.set(4, copied[Attributes::payload - 1]);
    } else {
        c.set(0, c.u32(source.address));
        c.put32(dest.address, c.r(0));
        for (Word i = 4; i < 14; i += 2) {
            c.set(0, Word(c.i16(source.address + i)));
            c.put16(dest.address + i, c.r(0));
        }
        for (Word i = 14; i < 0x25; ++i) {
            c.set(0, c.u8(source.address + i));
            c.put8(dest.address + i, c.r(0));
        }
        c.set(5, c.u8(source.address + 0x25));
        next();
        c.put8(dest.address + 0x25, c.r(5));
        for (Word i = 0x26; i < Attributes::bytes - 3; ++i) {
            c.set(5, c.u8(source.address + i));
            c.put8(dest.address + i, c.r(5));
        }
        c.set(4, c.u8(source.address + Attributes::bytes - 3));
        c.put8(dest.address + Attributes::bytes - 3, c.r(4));
    }
    c.set(3, c.u32(c.r(28)));
    c.put32(c.r(3) + c.r(24), c.r(21));
    c.set(21, c.r(21) + 1);
    c.set(4, c.u32(c.r(28)));
    c.set(3, c.u32(c.r(29)));
    c.set({{4, c.r(4) + c.r(24)}, {24, c.r(24) + Attributes::bytes}});
    c.put32(c.r(3) + c.r(0), c.r(4));
}

inline void relocate(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10432000, services);
    auto& c = call.cpu;
    call.save<19>();
    c.set({{20, c.r(5)}, {21, c.r(6)}, {19, c.r(4)}});
    c.set(28, c.toc(-0x7b38));
    c.set(25, c.r(20) * Person::bytes);
    c.set(29, c.toc(-0x7be0));
    c.set(30, c.toc(slot::tactics));
    c.set(23, 0);
    c.set(31, c.toc(slot::people));
    c.set({{22, c.r(19) + generated_squads::squad_list}, {24, c.r(21) * Attributes::bytes}});
    call.push(0xa0);
    for (Word i = 0;; ++i) {
        s.step(0x1043242c);
        c.set(0, i);
        c.compare(0, std::int32_t(i), rules::squad_places);
        if (i == rules::squad_places) break;
        if (call.temporary(c.r(22))) {
            const auto distance = c.r(3) - c.r(20);
            c.set(0, distance);
            c.compare(0, std::int32_t(distance), rules::side_size);
            if (!rules::move_required(distance)) break;
            call.detach(c.r(19), c.r(22), 0x10432080);
            copy_person(call);
            copy_attributes(call);
        }
        c.set({{23, i + 1}, {22, c.r(22) + 4}});
    }
    call.finish<19>(0xa0, c.r(3));
}
} // namespace cm::aot::virtual_staff
