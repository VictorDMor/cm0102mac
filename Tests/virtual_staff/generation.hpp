#pragma once
#include "matches.hpp"
#include "compat/virtual_staff/generation.hpp"

namespace cm::checks::virtuals::generation {
using namespace matches;
inline constexpr Word root = 0x10431370, draw = 0x1077b770, range = 0x100c7d00, shirt = 0x104ae570;
inline constexpr Word given = 0x100c4400, surname = 0x100c4cf0, date = 0x107156b0, initial = 0x10715880,
                      age = 0x100c6a10;
inline constexpr Word person = fixture + 0x402, templates = fixture + 0x2001;
inline constexpr Word literals = fixture + 0x1b00, table = literals + 0x40, today = literals + 0x70,
                      attempts = today + 8;
inline constexpr Word total = cells + 0x210, source = total + 4, staff = source + 4, roster = home + 0x98;
inline constexpr Word staff_id = 0x435, player_id = 13, destination = templates + 72 * player_id;
inline constexpr std::array<Word, 8> labels{0x104318a8, 0x104318cc, 0x10431934, 0x10431900,
                                            0x10431968, 0x1043199c, 0x104319d0, 0x10431a04};
inline auto player_input(Word role = 0, int reputation = 5001, Word year = 2003) {
    auto s = setup(root);
    guest::Cpu c(*s);
    c.set({{4, home}, {5, role}, {6, staff_id}, {7, player_id}, {8, 0x1f00}, {9, 0xf000}, {10, 0xfffffe35}});
    c.put32(toc - 0x74d4, total);
    c.put32(toc - 0x7be0, staff);
    c.put32(toc - 0x7b38, source);
    c.put32(toc - 0x7b80, today);
    c.put32(toc - 0x4ab4, literals);
    c.put32(toc - 0x4ab8, table);
    c.put16(today + 2, year);
    c.put32(total, 2);
    c.put32(staff, person - 112 * staff_id);
    c.put32(source, templates);
    c.put32(home, 27525);
    c.put32(home + 0x2c, nation);
    c.put16(home + 0x1ec, reputation);
    Word next_cell = staff + 4;
    const auto slot = [&](int offset, Word value) {
        c.put32(toc + offset, next_cell);
        c.put32(next_cell, value);
        next_cell += 4;
    };
    slot(-0x7534, 0xabcd0000);
    slot(-0x754c, 123);
    slot(-0x752c, 0xf0100000);
    slot(-0x7550, 234);
    slot(-0x7530, 0xe0200000);
    Word id = 0;
    for (int cell : {-0x75cc, -0x75d0, -0x7724, -0x7864, -0x773c}) slot(cell, ++id);
    slot(-0x6678, 7);
    slot(-0x7b98, 0xff123400);
    slot(-0x7a98, 0x11994455);
    c.put_f64(literals + 8, 4503601774854144.0);
    c.put_f64(literals + 16, 20.0);
    c.put_f64(literals + 24, 62.5);
    c.put_f64(literals + 32, 0.052);
    c.put_f64(literals + 40, 150.0);
    for (unsigned i = 0; i < labels.size(); ++i) c.put32(table + 4 * i, labels[i]);
    for (Word i = 0; i < 112; ++i) c.put8(person + i, 0xd7);
    for (Word i = 0; i < 72; ++i) {
        c.put8(destination + i, 0xce);
        for (Word t = 0; t < 2; ++t) c.put8(templates + 72 * t + i, i >= 15 && i <= 25 ? 20 : 0xb9 + i * 13 + t * 97);
    }
    return s;
}
struct Generate {
    Word national = 0x3500, number = 0x8601, random = 12345, first_sample = 0, later_sample = 16384;
    Word operator()(State& s, Word t, unsigned n) const {
        guest::Cpu c(s);
        switch (t) {
        case given:
        case surname:
            require(c.r(3) == c.u32(home + 0x2c), "Name nation");
            return t == given ? 0x6004 : 0x7800;
        case draw:
            if (c.lr() == 0x10431868) {
                require(c.r(18) < 1000 && c.r(18) == c.u32(attempts), "Template retry order");
                c.put32(attempts, c.r(18) + 1);
                return c.r(18) ? later_sample : first_sample;
            }
            return random;
        case date:
        case initial:
            c.put16(c.r(3), t == initial ? 40 : c.r(4));
            c.put16(c.r(3) + 2, t == initial ? 1972 : c.r(5));
            c.put8(c.r(3) + 4, 0x88 + n);
            break;
        case age:
            require(c.r(3) == person && c.r(4) == today, "Age calculation input");
            return 0xffff0081;
        case range:
            require(c.r(3) == home, "Team classifier input");
            return national;
        case shirt:
            require(c.r(3) == 0x11994455 && c.r(4) == home && !c.r(5), "Shirt number input");
            return number;
        default:
            throw std::runtime_error("Unexpected generation service");
        }
        return n + 0xff002200;
    }
};
inline constexpr auto run = owner::generate_player;
inline auto generate(const State& s, const Generate& reply = {}) {
    return suite.compare(s, run, {.reply = reply, .mutation = true, .repeat_unobserved = true});
}
} // namespace cm::checks::virtuals::generation
