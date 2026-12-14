#pragma once

#include "commentary_oracle.hpp"
#include "guest_abi.hpp"

namespace cm::checks::commentary {
using namespace event_fixture;
constexpr Word message = fixture + 0x56000;
inline Word text_length(State& s, Word target, unsigned) {
    require(target == 0x1077dbd0, "Unexpected commentary text dependency");
    const auto text = Word(s.r<4>(12));
    Word length = 0;
    while (s.memory.read<1>(text + length)) {
        if (++length > 2048) throw std::logic_error("Unterminated text fixture");
    }
    return length;
}

inline auto playback(std::string_view text, int position = 0, unsigned marker = 255) {
    auto s = input(0x10201ef0);
    auto& m = s->memory;
    s->wr<4>(16, other);
    m.write<1>(queue + 5, 1);
    m.write<2>(queue + 8, 5);
    m.write<2>(queue + 10, 6);
    m.write<2>(queue + 12, position);
    m.write<1>(queue + 0x40 + position * 20, marker);
    m.write<4>(weights + 0x104, message);
    m.write<4>(weights + 0x10c + 0x104, message + 100);
    for (unsigned i = 0; i < text.size(); ++i) m.write<1>(message + i, text[i]);
    m.write<1>(message + 100, 'x');
    return s;
}

constexpr Word teams = fixture + 0x6a000, staff = fixture + 0x69000;
constexpr Word database = fixture + 0x68000, buffers = fixture + 0x67000;

struct Names {
    int index = -1, difference = -1;
    Word match_result = 0, sample = 0;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        if (target == 0x1077b770) return sample;
        if (target == 0x100cb590) {
            c.put32(c.r(6), c.r(8));
            return 1;
        }
        if (target == 0x107465f0) return match_result;
        require(target == 0x100d06f0, "Unexpected player service");
        const int offset = c.r(3) == teams ? 0 : 100;
        for (int n = 0; n < 100; ++n) c.put32(c.r(4) + n * 4, offset + n == index ? staff : 0);
        return 1;
    }

    auto prepare(Word player, Word side) const {
        auto s = input(0x10206210);
        guest::Cpu c(*s);
        c.set(4, player);
        c.set(5, side);
        c.set(6, buffers);
        c.set(7, 0x99998001);
        c.set(8, 0);
        c.set(10, 0x12340002);
        c.put32(toc - 0x7be8, database);
        c.put32(database, teams);
        c.put32(queue, 0);
        c.put32(queue + 4, 1);
        const auto row = queue + std::int8_t(player) * 0x4c + std::int8_t(side) * 0x664;
        c.put32(row + 0x194, 12);
        c.put32(staff, difference == 0 ? 13 : 12);
        for (int n = 0; n < 3; ++n) {
            c.put32(row + 0x19c + n * 4, 30 + n);
            c.put32(staff + 0x28 + n * 4, staff + 0x80 + 4 * n);
            c.put32(staff + 0xa0 + 4 * n, difference == n + 1 ? 42 : 30 + n);
        }
        return s;
    }
};
} // namespace cm::checks::commentary
