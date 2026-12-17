#pragma once
#include "call.hpp"
#include "engine/key_nation/schedule.hpp"

namespace cm::aot::key_nation::seeding {
// Each row has its own constructor descriptor. Some also reference one
// or two competition definitions. Resolve the IDs from their live cells,
// since the active database supplies both the tables and their indices.
struct Binding {
    Word opened;
    int subject = 0, primary = 0, secondary = 0;
};
inline constexpr auto bindings = std::to_array<Binding>({
    {0x1019025c},
    {0x101902f4},
    {0x10190370},
    {0x10190424, -0x7a70, -0x7a30}, // Europe
    {0x101904f0, -0x6b98, -0x68f8},
    {0x101905b8, -0x6b9c, -0x6820},
    {0x10190680, -0x6b94},
    {0x10190730, -0x7970},
    {0x101907e0, -0x7508}, // Argentina
    {0x10190890, -0x7650},
    {0x10190940, -0x7510, -0x68cc},
    {0x10190a10, -0x7b68, -0x6b84},
    {0x10190ae0, -0x7590, -0x6a38},
    {0x10190ba8, -0x750c, -0x68d4},
    {0x10190c70, -0x7a10, -0x6918, -0x691c}, // England
    {0x10190d58, -0x7594, -0x6988},
    {0x10190e2c, -0x7a00, -0x68d8, -0x68dc},
    {0x10190f08, -0x7af4, -0x68e0},
    {0x10190fd0, -0x7598, -0x6a18},
    {0x10191098, -0x7a28, -0x68e4},
    {0x10191160, -0x7574, -0x69e4},
    {0x10191228, -0x7a14, -0x68e8},
    {0x101912f8, -0x7a24}, // Japan
    {0x101913a8, -0x7578, -0x6a5c},
    {0x10191478, -0x7504, -0x6900},
    {0x10191548, -0x75a8, -0x6a04},
    {0x10191610, -0x79fc, -0x6908},
    {0x101916e0, -0x758c, -0x6ad0},
    {0x101917b0, -0x7a1c, -0x6928}, // Scotland
    {0x10191878, -0x7a18, -0x690c},
    {0x10191948, -0x7514, -0x6914},
    {0x10191a18, -0x75b0, -0x6a94},
    {0x10191ae8, -0x7a20},
    {0x10191ba0, -0x757c, -0x6af0},
});
static_assert(bindings.size() == rules::count);
inline constexpr unsigned first_region = 3, first_nation = 8;
inline constexpr Word definition_size = 0x6c, region_size = 0xc8;

// The constructor uses a distinct stack date for each call. The year
// pointer is held across calls, but its value is read again each time.
struct Row {
    Call& call;
    guest::Cpu& c;
    unsigned index;
    const rules::Schedule& dates = rules::schedule(index);
    const Binding& binding = bindings[index];
    Word offset = index * Calendar::bytes;
    Word scratch = 0x350 - 8 * (2 * index + (index > 2 ? index - 2 : 0));
    int constructor() const { return -0x643c - 4 * int(index); }
    Word base() const { return c.r(30) + offset; }
    Word first() const { return c.sp() + scratch; }
    Word last() const { return first() - 8; }
    Word closed() const {
        if (index == 0) return binding.opened + 0x3c;
        return binding.opened + (dates.closing.next_year ? 0x38 : 0x30);
    }
    void construct(Word back) const { call.owned<try_modern_date>(0x107156f0, back); }

    // The winter and summer seasons store the same fields, in different
    // orders. A read of the year can observe the intervening writes.
    void closing() const {
        const auto& end = dates.closing;
        if (end.next_year) {
            c.set(0, c.u16(first() + 2));
            c.set(3, last());
            c.set(8, c.u8(first() + 4));
            c.set(4, end.day);
            c.put16(c.r(25) + offset, c.r(0));
            c.set(5, Word(end.month));
            c.set(0, Word(c.i16(first())));
            c.set(7, Word(end.weekday));
            c.set(6, c.u16(c.r(28)));
            c.put16(c.r(24) + offset, c.r(0));
            c.set(0, c.r(6) + 1);
            c.put8(c.r(23) + offset, c.r(8));
            c.set(6, end.year(c.r(6)));
        } else {
            c.set(5, c.u16(first() + 2));
            c.set(3, last());
            c.set(8, Word(c.i16(first())));
            c.set(4, end.day);
            c.put16(c.r(25) + offset, c.r(5));
            c.set(5, Word(end.month));
            c.set(0, c.u8(first() + 4));
            c.set(7, Word(end.weekday));
            c.put16(c.r(24) + offset, c.r(8));
            c.set(6, c.u16(c.r(28)));
            c.put8(c.r(23) + offset, c.r(0));
        }
        construct(closed());
    }
    void changeover() const {
        const auto& change = dates.changeover;
        c.set(4, c.u16(last() + 2));
        c.set(0, dates.split_year);
        c.set(7, Word(c.i16(last())));
        c.set(3, last() - 8);
        c.put16(c.r(22) + offset, c.r(4));
        c.set(4, change.day);
        c.set(8, c.u8(last() + 4));
        c.set(5, Word(change.month));
        c.put16(c.r(21) + offset, c.r(7));
        c.set({{6, rules::Schedule::reference_year}, {7, Word(change.weekday)}});
        c.put8(c.r(20) + offset, c.r(8));
        c.put8(c.r(19) + offset, c.r(0));
        construct(closed() + 0x38);
    }
};
} // namespace cm::aot::key_nation::seeding
