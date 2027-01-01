#pragma once
#include "match_text.hpp"

namespace cm::aot::player_search {
struct PlayerText : MatchText {
    using MatchText::MatchText;
    struct Comment { Word start, employed, free; };
    static constexpr Comment comments[] = {
        {0x102fc944, 0x40dd, 0x415d}, {0x102fc9d0, 0x41ca, 0x425a},
        {0x102fcaf0, 0x43ee, 0x4468}, {0x102fcb7c, 0x44cf, 0x4559},
        {0x102fcc08, 0x45d0, 0x4653}, {0x102fcc94, 0x46c3, 0x4749},
        {0x102fcd20, 0x47bc, 0x4848}, {0x102fcdac, 0x48c1, 0x495b},
        {0x102fce38, 0x49e2, 0x4a67}, {0x102fcebc, 0x4ad9, 0x4b65}
    };
    const Comment& comment() {
        // The second potential-five test in the original is shadowed
        // by the first. No call or register change separates them.
        for (Word i = 0; i < 9; ++i)
            if (equal(c.r(24 - i % 2), 5 - i / 2)) return comments[i];
        return comments[9];
    }
    void estimate() {
        const auto [start, employed, free] = comment();
        if (validId(c.r(29))) {
            const Word offset = keep(8, c.r(29) * 584);
            const Word table = keep(9, c.u32(c.r(27)));
            c.set({{4, position()}, {3, playerName()}, {6, table + offset}, {5, Word(std::int8_t(c.r(13)))}});
            const Word type = keep(7, c.u8(table + offset + 578));
            c.set({{0, table + offset + 494}, {6, c.r(5)}});
            c.put32(slot(0), position());
            c.set({{7, Word(std::int8_t(type))}, {10, c.r(25)}, {4, pool(employed)}});
            c.put32(slot(1), playerName());
            c.set({{8, c.r(7)}, {3, sentence()}, {9, author()}});
            c.put32(slot(2), c.r(0));
            phrase(start + 88, {});
        } else {
            const Word type = std::int8_t(c.r(13));
            phrase(start + 128, {sentence(), pool(free), type, type, author(), c.r(25), position(), playerName()});
        }
    }
    void description() {
        const Word detail = at(0x7e8);
        if (!equal(c.r(29), -1) && (half(c.i16(at(0x11ac))) || half(c.r(16)))) {
            const Word offset = keep(0, c.r(29) * 584);
            const Word clubs = keep(5, c.u32(c.r(27)));
            c.set(3, c.i16(at(0x11ac)));
            c.set({{4, c.r(16)}, {6, c.r(25)}, {5, clubs + offset}});
            c.set(5, c.i16(clubs + offset + 492));
            c.set({{7, detail}, {8, authorShort()}, {9, playerShort()}});
            invoke<0x102ff590>(0x102fcf84);
            if (flag(c.u8(detail))) invoke<0x1077b720>(0x102fcfa4, {buffer(), pool(0x4bde), sentence(), detail});
            else invoke<0x1077b720>(0x102fcfb8, {buffer(), pool(0x4be5), sentence()});
        } else invoke<0x1077b720>(0x102fcfcc, {buffer(), pool(0x4be5), sentence()});
        insert(0x102fcfd8);
        if (validId(c.r(29))) {
            const Word offset = keep(0, c.r(29) * 584);
            const Word table = keep(4, c.u32(c.r(27)));
            invoke<0x1074bab0>(0x102fcffc, {output(), table + offset + 494, 0x7d5, table + offset});
        }
    }
    bool also(Word nation, int slot) {
        return equal(keep(0, c.u32(load(4, slot))), nation);
    }
    void otherNation() {
        const Word id = keep(0, c.u32(player() + 12));
        const Word cell = employees();
        const Word offset = keep(0, id * 112);
        const Word first = load(4, -0x7a10);
        const Word base = keep(3, c.u32(cell));
        const Word home = keep(4, c.u32(first));
        const Word person = keep(3, base + offset);
        const Word nation = keep(3, c.u32(person + 16));
        const Word number = keep(5, c.u32(nation + 104));
        if (equal(home, number) || also(number, -0x757c) || also(number, -0x7a1c) || also(number, -0x7578))
            phrase(0x102fd0e0, {at(224), pool(0x4ce1), pool(0x4d0a)});
        else invoke<0x10168a00>(0x102fd0f4, {nation, at(224), 200, 21});
        phrase(0x102fd110, {buffer(), pool(0x4d0b), 100, 100, playerShort(), at(224)});
    }
    void eligibility() {
        const Word status = keep(0, c.u8(at(0x11ae)));
        if (equal(status, 2)) otherNation();
        else if (status < 2 && !below(status, 1)) {
            if (flag(c.u8(at(0x11af)))) phrase(0x102fd030, {buffer(), pool(0x4be8)});
            else if (highlyRated() || equal(c.r(23), 5) || equal(c.r(23), 4))
                phrase(0x102fd060, {buffer(), pool(0x4c3a)});
            else phrase(0x102fd070, {buffer(), pool(0x4c94)});
        } else {
            const Word text = buffer();
            c.put8(text, keep(0, 0));
        }
        if (flag(c.u8(buffer()))) {
            const Word label = load(4, -0x7bb8);
            invoke<0x1074b960>(0x102fd13c, {output(), label});
        }
    }
    bool run() {
        if (!enter()) return false;
        read();
        if (flag(c.u8(at(0x121f)))) {
            prepare();
            if (flag(c.r(20))) match();
            else {
                estimate();
                description();
            }
            eligibility();
            people();
        } else headline();
        return true;
    }
};

inline void formatPlayer(State& s, Port* port) {
    PlayerText f(s, 0x102f9580, port);
    const bool ok = f.run();
    f.finish<13>(0x1200, ok);
}
} // namespace cm::aot::player_search
