// MANAGER_MANAGER.CPP checker cases for the news_b block (manager_manager_news_b.hpp): the texts of six news items the news
// item's text builder (0x102be040) calls (0x101b7de0, 0x101b70b0, 0x101b8c10, 0x101b8fb0, 0x101b94d0) and the club phrase
// 0x1019d320.
//
// The message record is a scratch array of words (0x102cb570 reads the word at +8+4n); the clubs, people, competitions and
// the module's cells are the career's, and the formatter, name routines and the club's news item 0x101b9b50 run for
// real. The two routines that hand the text to the output object (0x1074b830, 0x1074bab0) are answered in one family of
// cases and run for real over a scratch object in the other: 0x1074bab0's row holds the stale register save area of the
// callees below it (the original's registers, set by the rewrite before its calls). What the snapshot's clubs can't
// vary is set by writes to the record (undone after each case): a club without a nation, a nation with no link or a link
// naming the home league or another, a club without a league; the club tests 0x100c7d00 / 0x100ce250, the person test
// 0x100cbde0, the league's virtual method (through 0x10781320) and the fixture check 0x1029eb20 are answered in some
// cases to choose their result.
#include "manager_manager_checks_tail.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <string>

namespace cm::aot::manager_manager_checks {
namespace {
using tail::Rng;
constexpr std::uint32_t kMessage = 0x101b7de0, kCode = 0x101b70b0, kKind = 0x101b8c10, kPerson = 0x101b8fb0,
                        kMatch = 0x101b94d0, kPhrase = 0x1019d320;
constexpr std::uint32_t to_object = 0x1074b830, name_to_object = 0x1074bab0, club_flag = 0x100c7d00, club_state = 0x100ce250,
                        person_shown = 0x100cbde0, fixture_check = 0x1029eb20;
constexpr std::uint32_t fake_object = scratch_base + 0xd000, fake_vtable = scratch_base + 0xd100, fake_descriptor = scratch_base + 0xd200,
                        record = scratch_base + 0x9000, out_object = scratch_base + 0xa000, text_buffer = scratch_base + 0xb000,
                        link_row = scratch_base + 0xc000;
constexpr std::int32_t manager_object = -0x79f0, club_total = -0x7b50, reserve_cell = -0x7b04, cups_cell = -0x7a70,
                       scales_cell = -0x536c, league_cell = -0x7b5c;
// Tiny routines a fake league's methods run: `li r3,0; blr`, `li r3,1; blr` and a bare `blr` (which answers the object).
constexpr std::uint32_t answers_false = 0x101b75c0, answers_true = 0x101c42e0, answers_object = 0x10110c70;
constexpr std::uint32_t club_nation = 0x2c, club_league = 0x30, club_name = 0x1ee, club_second_name = 0x221;

struct Builder {
    const Scenario& sc;
    Rng& rng;
    Case item = {};
    std::uint32_t nation = 0;  // a real club's nation record, for the cases that give a club one
    std::vector<std::uint32_t> loaded, objects;  // the clubs whose league has an object, the table's indices that hold one
    Builder(const Scenario& scenario, Rng& r) : sc(scenario), rng(r) {
        const auto table = sc.global(league_cell);
        for (unsigned n = 0; n < sc.global(club_total); ++n) {
            if (!nation) nation = sc.r32(sc.club(n) + club_nation);
            const auto league = sc.r32(sc.club(n) + club_league);
            if (league && sc.r32(table + 4 * sc.r32(league)) && plain_names(n)) loaded.push_back(n);
        }
        for (unsigned k = 0; k < 600; ++k)
            if (sc.r32(table + 4 * k)) objects.push_back(k);
    }
    // A league object of the case's own at the table's `index`: its methods at +0x80 and +0xa0 (the function descriptors
    // the glue 0x10781320 reads: code, TOC) run `code`; its class byte and name are what 0x101b70b0 prints.
    void fake_league(std::uint32_t index, std::uint32_t code) {
        put(4, sc.global(league_cell) + 4 * index, fake_object);
        put(4, fake_object, fake_vtable);
        put(1, fake_object + 0x67, 0x2);
        for (unsigned k = 0; k < 8; ++k) put(1, fake_object + 0x4d + k, k < 6 ? "FAKE L"[k] : 0);
        for (const std::uint32_t slot : {0x80u, 0xa0u}) put(4, fake_vtable + slot, fake_descriptor + slot);
        for (const std::uint32_t slot : {0x80u, 0xa0u}) put(4, fake_descriptor + slot, code), put(4, fake_descriptor + slot + 4, 0x108bba90);
    }
    // A club whose league has an object (the original's virtual call reads it).
    std::uint32_t club_with_league() {
        for (;;) {
            const auto index = club();
            if (sc.r32(sc.club(index) + club_league)) return index;
        }
    }
    std::uint32_t loaded_club() { return loaded[rng.below(unsigned(loaded.size()))]; }
    std::uint32_t league_object_index() { return objects[rng.below(unsigned(objects.size()))]; }
    void put(unsigned size, std::uint32_t at, std::uint32_t value) { item.memory.push_back({size, at, value}); }
    std::uint32_t clubs() const { return sc.global(club_total); }
    // A club whose names hold plain characters only: the formatter looks characters up in a table by signed index, which
    // the snapshot has no page for below the table.
    bool plain_names(std::uint32_t index) const {
        for (const std::uint32_t at : {club_name, club_second_name})
            for (unsigned k = 0; k < 0x33; ++k) {
                const auto byte = std::uint8_t(sc.s.memory.read<1>(sc.club(index) + at + k));
                if (!byte) break;
                if (byte >= 0x80) return false;
            }
        return true;
    }
    std::uint32_t club() {
        for (;;) {
            const auto index = rng.below(clubs());
            if (plain_names(index)) return index;
        }
    }
    std::uint32_t person() { return rng.below(sc.people()); }
    std::uint32_t competition() { return rng.below(30); }
    std::uint32_t word() { return rng.pick<std::uint32_t>({0, 1, 5, 100, 0xffffffffu, 1999, 0x1234, 0x80000000u}); }
    // The message's fields from +8, the rest filled with junk.
    void message(std::initializer_list<std::uint32_t> fields) {
        unsigned n = 0;
        for (const auto value : fields) put(4, record + 8 + 4 * n++, value);
        for (unsigned k = n; k < 30; ++k) put(4, record + 8 + 4 * k, 0x41424300 + k);
        put(4, out_object, 0);
    }
    void registers(std::uint32_t entry, std::uint32_t flag) {
        item.entry = entry;
        item.registers = {{3, sc.global(manager_object)}, {4, record}, {5, flag}, {6, out_object}};
    }
    void sinks(unsigned percent) {
        if (rng.chance(percent)) item.answers.push_back({to_object, 0}), item.answers.push_back({name_to_object, 0});
    }
    // The club's nation as a case needs it: 0 the record's own, 1 none, 2 a nation with no link, 3 a link naming the
    // home league (the cell TOC -0x7a70 points to), 4 a link naming another.
    void nation_shape(std::uint32_t club_index, unsigned shape) {
        const auto row = sc.club(club_index);
        if (shape == 0) return;
        if (shape == 1) return put(4, row + club_nation, 0);
        put(4, row + club_nation, nation);
        if (shape == 2) return put(4, nation + 0x74, 0);
        put(4, nation + 0x74, link_row);
        put(4, link_row + 8, shape == 3 ? sc.global(cups_cell) : sc.global(cups_cell) ^ 0x55);
    }
    // The club tests' results come from the club's index and the reserve (TOC -0x7b04): by the reserve or by an answer.
    void club_tests(unsigned percent) {
        if (rng.chance(percent)) item.answers.push_back({club_flag, rng.below(2)});
        if (rng.chance(percent)) item.answers.push_back({club_state, rng.below(2)});
        if (rng.chance(30)) put(4, sc.toc(reserve_cell), rng.pick<std::uint32_t>({0, 1, 3, 10, 0x40000000u, 0xc0000000u, 2, 0x7fffffffu}));
    }
};

// ---- 0x1019d320: the flags' bits, every combination of the ten it tests, with each way the nation and the league go ----
void phrases(const Scenario& sc, std::vector<Case>& cases, Rng& rng) {
    constexpr std::uint32_t bits[] = {1, 2, 4, 8, 0x40, 0x10, 0x20, 0x400, 0x100, 0x800};
    unsigned n = 0;
    for (std::uint32_t mask = 0; mask < 1024; ++mask) {
        std::uint32_t flags = 0;
        for (unsigned b = 0; b < 10; ++b)
            if (mask >> b & 1) flags |= bits[b];
        Builder b{sc, rng};
        // The league: 0 none, 1 and 2 an object of the case's own whose method answers false or true, 3 the club's own.
        const auto league_case = rng.below(4);
        const auto club = league_case == 3 ? b.loaded_club() : league_case == 0 ? b.club() : b.club_with_league();
        b.item.entry = kPhrase;
        // The other bits of the halfword and of the register are junk the original sign-extends away or ignores.
        const auto junk = rng.pick<std::uint32_t>({0u, 0x1000u, 0x8000u, 0xffff0000u, 0x00040000u, 0x80u, 0x200u, 0x4000u});
        b.item.registers = {{3, sc.global(manager_object)}, {4, sc.club(club)}, {5, flags | junk}, {6, text_buffer}, {7, 0x1388}};
        b.put(1, text_buffer, 0x41);
        b.nation_shape(club, (n + mask / 7) % 5);
        if (league_case == 0) b.put(4, sc.club(club) + club_league, 0);
        else if (league_case != 3) b.fake_league(sc.r32(sc.r32(sc.club(club) + club_league)), league_case == 1 ? answers_false : answers_true);
        b.item.label = "phrase " + std::to_string(n) + " flags " + std::to_string(flags) + " league " + std::to_string(league_case) + " club " + std::to_string(club) + " class " + std::to_string(sc.s.memory.read<1>(sc.club(club) + 0x242));
        ++n;
        cases.push_back(std::move(b.item));
    }
    // Junk above the flag bits alone, the sign bit of the halfword and every bit set.
    for (const std::uint32_t flags : {0xffffu, 0x8000u, 0x8001u, 0xffff0001u, 0x12340000u, 0x7fffu, 0xfffffu}) {
        Builder b{sc, rng};
        const auto club = b.club();
        b.item.entry = kPhrase;
        b.item.registers = {{3, sc.global(manager_object)}, {4, sc.club(club)}, {5, flags}, {6, text_buffer}, {7, 0x1388}};
        b.put(1, text_buffer, 0x41);
        b.item.label = "phrase flags " + std::to_string(flags);
        cases.push_back(std::move(b.item));
    }
}

// ---- 0x101b8fb0: a club and a person with three words ----
void person_texts(const Scenario& sc, std::vector<Case>& cases, Rng& rng) {
    constexpr std::uint32_t flags[] = {1, 0, 0xff, 0x100, 0x80, 0x101, 0x300, 0x1, 0x2, 0x7f};
    for (unsigned n = 0; n < 240; ++n) {
        Builder b{sc, rng};
        b.message({b.club(), b.person(), b.word(), b.word(), b.word()});
        b.registers(kPerson, flags[n % std::size(flags)]);
        b.sinks(40);
        if (rng.chance(60)) b.item.answers.push_back({person_shown, rng.below(2)});
        b.item.label = "person text " + std::to_string(n);
        cases.push_back(std::move(b.item));
    }
}

// ---- 0x101b8c10: a club, a competition and a kind byte ----
void kind_texts(const Scenario& sc, std::vector<Case>& cases, Rng& rng) {
    constexpr std::uint32_t flags[] = {1, 0, 0xff, 0x100, 0x80, 0x101};
    constexpr std::uint32_t kinds[] = {3, 2, 0, 0xffffffffu, 0xfffffffeu, 1, 0x80, 0x103, 0x1ff, 0x1fe, 0x100, 4, 0xfd, 0x7f};
    for (unsigned n = 0; n < 300; ++n) {
        Builder b{sc, rng};
        const auto club = b.club();
        b.message({club, b.competition(), kinds[n % std::size(kinds)]});
        b.registers(kKind, flags[n % std::size(flags)]);
        b.nation_shape(club, n % 5 == 3 ? 1 : 0);
        b.sinks(40);
        b.item.label = "kind text " + std::to_string(n);
        cases.push_back(std::move(b.item));
    }
}

// ---- 0x101b70b0: a club, a code (a halfword) and a competition ----
void code_texts(const Scenario& sc, std::vector<Case>& cases, Rng& rng) {
    constexpr std::uint32_t flags[] = {1, 0, 0xff, 0x100, 0x80, 0x101};
    // Every comparison of the dispatch at, above and below, and the halfword's sign extension from the high bits.
    constexpr std::uint32_t codes[] = {0x78,  0xffffffffu, 0xfffffffeu, 0xfffffffdu, 0xfffffffcu, 0x14, 0, 0x8c, 0x82, 0x96, 1, 5, 0x13, 0x15,
                                       0x79,  0x7f,        0xfffffffbu, 0xffffff9cu, 0x1000,      0x8000, 0x10078, 0x1ffff, 0x8c8c, 0x83, 0x8b,
                                       0x8d,  0x95,        0x97,        0xfffffffau, 0x10014,     0x7fff, 0xffff8000u, 0x12};
    const auto leagues = sc.global(league_cell);
    (void)leagues;
    for (unsigned n = 0; n < 420; ++n) {
        Builder b{sc, rng};
        const auto club = b.club();
        const auto code = codes[n % std::size(codes)];
        // The subject: a competition, or -1 (the club's own text) in a third of the cases; for -2 an index into the league
        // table, whose object's method is answered or run.
        auto subject = rng.chance(30) ? 0xffffffffu : b.competition();
        if (code == 0xfffffffeu) subject = rng.chance(65) ? b.league_object_index() : rng.below(40);
        b.message({club, code, subject});
        b.registers(kCode, flags[n % std::size(flags)]);
        b.nation_shape(club, n % 6 == 5 ? 1 : 0);
        b.club_tests(40);
        if (code == 0xfffffffeu && rng.chance(80)) {
            // The table's object at the subject: one of the case's own whose method answers false, true or the object.
            const auto what = rng.below(3);
            b.fake_league(subject, what == 0 ? answers_false : what == 1 ? answers_true : answers_object);
        }
        b.sinks(40);
        b.item.label = "code text " + std::to_string(n);
        cases.push_back(std::move(b.item));
    }
}

// The value the club's strength squared makes the text's comparison turn at: slope * strength^2 + base (TOC -0x536c).
double turning_point(const Scenario& sc, std::uint32_t club) {
    const auto scales = sc.toc(scales_cell);
    const auto read = [&](std::uint32_t at) { return std::bit_cast<double>(std::uint64_t(sc.s.memory.read<8>(at))); };
    const double strength = double(std::int16_t(sc.s.memory.read<2>(sc.club(club) + 0x1ec)));
    return std::fma(read(scales + 0x70), strength * strength, read(scales + 0x2b8));
}

// ---- 0x101b7de0: a club's message by the kind, the value against the club's strength, and the flags ----
void message_texts(const Scenario& sc, std::vector<Case>& cases, Rng& rng) {
    constexpr std::uint32_t flags[] = {1, 0, 0xff, 0x100, 0x80, 0x101, 0x300};
    constexpr std::uint32_t kinds[] = {0, 1, 2, 0xffffffffu, 0x100, 0x101, 0x80, 3, 0x1ff, 0xff, 0};
    constexpr std::uint32_t phrases[] = {0, 1, 2, 4, 8, 0x40, 0x10, 0x20, 0x400, 0x100, 0x800, 0x801, 0x404, 0x2c0, 0xffff, 0x8000};
    for (unsigned n = 0; n < 700; ++n) {
        Builder b{sc, rng};
        const auto kind = kinds[n % std::size(kinds)];
        // Kind 0 asks the club's phrase, which may ask the league's method: most of those cases use a club whose league has an object.
        const auto club = kind == 0 && rng.chance(60) ? b.loaded_club() : b.club();
        // The value: around the turning point (and the 50000 bound), sometimes anything.
        const double point = turning_point(sc, club);
        std::uint32_t value;
        switch (rng.below(8)) {
        case 0: value = std::uint32_t(std::int32_t(std::clamp(point, -2e9, 2e9))); break;
        case 1: value = std::uint32_t(std::int32_t(std::clamp(point, -2e9, 2e9)) + 1); break;
        case 2: value = std::uint32_t(std::int32_t(std::clamp(point, -2e9, 2e9)) - 1); break;
        case 3: value = rng.pick<std::uint32_t>({0xc34f, 0xc350, 0xc351, 50000, 0xffff3cb0u}); break;
        case 4: value = std::uint32_t(std::int32_t(std::clamp(point, -2e9, 2e9)) + 2 + std::int32_t(rng.below(1000))); break;
        case 5: value = std::uint32_t(std::int32_t(std::clamp(point, -2e9, 2e9)) - 2 - std::int32_t(rng.below(1000))); break;
        case 6: value = rng.pick<std::uint32_t>({0u, 0x7fffffffu, 0x80000000u, 0xffffffffu}); break;
        default: value = rng.next(); break;
        }
        b.message({club, kind, value, phrases[(n / 3) % std::size(phrases)] | (rng.chance(15) ? 0xffff0000u : 0), rng.pick<std::uint32_t>({0, 1, 0x100, 0xff, 0x80000000u})});
        b.registers(kMessage, flags[n % std::size(flags)]);
        b.nation_shape(club, n % 7 == 4 ? 1 : n % 11 == 6 ? 2 : n % 13 == 8 ? 3 : n % 17 == 9 ? 4 : 0);
        b.club_tests(55);
        if (rng.chance(40) && sc.r32(sc.club(club) + club_league))
            b.fake_league(sc.r32(sc.r32(sc.club(club) + club_league)), rng.chance(50) ? answers_false : answers_true);
        if (rng.chance(10)) b.put(4, sc.club(club) + club_league, 0);
        b.sinks(40);
        b.item.label = "message text " + std::to_string(n);
        cases.push_back(std::move(b.item));
    }
}

// ---- 0x101b94d0: the match result item ----
void match_texts(const Scenario& sc, std::vector<Case>& cases, Rng& rng) {
    // The short text: every combination of the six bits of field 0 it tests.
    constexpr std::uint32_t bits[] = {0x40, 8, 0x20, 1, 2, 0x1000};
    unsigned n = 0;
    for (std::uint32_t mask = 0; mask < 64; ++mask) {
        std::uint32_t field = rng.chance(20) ? 0xfffe0000u : 0;
        for (unsigned b = 0; b < 6; ++b)
            if (mask >> b & 1) field |= bits[b];
        Builder b{sc, rng};
        b.message({field, b.club(), b.club()});
        b.registers(kMatch, rng.pick<std::uint32_t>({0, 0x100, 0x300, 0xff00}));
        b.sinks(40);
        b.item.label = "match short " + std::to_string(n++);
        cases.push_back(std::move(b.item));
    }
    constexpr std::uint32_t codes[] = {0x401, 0x501, 0x442, 0x808, 0xa10, 0x1234, 0, 0x400, 0x800, 0x482, 0x488, 0x6a0, 0x810};
    constexpr std::uint32_t flags[] = {1, 0xff, 0x80, 0x101, 0x7f};
    for (unsigned k = 0; k < 360; ++k) {
        Builder b{sc, rng};
        // Two values whose order and equality the text's range uses, the byte fields with and without their sign bits.
        const auto pair = k % 4;
        std::uint32_t low = rng.below(8), high = pair == 0 ? low : pair == 1 ? low + 1 : low + 3;
        if (pair == 3) std::swap(low, high);
        if (rng.chance(10)) low = rng.pick<std::uint32_t>({0xffffffffu, 0x80000000u, 0x7fffffffu}), high = rng.below(3);
        const auto person_id = [&] { return rng.chance(35) ? 0xffffffffu : b.person(); };
        const auto byte = [&] { return rng.pick<std::uint32_t>({0, 1, 2, 0xfe, 0x80, 0xff, 0x101, 0xffffff7fu}); };
        const auto club_a = b.club(), club_b = b.club();
        b.message({codes[k % std::size(codes)], club_a, club_b, low, high, rng.below(1000), byte(), rng.next(), person_id(), person_id(),
                   person_id(), rng.pick<std::uint32_t>({0, 1, 2, 5, 0xffffffffu}), byte(), byte(), byte(), byte(), byte(), byte(),
                   rng.below(28) + 1, rng.below(2000), b.competition(), rng.below(28) + 1, rng.below(2000), rng.below(100),
                   rng.next() & 0xffff, rng.below(100), rng.below(5), rng.below(5), rng.below(1000)});
        b.registers(kMatch, flags[k % std::size(flags)]);
        b.sinks(40);
        const auto check = rng.below(4);
        if (check < 3) b.item.answers.push_back({fixture_check, check == 2 ? 1u : check ? 0x100u : 0u});
        b.item.label = "match text " + std::to_string(k);
        cases.push_back(std::move(b.item));
    }
}
}

MANAGER_MANAGER_CASES("news_b") {
    if (scenario.match || !scenario.global(club_total) || scenario.global(club_total) < 40 || scenario.people() < 40 ||
        !scenario.toc(reserve_cell))
        return;
    Rng rng{0x5b0f1e5eed};
    // Interleaved so the call-trace and mutation samples (the first cases of each entry and every 64th) see every family.
    std::vector<Case> a, b, c, d, e, f;
    phrases(scenario, a, rng);
    person_texts(scenario, b, rng);
    kind_texts(scenario, c, rng);
    code_texts(scenario, d, rng);
    message_texts(scenario, e, rng);
    match_texts(scenario, f, rng);
    for (auto* list : {&a, &b, &c, &d, &e, &f})
        for (auto& item : *list) cases.push_back(std::move(item));
}
}
