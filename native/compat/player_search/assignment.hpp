#pragma once
#include "lifetime.hpp"

namespace cm::aot::player_search {
struct Setup : Search {
    using Search::Search;

    void alert(Word line, Word split, Word name = 0x40, Word suffix = 0x38, unsigned pool = 31, unsigned text = 30) {
        const Word path = c.sp() + name, extension = c.sp() + suffix;
        invoke<0x10739890>(split, {c.r(pool), 0, 0, path, extension});
        const Word label = invoke<0x10768810>(split + 4);
        invoke<0x1077b720>(split + 0x20, {c.r(text), c.r(pool) + 18, label, path, extension, line});
        invoke<0x10769b60>(split + 0x30, {c.r(pool) + 31, c.r(text), 0});
    }
    // Matching a stored identity can change the staff table and ID.
    // Some callers retain the resolved address in a nonvolatile register.
    Word resolve(Assignment assignment, Word staff, Word back, unsigned dest) {
        const Int id = keep(0, c.u32(assignment.person()));
        c.compare(0, id, -1);
        if (id < 0) return keep(dest, 0);
        const Word offset = keep(0, Word(id) * 112);
        const Word table = keep(3, c.u32(staff));
        c.set(4, c.u32(assignment.identity()));
        c.set(7, assignment.birth());
        c.set(5, c.u32(assignment.identity() + 4));
        c.set(6, c.u32(assignment.identity() + 8));
        if (!flag(invoke<0x100cbde0>(back, {table + offset}))) return keep(dest, 0);
        const Word current = keep(0, c.u32(assignment.person()));
        const Word base = keep(3, c.u32(staff));
        return keep(dest, base + keep(0, current * 112));
    }

    void reject(Word running) {
        c.set({{0, 0}, {3, 0}});
        c.put8(running, 0);
    }
};

inline void setScout(State& s, Port* port) {
    Setup f(s, 0x102eb9b0, port);
    auto& c = f.c;
    const Assignment assignment{c.r(3)};
    const Word person = c.r(4);
    f.save<32>();
    f.spill(31);
    c.compare_logical(0, person, 0);
    f.load(31, -0x5078);
    f.spill(30);
    f.load(30, -0x7ba8);
    f.spill(29);
    const Word running = f.load(29, -0x7bac);
    f.push(0xa0);
    if (!person) {
        f.alert(176, 0x102eb9f4, 0x68, 0x40);
        f.reject(running);
    } else {
        // Only the final sixteen staff IDs qualify. No upper bound.
        const Word count = f.load(5, -0x7be4);
        const Int id = f.keep(6, c.u32(person));
        const Int minimum = f.keep(0, f.keep(4, c.u32(count)) - 16);
        c.compare(0, id, minimum);
        if (id < minimum) {
            f.alert(183, 0x102eba64, 0x48);
            f.reject(running);
        } else {
            c.put32(assignment.scout(), id);
            c.set(3, 1);
        }
    }
    f.restore<29>(0xa0);
}

template<bool slot> void setOption(State& s, Port* port) {
    Setup f(s, slot ? 0x102ebad0 : 0x102ebb80, port);
    auto& c = f.c;
    const Assignment assignment{c.r(3)};
    const Int value = std::int8_t(c.r(4));
    f.save<32>();
    f.spill(31);
    f.load(31, -0x5078);
    f.spill(30);
    f.load(30, -0x7ba8);
    f.save_link();
    c.set(0, value);
    if constexpr (slot) f.record(value);
    else c.compare(0, value, 1);
    f.allocate_frame(0x70);
    bool valid;
    if constexpr (slot) {
        if (value >= 0) c.compare(0, value, 9);
        valid = value >= 0 && value <= 9;
    } else {
        for (Int scope = 2; scope <= 4 && value != scope - 1; ++scope) c.compare(0, value, scope);
        valid = value >= 1 && value <= 4;
    }
    if (!valid) {
        f.alert(slot ? 206 : 229, slot ? 0x102ebb18 : 0x102ebbd8);
        f.reject(f.load(4, -0x7bac));
    } else {
        c.put8(slot ? assignment.slot() : assignment.scope(), value);
        c.set(3, 1);
    }
    f.restore<30>(0x70);
}

inline void scoutName(State& s, Port* port) {
    Search f(s, 0x102ebc40, port);
    auto& c = f.c;
    const Assignment assignment{c.r(3)};
    Word person = c.r(4);
    f.save<32>();
    c.compare_logical(0, person, 0);
    f.save_link();
    c.set(5, assignment.base);
    f.allocate_frame(0x40);
    const bool lookup = !person;
    if (lookup) {
        const Word id = f.keep(0, c.u32(assignment.scout()));
        c.set(4, assignment.name());
        const Word staff = f.load(3, -0x7be0);
        const Word offset = id * 112;
        c.set({{5, 201}, {0, offset}, {6, 1}});
        person = c.u32(staff) + offset;
    }
    f.invoke<0x100caeb0>(lookup ? 0x102ebc7c : 0x102ebc94, {person, assignment.name(), 201, 1});
    f.restore<32>(0x40, 1);
}

// The human manager table holds the same field as setup and its
// confirmation dialog. The caller supplies the optional staff in r4.
inline void storePassword(State& s, Port* port) {
    Setup f(s, 0x102ebcb0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word manager = f.load(5, -0x7a54);
    f.spill(30);
    f.load(30, -0x7ba8);
    f.spill(29);
    const Assignment assignment{f.keep(29, c.r(3))};
    f.load(31, -0x5078);
    f.push(0x70);
    const Word password = f.invoke<0x10148eb0>(0x102ebce0, {c.u32(manager)});
    if (!f.present(password) || !f.flag(c.u8(password))) {
        f.alert(300, 0x102ebd0c);
        f.reject(f.load(4, -0x7bac));
    } else {
        f.invoke<0x1077dbf0>(0x102ebd5c, {assignment.password(), password});
        c.set(3, 1);
    }
    f.restore<29>(0x70);
}

inline void setSubject(State& s, Port* port) {
    Search f(s, 0x102ebd80, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word person = f.keep(31, c.r(4));
    f.spill(30);
    const Assignment assignment{f.keep(30, c.r(3))};
    f.push(0x40);
    const Word previous = f.invoke<0x102ebe00>(0x102ebda0);
    c.compare_logical(0, person, previous);
    if (person != previous) {
        if (f.present(person)) f.invoke<0x1030d6e0>(0x102ebdc4, {person, assignment.identity()});
        else c.put32(assignment.person(), f.keep(0, -1));
        c.set({{0, Word(-1)}, {3, 1}});
        c.put32(assignment.base + 0x190, -1);
        c.put8(assignment.base + 0x198, -1);
        c.put32(assignment.base + 0x19c, -1);
    }
    f.restore<30>(0x40, 1);
}

inline void subject(State& s, Port* port) {
    Setup f(s, 0x102ebe00, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word staff = f.load(31, -0x7be0);
    f.spill(30);
    const Assignment assignment{f.keep(30, c.r(3))};
    f.push(0x40);
    f.restore<30>(0x40, f.resolve(assignment, staff, 0x102ebe48, 3));
}
} // namespace cm::aot::player_search
