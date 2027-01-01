#pragma once
#include "assessment.hpp"

namespace cm::aot::player_search {
struct Traits : Search {
    using Search::Search;
    Word person() const { return c.r(31); }
    Word scout() const { return c.r(30); }
    Word player() { return keep(3, c.u32(person() + 20)); }

    Int bias() {
        const Word ability = invoke<0x100d2a80>(0x102fee60, {scout(), 5});
        c.set(4, 0x88890000);
        const Word id = keep(0, c.u32(person()));
        const Int margin = keep(5, std::int8_t(30 - ability));
        const Word product = high(0x88888889, id) + id;
        carry(product, 4);
        const Int bucket = keep(3, Int(id) % 30);
        c.compare(0, margin, bucket);
        if (margin < bucket) return Int(keep(4, 0));

        const Word reduced = high(0x92492493, id) + id;
        carry(reduced, 2);
        const Int offset = keep(5, margin % 8);
        const Int value = keep(4, std::int8_t(offset + Int(id) % 7 - 3));
        const Int remainder = keep(0, value % 2);
        c.set(3, Word(value) >> 31);
        record(remainder);
        if (remainder) return Int(keep(4, std::int8_t(keep(0, -value))));
        return value;
    }

    void note(Word mask, Word bit, Word back) {
        if (!flag(invoke<0x102ff390>(back, {scout(), person()}))) return;
        const Word previous = keep(0, c.i16(mask));
        c.put16(mask, keep(0, previous | bit));
    }
    void highTrait(Word field, Word bit, Word back, bool shared = false) {
        const Word raw = keep(shared ? 0 : 5, c.u8(field));
        const Int skill = keep(0, std::int8_t(raw));
        const Int threshold = c.r(27);
        c.compare(0, skill, threshold);
        if (skill <= threshold) return;
        // Both of these flags test their own field, then pass the
        // same staff attribute to the assessment, reloaded each time.
        if (shared) c.set(5, c.u8(person() + 100));
        note(c.r(25), bit, back);
    }
    void lowTrait(Word field, Word bit, Word back, bool first = false) {
        const Word raw = keep(5, c.u8(field));
        if (first) c.set(0, c.r(28) + 6);
        const Int threshold = c.r(first ? 0 : 27);
        const Int skill = keep(first ? 3 : 0, std::int8_t(raw));
        c.compare(0, skill, threshold);
        if (skill < threshold) note(c.r(29), bit, back);
    }
    void outfield(Word offset, Word bit, Word back) {
        const Word data = player();
        const Word goalkeeper = keep(0, c.u8(data + 15));
        c.compare(0, goalkeeper, 20);
        if (goalkeeper != 20) highTrait(data + offset, bit, back);
    }
    void strengths(Word data, Int adjustment) {
        const Word first = keep(5, c.u8(data + 47));
        const Int top = adjustment + 14;
        c.set({{28, Word(adjustment)}, {27, Word(top)}});
        const Int initial = keep(0, std::int8_t(first));
        c.compare(0, initial, top);
        if (initial > top) note(c.r(25), 1, 0x102fef38);

        const Word current = player();
        const Int special = keep(0, adjustment + 15);
        const Int next = keep(3, std::int8_t(keep(5, c.u8(current + 33))));
        c.compare(0, next, special);
        if (next > special) note(c.r(25), 0x1000, 0x102fef70);
        highTrait(person() + 101, 2, 0x102fefa0);
        highTrait(person() + 102, 4, 0x102fefd0);
        highTrait(person() + 100, 8, 0x102ff000);
        highTrait(player() + 68, 16, 0x102ff038, true);
        highTrait(person() + 103, 32, 0x102ff06c, true);
        highTrait(person() + 105, 64, 0x102ff09c);
        highTrait(player() + 32, 128, 0x102ff0d0);
        outfield(34, 0x100, 0x102ff110);
        outfield(41, 0x400, 0x102ff150);
        outfield(56, 0x200, 0x102ff190);
    }
    void weaknesses() {
        const Word id = keep(0, c.u32(person()));
        const Word cell = load(4, -0x7b9c);
        const Word offset = keep(3, id * 100);
        const Word table = keep(4, c.u32(cell));
        const Word at = keep(0, offset + 12);
        const Word active = keep(0, (c.u8(table + at) >> 1) & 1);
        record(active);
        if (!active) {
            c.set({{0, 0}, {3, 1}});
            c.put16(c.r(29), 0);
            return;
        }
        const Int reputation = keep(0, c.i16(c.r(26) + 492));
        c.compare(0, reputation, 4750);
        if (reputation < 4750) lowTrait(person() + 101, 2, 0x102ff200, true);
        const Word current = player();
        c.set(27, c.r(28) + 6);
        lowTrait(current + 33, 0x800, 0x102ff238);
        lowTrait(person() + 102, 4, 0x102ff268);
        lowTrait(person() + 100, 8, 0x102ff298);
        lowTrait(player() + 68, 16, 0x102ff2cc);
        lowTrait(person() + 103, 32, 0x102ff2fc);
        lowTrait(person() + 105, 64, 0x102ff32c);
        lowTrait(player() + 32, 128, 0x102ff360);
    }
};

inline void assessTraits(State& s, Port* port) {
    Traits f(s, 0x102fede0, port);
    auto& c = f.c;
    f.save<25>();
    c.set({{30, c.r(4)}, {31, c.r(3)}, {25, c.r(5)}, {29, c.r(6)}});
    f.push(0x60);
    const Word club = f.keep(26, c.u32(f.scout() + 36));
    const bool employed = f.present(club);
    c.set(0, 0);
    if (!employed) c.set(3, 0);
    c.put16(c.r(25), 0);
    c.put16(c.r(29), 0);
    const auto done = [&](bool ok) { f.finish<25>(0x60, ok); };
    if (!employed) return done(false);
    const auto language = [&](Word back, Int match) {
        const Int value = f.keep(0, std::int8_t(f.invoke<0x10727880>(back)));
        c.compare(0, value, match);
        return value == match;
    };
    if (language(0x102fee30, 4) || language(0x102fee40, 5)) return done(true);
    const Int adjustment = f.bias();
    const Word data = f.player();
    if (!f.present(data)) return done(false);
    f.strengths(data, adjustment);
    f.weaknesses();
    done(true);
}
} // namespace cm::aot::player_search
