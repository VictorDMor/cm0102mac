// MANAGER_MANAGER.CPP checker cases for the news_a block's seven news texts (manager_manager_news_a.hpp): messages
// 6003 (0x101abf90), 5008 (0x101ac130), 6005 (0x101b2190), 6008 (0x101b2620), 6006 (0x101b1980), 6007 (0x101b2f40)
// and 6000 (0x101b3c90).
//
// The message record is a scratch array of words (0x102cb570 reads the word at +8+4n; 0x102cb7f0 copies a name from
// the words from its index on); the people, clubs and name ids are the career's, and the formatters, name routines and
// the club tests run for real in most cases. Where a path needs an outcome the snapshot's records do not give (a club
// the flag test singles out, a national side, a person whose name is shown), the routine is answered in some cases on
// both sides. The output object's routines (0x1074b830, 0x1074bab0) are answered in one family of cases and run for
// real over a scratch object in the other (0x1074bab0's row holds the register save area of the callees below it).
#include "manager_manager_checks_tail.hpp"
#include <cstring>
#include <string>

namespace cm::aot::manager_manager_checks {
namespace {
using tail::Rng;
constexpr std::uint32_t k6003 = 0x101abf90, k5008 = 0x101ac130, k6005 = 0x101b2190, k6008 = 0x101b2620,
                        k6006 = 0x101b1980, k6007 = 0x101b2f40, k6000 = 0x101b3c90;
constexpr std::uint32_t to_object = 0x1074b830, name_to_object = 0x1074bab0, person_shown = 0x100cbde0,
                        club_flag = 0x100c7d00, national_side = 0x100ce250;
constexpr std::uint32_t record = scratch_base + 0x9000, out_object = scratch_base + 0xa000;
constexpr std::uint32_t none = 0xffffffffu;

struct Msg {
    std::uint32_t entry;
    std::uint32_t flag = 1;
    std::uint32_t f[16] = {};
    bool answered = true;  // the output object's routines
    int shown = -1;        // answer of 0x100cbde0 (-1: for real)
    int flagged = -1;      // answer of 0x100c7d00
    int national = -1;     // answer of 0x100ce250
    std::vector<Write> extra = {};
};

Case make(const Msg& m, std::string label) {
    Case item{.entry = m.entry, .registers = {{4, record}, {5, m.flag}, {6, out_object}}, .label = "news_a " + std::move(label)};
    for (unsigned i = 0; i < 16; ++i) item.memory.push_back({4, record + 8 + 4 * i, m.f[i]});
    // The text a name record holds (0x102cb7f0 copies 0x33 bytes from the field's address): two names.
    static constexpr char names[2][0x34] = {"Smith", "Jones"};
    for (unsigned w = 0; w < 13; ++w) {
        std::uint32_t first = 0, second = 0;
        for (unsigned b = 0; b < 4; ++b) {
            first = first << 8 | std::uint8_t(names[0][4 * w + b]);
            second = second << 8 | std::uint8_t(names[1][4 * w + b]);
        }
        item.memory.push_back({4, record + 8 + 4 * (13 + w), first});
        item.memory.push_back({4, record + 8 + 4 * (20 + w), second});
    }
    for (const auto& write : m.extra) item.memory.push_back(write);
    if (m.answered) item.answers = {{to_object, 0}, {name_to_object, 0}};
    if (m.shown >= 0) item.answers.push_back({person_shown, std::uint32_t(m.shown)});
    if (m.flagged >= 0) item.answers.push_back({club_flag, std::uint32_t(m.flagged)});
    if (m.national >= 0) item.answers.push_back({national_side, std::uint32_t(m.national)});
    return item;
}

struct Gen {
    const Scenario& sc;
    std::vector<Case>& cases;
    Rng& r;
    unsigned n = 0;
    std::uint32_t club() { return r.below(30); }
    std::uint32_t person() { return r.below(40); }
    std::uint32_t name_id() { return r.chance(10) ? none : r.below(30); }
    void randomize(Msg& m) {
        m.answered = r.chance(40);
        m.shown = int(r.below(3)) - 1;
    }
    void add(Msg m, const char* what) { cases.push_back(make(m, std::string(what) + " " + std::to_string(n++))); }
    // A club whose nation record is null (the original tests it).
    Write no_nation(std::uint32_t club_index) { return {4, sc.club(club_index) + 0x2c, 0}; }
};

const std::uint32_t flags[] = {1u, 0u, 0x100u, 0xffu, 0x80u, 0x101u};
const std::uint32_t bytes[] = {0u, 1u, 2u, 3u, 4u, 5u, 6u, 0xffu, 0x80u, 0x100u, 0x101u, 0xffffffffu, 0x7fu};

void texts_6003(Gen& g) {
    for (const auto flag : flags)
        for (const auto second : bytes)
            for (unsigned i = 0; i < 2; ++i) {
                Msg m{.entry = k6003, .flag = flag};
                m.f[0] = g.club();
                m.f[1] = second;
                g.randomize(m);
                g.add(m, "6003");
            }
}

void texts_5008(Gen& g) {
    // (first + third) % 3 of every sign: -2..2, and the wrap of the sum.
    const std::uint32_t sums[][2] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {0xffffffffu, 0}, {0xfffffffeu, 0}, {0xfffffffdu, 0},
                                     {0xfffffffcu, 0}, {0x7fffffffu, 1}, {0x7fffffffu, 0}, {0x80000000u, 0}, {5, 0xfffffffeu}, {1, 1}, {2, 2}};
    for (const auto flag : flags)
        for (const auto& sum : sums) {
            Msg m{.entry = k5008, .flag = flag};
            m.f[0] = sum[0];
            m.f[1] = g.club();
            m.f[2] = sum[1];
            g.randomize(m);
            g.add(m, "5008");
        }
}

void texts_6005(Gen& g) {
    for (const auto flag : {1u, 0u, 0x100u, 0xffu, 0x80u})
        for (const std::uint32_t kind : {0xbu, 0xfu, 0xdu, 0xau, 0xcu, 0xeu, 0u, 0x10u, 0xffffffffu, 0x8000000bu, 0x10bu})
            for (unsigned i = 0; i < 3; ++i) {
                Msg m{.entry = k6005, .flag = flag};
                m.f[0] = g.person();
                m.f[1] = g.name_id(); m.f[2] = g.name_id(); m.f[3] = g.name_id();
                m.f[4] = g.club(); m.f[5] = g.club(); m.f[6] = kind;
                g.randomize(m);
                g.add(m, "6005");
            }
}

void texts_6008(Gen& g) {
    const std::uint32_t halfwords[] = {0u, 1u, 0x200u, 0x201u, 0x400u, 0x401u, 0x600u, 0x601u, 0x800u, 0x801u, 0xa00u, 0xa01u,
                                       0xc00u, 0xe01u, 0x10000u, 0x10800u, 0x8000u, 0xffffu, 0x7fffu, 0x2u, 0x4u, 0x1000u};
    for (const auto flag : {1u, 0u, 0x100u, 0xffu, 0x80u})
        for (const auto bits : halfwords)
            for (unsigned i = 0; i < 2; ++i) {
                Msg m{.entry = k6008, .flag = flag};
                m.f[0] = g.person();
                m.f[1] = g.name_id(); m.f[2] = g.name_id(); m.f[3] = g.name_id();
                m.f[4] = g.club(); m.f[5] = bits;
                g.randomize(m);
                g.add(m, "6008");
            }
}

void texts_6006(Gen& g) {
    const std::uint32_t sides[] = {0u, 1u, 2u, 3u, 0xffu, 0x100u, 0x80u, 0x1ffu};
    const std::uint32_t groups[] = {0u, 1u, 2u, 3u, 4u, 0xffffu, 0xffffffffu, 0x10000u, 0x10001u, 0x8000u, 0x7fffu};
    for (const auto side : sides)
        for (const auto group : groups)
            for (const bool same : {false, true}) {
                Msg m{.entry = k6006};
                m.f[0] = g.person();
                m.f[1] = g.name_id(); m.f[2] = g.name_id(); m.f[3] = g.name_id();
                m.f[4] = side;
                m.f[5] = g.club();
                m.f[6] = same ? m.f[5] : (m.f[5] + 1 + g.r.below(20)) % 30;
                m.f[7] = group;
                g.randomize(m);
                g.add(m, "6006");
            }
    for (const auto flag : {0u, 0x100u, 0xffu - 0xffu})
        for (unsigned i = 0; i < 6; ++i) {
            Msg m{.entry = k6006, .flag = flag};
            m.f[0] = g.person();
            m.f[1] = g.name_id(); m.f[2] = g.name_id(); m.f[3] = g.name_id();
            m.f[6] = g.club();
            g.randomize(m);
            g.add(m, "6006 headline");
        }
}

void texts_6007(Gen& g) {
    const std::uint32_t kinds[] = {0u, 1u, 2u, 3u, 4u, 5u, 0xffu, 0x80u, 0x100u, 0xffffffffu, 0x104u};
    const std::uint32_t modes[] = {1u, 0u, 2u, 0x101u, 0x100u, 0xffu};
    const std::uint32_t counts[] = {0u, 1u, 2u, 0xffffffffu, 5u};
    for (const auto flag : {1u, 0u, 0x100u, 0xffu})
        for (const auto kind : kinds)
            for (const auto mode : modes)
                for (const auto count : counts)
                    for (const bool named : {true, false}) {
                        if (flag != 1 && (mode == 0x101 || mode == 0xff || kind == 0x104 || kind == 0x80) ) continue;
                        Msg m{.entry = k6007, .flag = flag};
                        m.f[0] = g.person();
                        m.f[1] = g.name_id(); m.f[2] = g.name_id(); m.f[3] = g.name_id();
                        m.f[4] = g.club();
                        m.f[5] = named ? g.r.pick<std::uint32_t>({0u, 1u, g.r.below(30)}) : g.r.pick<std::uint32_t>({none, 0xfffffffeu});
                        m.f[6] = g.name_id(); m.f[7] = g.name_id();
                        m.f[8] = kind; m.f[9] = mode; m.f[10] = g.person(); m.f[11] = count;
                        g.randomize(m);
                        m.flagged = int(g.r.below(3)) - 1;
                        if (g.r.chance(35)) m.extra.push_back(g.no_nation(m.f[4]));
                        g.add(m, "6007");
                    }
}

void texts_6000(Gen& g) {
    const std::uint32_t kinds[] = {0u, 1u, 2u, 3u, 4u, 5u, 0xffu, 0x80u, 0x100u, 0x103u};
    const std::uint32_t sides[] = {0u, 1u, 2u, 3u, 4u, 0xffu, 0x80u, 0x100u, 0x102u};
    std::vector<std::uint32_t> groups;
    for (std::uint32_t v = 0; v < 18; ++v) groups.push_back(v);
    for (const std::uint32_t v : {0xffu, 0x80u, 0x100u, 0x104u, 0xffffffffu, 0x7fu}) groups.push_back(v);
    // The edge of the "last sixteen" test (signed: the count - 16 and the one below it, the last, and -1).
    const auto person_in_last_sixteen = [&](Gen& gen) {
        return gen.r.pick<std::uint32_t>({gen.sc.people() - 16, gen.sc.people() - 17, gen.sc.people() - 1,
                                          gen.sc.people() - 1 - gen.r.below(16), 0xffffffffu});
    };
    const auto base = [&](std::uint32_t flag, std::uint32_t kind, std::uint32_t side, std::uint32_t group, bool second) {
        Msg m{.entry = k6000, .flag = flag};
        m.f[0] = g.r.chance(20) ? person_in_last_sixteen(g) : g.person();
        m.f[1] = g.name_id(); m.f[2] = g.name_id(); m.f[3] = g.name_id();
        m.f[4] = kind;
        m.f[5] = g.club();
        m.f[7] = side;
        if (second) { m.f[8] = g.r.below(30); m.f[9] = g.r.below(30); m.f[10] = g.r.below(30); }
        else { m.f[8] = none; m.f[9] = g.r.below(30); m.f[10] = g.r.below(30); }
        m.f[11] = group;
        m.f[12] = 20;  // the second name record
        g.randomize(m);
        return m;
    };
    // The full text.
    for (const int flagged : {0, 1})
        for (const int national : {0, 1}) {
            if (!flagged && national) continue;
            for (const auto kind : kinds) {
                for (const auto group : {0u, 1u, 2u, 4u, 6u, 0xffu, 0x80u, 3u}) {
                    auto m = base(1, kind, 0, group, g.r.chance(50));
                    m.flagged = flagged;
                    m.national = national;
                    g.add(m, "6000 flagged");
                }
            }
        }
    for (const auto kind : kinds)
        for (const auto side : sides)
            for (const bool second : {false, true})
                for (const auto group : groups) {
                    if (!(kind == 1 && side == 3) && (group != 2 || !g.r.chance(40)) && group != 0) continue;
                    auto m = base(1, kind, side, group, second);
                    m.flagged = 0;
                    g.add(m, "6000 plain");
                }
    // The unflagged clubs the snapshot's flag test decides (for real), with the nation record null in some.
    for (unsigned i = 0; i < 60; ++i) {
        auto m = base(1, g.r.pick<std::uint32_t>({1u, 2u, 3u, 0u}), g.r.pick<std::uint32_t>({1u, 2u, 3u, 0u}), g.r.below(16), g.r.chance(50));
        m.shown = int(g.r.below(3)) - 1;
        if (g.r.chance(40)) m.extra.push_back(g.no_nation(m.f[5]));
        g.add(m, "6000 real");
    }
    // The tail: the club's text and the nation's name appended unless the text is empty.
    // The headline.
    for (const auto flag : {0u, 0x100u, 0x200u})
        for (const auto kind : kinds)
            for (const auto side : sides) {
                if ((kind == 5 || kind == 0x80) && (side > 3 || flag != 0)) continue;
                auto m = base(flag, kind, side, 0, g.r.chance(50));
                g.add(m, "6000 headline");
            }
}
}

MANAGER_MANAGER_CASES("news_a") {
    if (scenario.match) return;
    Rng r{0x6a5e};
    Gen g{scenario, cases, r};
    texts_6003(g);
    texts_5008(g);
    texts_6005(g);
    texts_6008(g);
    texts_6006(g);
    texts_6007(g);
    texts_6000(g);
}
}
