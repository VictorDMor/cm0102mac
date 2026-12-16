#pragma once
#include "fixture.hpp"

namespace cm::checks::training {
inline constexpr Word human_control = 0x1014c2e0, club_type = 0x100c7d00, lead_query = 0x100c9bb0,
                      assistant_query = 0x100c9c90;
inline constexpr Word fill = 0x10778300, coach_query = 0x100d2f50;
inline constexpr Word trainers = fixture + 0x16000, skills = fixture + 0x18000, workloads = fixture + 0x280;
inline constexpr float penalties[]{1.0f, 1.2f, 1.4f, 1.6f, 2.0f};
inline auto managers_input(Word entry) {
    auto s = position_table(entry, 1, 1);
    guest::Cpu c(*s);
    c.put32(people_cell, trainers - 74 * 112);
    for (Word i = 0; i < 16; ++i) c.put32(trainers + 112 * i, 74 + i);
    return s;
}

inline auto staff_list(bool manager, unsigned enabled, int first, int value) {
    auto s = position_table(update_club, 1, 5);
    guest::Cpu c(*s);
    load_factors(c);
    c.set({{4, club}, {5, manager ? coach : 0u}});
    c.put32(people_cell, trainers);
    c.put32(toc - 0x4c80, workloads);
    for (Word i = 0; i < 5; ++i) c.put_f32(workloads + 4 * i, penalties[i]);
    for (Word i = 0; i < 8; ++i) {
        c.put32(trainers + i * 0x70, i);
        c.put32(trainers + i * 0x70 + 0x1c, i == 7 ? 0 : skills + 0x50 * i);
        for (Word j = 0; j < 0x50; ++j) c.put8(skills + 0x50 * i + j, std::uint8_t(value + int(i + j)));
        if (i >= 6) continue;
        c.put32(coaches + 12 * i, i == 0 ? Word(first) : 0xffffffffu);
        for (Word j = 0; j < 5; ++j) c.put8(coaches + 12 * i + 4 + j, (enabled >> j) & 1u ? 0xff : 0u);
        c.put16(coaches + 12 * i + 9, 0xaa55);
        c.put8(coaches + 12 * i + 11, 0xf1);
    }
    return s;
}
struct ClubStaff {
    Word human = 1, type = 0, lead = trainers, grid = coaches;
    std::array<Word, 5> assistants{};
    bool remove = false;
    Word operator()(State& st, Word t, unsigned n) const {
        guest::Cpu c(st);
        switch (t) {
        case human_control:
            return 0xbeef0000 | human;
        case club_type:
            return 0x12340000 | type;
        case info_entry:
            require(c.r(3) == task && c.r(4) == coach, "staff owner");
            return grid;
        case lead_query:
            return lead;
        case assistant_query:
            require(c.r(3) == club && c.r(4) == c.sp() + 0x60, "staff list");
            for (unsigned i = 0; i < 5; ++i) c.put32(c.r(4) + 4 * i, assistants[i]);
            return 0;
        case fill:
            require(c.r(5) == 5 && c.r(4) <= 1, "assigned areas");
            for (unsigned i = 0; i < 5; ++i) c.put8(c.r(3) + i, c.r(4));
            if (remove && c.r(4)) c.put32(trainers + 0x1c, 0);
            return 0x1234;
        case coach_query:
            require(c.r(3) >= skills && c.r(3) < skills + 8 * 0x50, "staff attributes");
            return 0xbeef0000 | std::uint8_t(c.r(4) - 48);
        default:
            return reply(st, t, n);
        }
    }
};
} // namespace cm::checks::training
