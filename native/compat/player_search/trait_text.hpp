#pragma once
#include "phrases.hpp"

namespace cm::aot::player_search {
// The three lists each hold at most two 100-byte fragments. The
// generated sentences have their own 1000-byte buffers in the frame.
struct TraitText : Phrases {
    using Phrases::Phrases;
    static constexpr Word descriptions = 64, concerns = 264, strengths = 464;
    Word text(Word offset) const { return c.r(31) + offset; }
    Word dest() const { return c.r(23); }
    bool has(Word mask) { return bit(c.r(30), mask); }
    bool young(Int limit) { return below(keep(0, std::int8_t(c.r(22))), limit); }
    bool older() {
        const Int years = keep(0, std::int8_t(c.r(22)));
        c.compare(0, years, 25);
        return years > 25;
    }
    bool smallClub(Int limit) { return below(keep(0, std::int16_t(c.r(21))), limit); }

    void first(unsigned reg, Word list, Word label, Word back) {
        phrase(back, {at(list), text(label)});
        c.set(reg, 1);
    }
    void add(unsigned reg, Word list, Word label, Word back) {
        const Word offset = keep(0, Word(std::int8_t(c.r(reg))) * 100);
        phrase(back, {at(list) + offset, text(label)});
        c.set(reg, c.r(reg) + 1);
    }
    bool room(unsigned reg) { return below(keep(0, std::int8_t(c.r(reg))), 2); }

    void positives() {
        c.set(30, std::int16_t(c.r(3)));
        if (has(0x100)) {
            if (has(0x400)) first(27, descriptions, 0x4e87, 0x102ff608);
            else first(27, descriptions, 0x4eac, 0x102ff61c);
        } else if (has(0x400)) first(27, descriptions, 0x4ec9, 0x102ff638);
        if (has(0x200)) {
            if (has(4)) add(27, descriptions, 0x4ee3, 0x102ff664);
            else add(27, descriptions, 0x4f17, 0x102ff684);
        }
        if (has(0x1000)) {
            if (has(32)) first(29, strengths, 0x4f32, 0x102ff6a4);
            else first(29, strengths, 0x4f3e, 0x102ff6b8);
        } else if (has(32)) first(29, strengths, 0x4f4a, 0x102ff6d4);
        struct Choice { Word mask, label, back; };
        static constexpr Choice ordered[] = {
            {2, 0x4f60, 0x102ff700}, {1, 0x4f68, 0x102ff72c}, {4, 0x4f73, 0x102ff758},
            {8, 0x4f8e, 0x102ff784}, {16, 0x4f9c, 0x102ff7b0}, {64, 0x4fab, 0x102ff7dc},
            {128, 0x4fb4, 0x102ff808}
        };
        for (auto [mask, label, back] : ordered)
            if (has(mask) && room(29)) add(29, strengths, label, back);
    }

    void negatives() {
        c.set(30, std::int16_t(c.r(20)));
        if (has(2)) {
            if (smallClub(3250) && young(23)) first(28, concerns, 0x4fbc, 0x102ff83c);
            else if (smallClub(6250) && young(23)) first(28, concerns, 0x5008, 0x102ff868);
            else if (older()) first(28, concerns, 0x5063, 0x102ff888);
            else if (room(29)) add(29, strengths, 0x5089, 0x102ff8b0);
        }
        if (has(16) && !flag(c.r(28))) add(28, concerns, 0x509c, 0x102ff8dc);
        if (has(0x800) && !flag(c.r(28))) add(28, concerns, 0x50a1, 0x102ff908);
        if (has(32) && !flag(c.r(28))) add(28, concerns, 0x50ae, 0x102ff934);
        if (has(64) && room(28)) add(28, concerns, 0x50bd, 0x102ff960);
        if (has(4) && !flag(c.r(28))) {
            if (young(21)) add(28, concerns, 0x50cb, 0x102ff998);
            else add(28, concerns, 0x50f3, 0x102ff9b8);
        }
        if (has(8) && below(keep(3, std::int8_t(c.r(28))), 2)) {
            if (!flag(c.r(28))) add(28, concerns, 0x510d, 0x102ff9ec);
            else add(28, concerns, 0x5126, 0x102ffa04);
        }
    }

    int length(unsigned reg) {
        const Int n = keep(0, std::int8_t(c.r(reg)));
        c.compare(0, n, 1);
        if (n != 1) c.compare(0, n, n < 1 ? 0 : 3);
        return n;
    }
    void sentences() {
        const Word name = c.r(25), detail = at(descriptions);
        switch (length(27)) {
        case 2:
            c.set(20, detail + 100);
            phrase(0x102ffa48, {at(0x680), text(0x513f), name, detail, detail + 100});
            phrase(0x102ffa5c, {at(0x298), text(0x5193), detail, detail + 100});
            break;
        case 1:
            phrase(0x102ffa74, {at(0x680), text(0x51d5), name, detail});
            phrase(0x102ffa84, {at(0x298), text(0x520b), detail});
            break;
        default: c.put8(at(0x680), keep(0, 0)); break;
        }
        const Word good = at(strengths), bad = at(concerns);
        switch (length(29)) {
        case 2: phrase(0x102ffac8, {at(0xe50), text(0x522f), good, good + 100}); break;
        case 1: phrase(0x102ffadc, {at(0xe50), text(0x5297), good}); break;
        default: c.put8(at(0xe50), keep(0, 0)); break;
        }
        switch (length(28)) {
        case 2: phrase(0x102ffb20, {at(0xa68), text(0x52c4), bad, bad + 100}); break;
        case 1: phrase(0x102ffb34, {at(0xa68), text(0x5328), bad}); break;
        default: c.put8(at(0xa68), keep(0, 0)); break;
        }
    }
    void combine() {
        const Word subject = c.r(24), name = c.r(25);
        const Word good = at(0xe50), bad = at(0xa68);
        if (flag(c.r(29)) && !flag(c.r(28))) {
            if (flag(c.r(27))) {
                c.put32(at(56), keep(0, at(0x298)));
                phrase(0x102ffb84, {dest(), text(0x5355), 100, 100, 100, subject, name, good});
            } else phrase(0x102ffba4, {dest(), text(0x5437), 100, 100, name, good});
        } else if (flag(c.r(29)) && flag(c.r(28))) {
            if (flag(c.r(27))) {
                c.put32(at(56), subject);
                c.set({{0, at(0x298)}, {3, dest()}, {8, name}});
                c.put32(at(60), c.r(0));
                phrase(0x102ffbf0, {dest(), text(0x54a7), 100, 100, 100, name, good, bad});
            } else {
                c.set({{3, good}, {0, bad}});
                c.put32(at(56), good);
                c.set({{3, dest()}, {9, subject}, {10, name}});
                c.put32(at(60), bad);
                // The caller leaves the extra signed argument in r26.
                phrase(0x102ffc28, {dest(), text(0x55d8), 100, 100, 100, Word(std::int8_t(c.r(26))), subject, name});
            }
        } else if (flag(c.r(28))) {
            if (flag(c.r(27))) phrase(0x102ffc50, {dest(), text(0x56b2), at(0x680), bad});
            else phrase(0x102ffc68, {dest(), text(0x5750), subject, bad});
        } else if (flag(c.r(27))) phrase(0x102ffc84, {dest(), text(0x57b8), at(0x680)});
        else c.put8(dest(), keep(0, 0));
    }
    void render() {
        if (!half(c.r(3)) && !half(c.r(20))) {
            c.put8(dest(), keep(0, 0));
            return;
        }
        positives();
        negatives();
        sentences();
        combine();
    }
};

inline void formatTraits(State& s, Port* port) {
    TraitText f(s, 0x102ff590, port);
    auto& c = f.c;
    f.save<20>();
    const Word destination = f.keep(23, c.r(7));
    f.record(destination);
    f.load(31, -0x5078);
    c.set({{20, c.r(4)}, {21, c.r(5)}, {22, c.r(6)}, {24, c.r(8)}, {25, c.r(9)}, {29, 0}, {28, 0}, {27, 0}});
    f.push(0x1270);
    if (destination) f.render();
    f.finish<20>(0x1270, c.r(3));
}
} // namespace cm::aot::player_search
