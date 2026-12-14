#pragma once
#include "commentary_oracle.hpp"
#include <array>
#include <string_view>

namespace cm::checks::commentary::expansion {
using namespace event_fixture;
constexpr Word report_entry = 0x10203800, live_entry = 0x102021e0;
constexpr Word text = fixture + 0x52000, buffer = fixture + 0x54000, result = fixture + 0x56000;
constexpr Word table = fixture + 0x57000, teams = fixture + 0x59000, competitions = fixture + 0x5d000;
constexpr Word audio = fixture + 0x80000, literals = logging + 0x1000;
constexpr Word line_buffer = stack - 0x20d0 + 0x189c;

inline void string(Memory& m, Word destination, std::string_view value) {
    for (char ch : value) m.write<1>(destination++, std::uint8_t(ch));
    m.write<1>(destination, 0);
}
inline std::string contents(const Memory& m, Word address) {
    std::string out;
    while (auto ch = m.read<1>(address++)) {
        require(out.size() < 10000, "Unterminated test line");
        out.push_back(char(ch));
    }
    return out;
}
inline void tokens(Memory& m, bool live) {
    m.write<4>(toc - (live ? 0x52a8 : 0x52b0), table);
    constexpr std::string_view alphabet = "CDFNOPRTYcdfnoprty";
    constexpr std::array<Word, 18> playback{
        0x2d88, 0x2ae8, 0x2ffc, 0x2b58, 0x2b74, 0x2468, 0x2c00, 0x27cc, 0x2bd4,
        0x2d88, 0x2ae8, 0x2ffc, 0x2b30, 0x2b74, 0x2468, 0x2cc4, 0x27cc, 0x2bd4};
    constexpr std::array<Word, 18> history{
        0x40d8, 0x3f5c, 0x4344, 0x3f9c, 0x462c, 0x395c, 0x404c, 0x3c48, 0x462c,
        0x40d8, 0x3f5c, 0x4344, 0x3f9c, 0x462c, 0x395c, 0x3fc0, 0x3c48, 0x462c};
    for (unsigned i = 0; i < 55; ++i) {
        const auto slot = alphabet.find(char('C' + i));
        const auto address = slot == alphabet.npos ? (live ? 0x3298u : 0x45dcu) : (live ? playback : history)[slot];
        m.write<4>(table + 4 * i, 0x10200000 + address);
    }
}
inline auto prepare(bool live, std::string_view value) {
    auto s = input(live ? live_entry : report_entry);
    auto& m = s->memory;
    tokens(m, live);
    s->wr<4>(16, packet);
    s->wr<4>(24, 1);
    s->wr<4>(28, live ? 13 : 0);
    s->wr<4>(32, 640);
    s->wr<4>(36, 0);
    s->wr<4>(40, 0xdead4321);
    m.write<1>(stack + 0x3b, 0x87);
    m.write<4>(toc - 0x52ac, buffer);
    m.write<4>(toc - 0x7be8, fixture + 0x500);
    m.write<4>(toc - 0x7bbc, fixture + 0x504);
    m.write<4>(toc - 0x7bb0, audio);
    m.write<4>(fixture + 0x500, teams);
    m.write<4>(fixture + 0x504, competitions);
    for (auto cell : {0x7bd4, 0x7bd0, 0x7a74}) {
        m.write<4>(toc - cell, fixture + cell);
        m.write<2>(fixture + cell, cell);
    }
    m.write<4>(match, 2);
    m.write<4>(match + 4, 3);
    m.write<4>(match + 0x40, 7);
    m.write<1>(match + 0x154, 21);
    m.write<1>(match + 0x154 + 0x664, 33);
    m.write<1>(teams + 2 * 0x248 + 0x23b, 41);
    m.write<1>(teams + 3 * 0x248 + 0x23b, 42);
    m.write<1>(competitions + 0x6c + 0x67, 43);
    m.write<2>(audio + 0x2c58, 3);
    m.write<1>(queue + 0x23, 255);
    m.write<1>(queue + 0x4070, 125);
    m.write<1>(packet + 5, 4);
    m.write<1>(packet + 6, 1);
    m.write<1>(packet + 7, 7);
    m.write<1>(packet + 8, 0);
    m.write<4>(packet + 12, 23);
    for (auto variant : {weights, weights + 0x10c}) {
        m.write<2>(variant + 2, 711);
        m.write<4>(variant + 0x104, text);
        m.write<4>(variant + 0x108, text);
    }
    string(m, text, value);
    return s;
}

// Deterministic child services. Keep the output lengths unequal so a
// stale cursor or an extra rearrangement is visible in the next call.
struct ReplyText {
    Word width = 246;
    bool playing = false;
    Word operator()(State& s, Word target, unsigned) const {
        auto& m = s.memory;
        const Word a = s.r<4>(12), b = s.r<4>(16), d = s.r<4>(20);
        switch (target) {
        case 0x10742b00: return playing;
        case 0x10742b80: return 0;
        case 0x10746280: return b;
        case 0x10742740: m.write<1>(b, 8); return 0;
        case 0x10746a30: return 0xfffffeda;
        case 0x100c7a50: m.write<2>(d, b); m.write<2>(s.r<4>(24), b + 100); return 1;
        case 0x1076d1e0: return Word(contents(m, b).size() * 8);
        case 0x1077dc60: string(m, a, contents(m, a) + "..."); return a;
        case 0x10746e80: m.write<1>(a, b); return a;
        case 0x10741da0: string(m, buffer, contents(m, d)); return 42;
        case 0x10741130: case 0x10741770: case 0x10741a80: case 0x10740e10:
        case 0x10770d20: case 0x10740620: return 1;
        case 0x1077dbd0: return Word(contents(m, a).size());
        case 0x1077b720:
            if (b == literals + 0x3c) string(m, a, contents(m, d));
            else if (b == literals + 0x3f) string(m, a, std::to_string(std::int32_t(d)));
            else if (b == literals + 0x29) string(m, a, "warning");
            else string(m, a, contents(m, b));
            return a;
        case 0x10746760: return a >= 'a' && a <= 'z' ? a - 32 : a;
        case 0x107467a0: string(m, result, "number"); return result;
        case 0x10727890: string(m, a, b == literals + 0x42 ? "ref1" : "ref2"); return a;
        case 0x10728ac0: {
            const auto name = a == teams + 2 * 0x248 + 0x221 ? "Home" :
                              a == teams + 3 * 0x248 + 0x221 ? "Away" :
                              a == competitions + 0x6c + 0x4d ? "Cup" : contents(m, a);
            string(m, result, contents(m, b) + name + contents(m, d));
            return result;
        }
        case 0x104769d0: string(m, s.r<4>(28), "Final"); return 1;
        case 0x10476ec0: return 0x1234;
        case 0x10206210: string(m, s.r<4>(24), b == 4 ? "Alex" : "Lee"); return 1;
        case 0x10206470: return width;
        case 0x102064e0: string(m, result, d ? "official" : "referee"); return result;
        case 0x10739890: case 0x10768810: case 0x10769b60: return 17;
        default: throw std::runtime_error("Unexpected expansion call " + hex_address(target));
        }
    }
};
} // namespace cm::checks::commentary::expansion
