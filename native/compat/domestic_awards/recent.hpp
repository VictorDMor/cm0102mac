#pragma once
#include "group.hpp"
#include "comp_util_adapter.hpp"

namespace cm::aot::domestic_awards {
// Position in the country's own award array. England and Italy test
// their extra divisions only after checking the unconditional ones.
struct TeamSlots {
    Word entry, back;
    unsigned count, unconditional;
    std::array<unsigned, 14> positions;
};
inline constexpr TeamSlots argentinaTeam{0x10435b40, 0x10435b78, 2, 2, {0, 1}};
inline constexpr TeamSlots belgiumTeam{0x1043a7e0, 0x1043a824, 3, 3, {2, 6, 9}};
inline constexpr TeamSlots brazilTeam{0x1043c8a0, 0x1043c968, 14, 14, {0, 5, 10, 14, 18, 22, 26, 30, 34, 38, 42, 46, 50, 54}};
inline constexpr TeamSlots denmarkTeam{0x1043d100, 0x1043d144, 3, 3, {1, 4, 7}};
inline constexpr TeamSlots englandTeam{0x1043e530, 0x1043e59c, 5, 4, {2, 8, 14, 20, 26}};
inline constexpr TeamSlots franceTeam{0x1043f2f0, 0x1043f334, 3, 3, {6, 11, 16}};
inline constexpr TeamSlots germanyTeam{0x1043fdf0, 0x1043fe28, 2, 2, {6, 10}};
inline constexpr TeamSlots hollandTeam{0x104405d0, 0x10440608, 2, 2, {3, 7}};
inline constexpr TeamSlots italyTeam{0x10442200, 0x10442284, 7, 4, {0, 10, 15, 20, 25, 30, 35}};
inline constexpr TeamSlots japanTeam{0x104428d0, 0x10442908, 2, 2, {4, 6}};
inline constexpr TeamSlots norwayTeam{0x10447aa0, 0x10447ad8, 2, 2, {5, 8}};
inline constexpr TeamSlots portugalTeam{0x10448350, 0x10448388, 2, 2, {0, 6}};
inline constexpr TeamSlots scotlandTeam{0x104496b0, 0x10449700, 4, 4, {3, 9, 15, 21}};
inline constexpr TeamSlots spainTeam{0x10449d90, 0x10449dc8, 2, 2, {2, 5}};
inline constexpr TeamSlots swedenTeam{0x1044a580, 0x1044a5b8, 2, 2, {7, 9}};

inline constexpr TeamSlots australiaTeam{0x106ae840, 0x106ae86c, 1, 1, {0}};
inline constexpr TeamSlots croatiaTeam{0x106aef00, 0x106aef44, 3, 3, {0, 3, 6}};
inline constexpr TeamSlots finlandTeam{0x106afa20, 0x106afa58, 2, 2, {8, 13}};
inline constexpr TeamSlots greeceTeam{0x106b0180, 0x106b01b8, 2, 2, {2, 6}};
inline constexpr TeamSlots irelandTeam{0x106b0ee0, 0x106b0f18, 2, 2, {4, 11}};
inline constexpr TeamSlots northernIrelandTeam{0x106b19c0, 0x106b19f8, 2, 2, {1, 7}};
inline constexpr TeamSlots oldFinlandTeam{0x106b22c0, 0x106b22f8, 2, 2, {7, 10}};
inline constexpr TeamSlots oldFranceTeam{0x106b2ce0, 0x106b2d18, 2, 2, {6, 10}};
inline constexpr TeamSlots oldIrelandTeam{0x106b3f70, 0x106b3fa8, 2, 2, {3, 10}};
inline constexpr TeamSlots polandTeam{0x106b4790, 0x106b47c8, 2, 2, {0, 5}};
inline constexpr TeamSlots russiaTeam{0x106b4d50, 0x106b4d88, 2, 2, {1, 4}};
inline constexpr TeamSlots turkeyTeam{0x106b53d0, 0x106b5408, 2, 2, {2, 4}};
inline constexpr TeamSlots walesTeam{0x106b5af0, 0x106b5b1c, 1, 1, {0}};

template<const TeamSlots& slots> void recent(State& s, Port* port) {
    Call call(s, slots.entry, port);
    auto& c = call.cpu;
    const Group group{c.r(3)};
    const Word candidate = c.r(4);
    call.save<32>();
    call.push(0x40);
    constexpr bool extra = slots.unconditional < slots.count;
    const auto awards = c.u32(group.awards());
    c.set(extra ? 6 : 5, awards);
    for (unsigned n = 0; n < slots.count; ++n) {
        if (n == slots.unconditional) {
            c.set(5, c.u32(group.nation()));
            c.set(0, c.u8(c.r(5) + 0x120) & 4);
            call.record(c.r(0));
            if (!c.r(0)) break;
        }
        c.set(0, c.u32(Group::slot(awards, slots.positions[n])));
        c.compare_logical(0, candidate, c.r(0));
        if (candidate != c.r(0)) continue;
        c.set(6, c.u32(candidate + 12));
        c.set(5, candidate);
        c.set(4, c.u32(c.r(6)));
        call.owned<try_modern_nation_awards>(0x10446510, slots.back);
        break;
    }
    call.restore<32>(0x40);
}

// Some countries exclude matches outside the supported competitions
// before adding their ratings to the monthly totals.
template<Word Entry> void collect(State& s, Port* port) {
    Call call(s, Entry, port);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(5));
    call.spill(30);
    c.set(30, c.r(4));
    call.spill(29);
    c.set(29, c.r(3));
    call.push(0x50);
    c.set(3, c.u32(c.r(4) + 20));
    c.set(3, c.u32(c.r(3)));
    call.owned<try_modern_comp_util>(0x104646d0, Entry + 0x30);
    c.set(0, Word(std::int8_t(c.r(3))));
    call.record(c.r(0));
    if (c.r(0)) {
        c.set({{3, c.r(29)}, {4, c.r(30)}, {5, c.r(31)}});
        call.owned<try_modern_nation_awards>(0x10444550, Entry + 0x48);
    }
    call.restore<29>(0x50);
}

// The ten groups without their own monthly selector and France
// share a bare return in the fourth virtual slot.
inline void noMonthlyAwards(State& s, Port* port) {
    Call(s, 0x10435b90, port).cpu.finish();
}
} // namespace cm::aot::domestic_awards
