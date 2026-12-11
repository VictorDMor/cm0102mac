// MANAGER_MANAGER.CPP checker cases for the transfer block (manager_manager_transfer.hpp):
// 0x101a0c20, 0x101a27d0, 0x101a2480, 0x101b24d0 and 0x1019c590.
//
// No capture reaches these on a plain career, so the records they read are real ones of the career with the
// fields a case needs written into them (undone afterwards) or scratch records they point to: the club's
// reputation and owner (with its list of three names), the person's post and outlook, the deal (0x10082f90's
// record: kind byte +0x38, level byte +0x44), the club's row of the rating table. The routines outside the block
// are answered where a case must choose their result (the deal, the price 0x10084be0, the flag 0x1014c2e0, the
// club's level 0x100c9070, the rivals 0x100d9480/0x100d9520, the holder 0x1070c3f0, the news desk's takers) and
// run for real otherwise (the message record, the names, the formatter).
#include "manager_manager_checks.hpp"
#include "guest_abi.hpp"
#include <bit>
#include <cmath>
#include <cstdlib>
#include <algorithm>
#include <initializer_list>
#include <optional>
#include <vector>
#include <iostream>
#include <string>

namespace cm::aot::manager_manager_checks {
namespace {
constexpr std::uint32_t refusal = 0x101a0c20, apply = 0x101a27d0, reply = 0x101a2480, news = 0x101b24d0, text = 0x1019c590;
namespace routine {
constexpr std::uint32_t deal = 0x10082f90, holds = 0x1070c3f0, flag = 0x1014c2e0, price = 0x10084be0,
                        level = 0x100c9070, rival_a = 0x100d9480, rival_b = 0x100d9520, records = 0x1018c340,
                        desk_takes = 0x102cdbf0, desk_files = 0x102cc140, owner_a = 0x100db060, owner_b = 0x100dafa0,
                        club_flag = 0x100c7d00, employer = 0x10103510, relation = 0x100f55b0, tactics = 0x103f43b0,
                        keeps = 0x100d3150, days = 0x10718130;
}
// Scratch records of this block (scratch_base + ...); every case rewrites the ones it uses.
namespace scratch {
constexpr std::uint32_t table_cell = scratch_base + 0x20000, deal = scratch_base + 0x20100, owner = scratch_base + 0x20200,
                        owner_list = scratch_base + 0x20300, post = scratch_base + 0x20400, rival = scratch_base + 0x20500,
                        holder = scratch_base + 0x20600, table = scratch_base + 0x30000;
}
struct Rng {
    std::uint64_t state;
    std::uint32_t next() {
        state = state * 6364136223846793005ULL + 1442695040888963407ULL;
        return std::uint32_t(state >> 33);
    }
    std::uint32_t below(std::uint32_t n) { return next() % n; }
    bool chance(unsigned percent) { return below(100) < percent; }
    template <class T> T pick(std::initializer_list<T> values) { return *(values.begin() + below(unsigned(values.size()))); }
};
struct Put {
    Case& item;
    void operator()(unsigned size, std::uint32_t at, std::uint32_t value) const { item.memory.push_back({size, at, value}); }
};
// People whose staff record, club and names are real (indices into the person table).
std::vector<unsigned> staff_people(const Scenario& sc, std::size_t want) {
    std::vector<unsigned> found;
    for (unsigned n = 0; n < sc.people() && found.size() < want; ++n) {
        const auto p = sc.person(n);
        if (sc.r32(p + 0x1c) && sc.r32(p + 0x24) && sc.r32(p + 0x28) && sc.r32(p + 0x2c) && sc.r32(p + 0x30)) found.push_back(n);
    }
    return found;
}
// The club's price limit as 0x101a2480 computes it, for the prices a case chooses around it.
std::int32_t limit_of(const Scenario& sc, std::int16_t reputation) {
    const auto pool = sc.toc(-0x536c);
    const auto bits = [&](std::uint32_t at) { return std::bit_cast<double>((std::uint64_t(sc.r32(at)) << 32) | sc.r32(at + 4)); };
    const double scale = bits(pool + 0x60);
    const double scaled = scale * double(reputation), squared = scaled * scaled;
    if (std::isnan(squared)) return std::int32_t(0x80000000u);
    if (squared >= 2147483648.0) return 0x7fffffff;
    return std::int32_t(squared);
}

// ---- the approach routines (0x101a0c20, 0x101a27d0, 0x101a2480, 0x101b24d0) ----
struct Scene {
    unsigned person_k = 0, club_k = 4;
    std::int16_t reputation = 0x1000;
    bool deal = true;
    std::uint32_t kind_byte = 0, level_byte = 0;       // the deal's +0x38 and +0x44
    unsigned owner_mode = 0;                           // 0 none, 1 no +0x1c, 2 no +0x18, 3 list without the person, 4/5/6 holds him at +0x28/+0x2c/+0x30
    std::int64_t price_delta = 0;                      // from the limit; used unless `price` is set
    std::optional<std::uint32_t> price;
    std::uint32_t flag = 0, level_answer = 0x10;       // 0x1014c2e0 and 0x100c9070 results (r3)
    bool post = false;                                 // the person's post record (+0x14)
    std::int16_t post_rating = 0;
    std::uint32_t outlook = 0;                         // the person's +0x5c halfword
    bool record = false;                               // 0x1018c340's record
    std::uint32_t record_value = 0;
    std::uint32_t rival_a = 0, rival_b = 0;
    std::uint32_t holds_cell = 0, holds_answer = 0;    // the held object and 0x1070c3f0's result
    std::uint32_t row6 = 0x1000, row14 = 0x100, row16 = 0x100;
    std::uint32_t event_year = 2000, event_day = 1;
    std::uint32_t desk_takes = 1, amount = 0x32;
    bool real_desk = false;
    std::uint32_t junk = 0x1234;
    bool no_person = false, no_club = false;         // the register arguments 0 (the fields are still written to the real ones)
    std::optional<std::uint32_t> late_level;         // the deal's +0x44 as 0x101a27d0 reads it again, after 0x1018c340
};

Case approach_case(const Scenario& sc, std::uint32_t entry, const Scene& s, const std::vector<unsigned>& people, const std::string& label) {
    const auto person = sc.person(people[s.person_k % people.size()]), club = sc.club(s.club_k);
    Case item{.entry = entry, .label = label};
    Put put{item};
    const auto id = sc.r32(club);
    const auto row = scratch::table + id * 0x4c;
    switch (entry) {
        case refusal: case apply: item.registers = {{3, scratch::table_cell}, {4, person}, {5, club}}; break;
        case reply: item.registers = {{3, s.junk}, {4, person}, {5, club}}; break;
        default: item.registers = {{3, s.junk}, {4, person}, {5, club}, {6, s.amount}};
    }
    if (s.no_person) for (auto& [n, value] : item.registers) if (n == 4) value = 0;
    if (s.no_club) for (auto& [n, value] : item.registers) if (n == 5) value = 0;
    put(4, scratch::table_cell, scratch::table);
    put(2, row + 6, s.row6);
    put(2, row + 0x14, s.row14);
    put(2, row + 0x16, s.row16);
    put(2, club + 0x1ec, std::uint16_t(s.reputation));
    // the deal
    put(1, scratch::deal + 0x38, s.kind_byte);
    put(1, scratch::deal + 0x44, s.level_byte);
    // the owner chain
    put(4, club + 0x80, s.owner_mode == 0 ? 0 : scratch::owner);
    put(4, scratch::owner + 0x1c, s.owner_mode == 1 ? 0 : 0x77777777);
    put(4, scratch::owner + 0x18, s.owner_mode == 2 ? 0 : scratch::owner_list);
    put(4, scratch::owner_list + 0x28, s.owner_mode == 4 ? person : 0x11111111);
    put(4, scratch::owner_list + 0x2c, s.owner_mode == 5 ? person : 0x22222222);
    put(4, scratch::owner_list + 0x30, s.owner_mode == 6 ? person : 0x33333333);
    // the person's post and outlook
    put(4, person + 0x14, s.post ? scratch::post : 0);
    put(2, scratch::post + 8, std::uint16_t(s.post_rating));
    put(2, person + 0x5c, s.outlook);
    put(2, scratch::rival + 0x30, s.record_value);
    // the held object and the dates
    put(4, sc.toc(-0x7484), s.holds_cell ? scratch::holder : 0);
    const auto today = sc.toc(-0x7b80), event = sc.toc(-0x7a9c);
    put(2, today + 2, 2001);
    put(2, today, 100);
    put(2, event + 2, s.event_year);
    put(2, event, s.event_day);
    const auto limit = limit_of(sc, s.reputation);
    const auto price = s.price ? *s.price : std::uint32_t(std::int64_t(limit) + s.price_delta);
    item.answers = {{routine::deal, s.deal ? scratch::deal : 0}, {routine::holds, s.holds_answer}, {routine::flag, s.flag},
                    {routine::price, price}, {routine::level, s.level_answer}, {routine::rival_a, s.rival_a},
                    {routine::rival_b, s.rival_b}, {routine::records, s.record ? scratch::rival : 0},
                    {routine::desk_takes, s.desk_takes}};
    if (!s.real_desk) item.answers.push_back({routine::desk_files, 0});
    if (s.late_level) item.pokes.push_back({routine::records, {{1, scratch::deal + 0x44, *s.late_level}}});
    return item;
}

void approach_cases(const Scenario& sc, std::vector<Case>& cases) {
    if (sc.match) return;
    const auto people = staff_people(sc, 8);
    if (people.size() < 8) return;
    unsigned n = 0;
    const auto add = [&](std::uint32_t entry, const Scene& s, const char* what) {
        cases.push_back(approach_case(sc, entry, s, people, std::string("transfer ") + what + " " + std::to_string(n++)));
    };
    const auto all = {refusal, apply, reply, news};
    // Early exits: the deal's kind byte (kind = byte >> 2 as a signed byte), no deal, no club, no person.
    for (const auto entry : all)
        for (const std::uint32_t kind : {0x00u, 0x04u, 0x05u, 0x07u, 0x08u, 0x0cu, 0x10u, 0x14u, 0x17u, 0x18u, 0x7cu, 0x80u, 0x84u, 0xfcu, 0xfdu, 0x114u}) {
            Scene s;
            s.kind_byte = kind;
            s.level_byte = 5;
            add(entry, s, "kind");
        }
    for (const auto entry : all) {
        Scene s;
        s.deal = false;
        add(entry, s, "no deal");
    }
    // The arguments the original tests: no person, no club (the assertions of 0x101a27d0, the gate of 0x101b24d0).
    for (const auto entry : {apply, news})
        for (unsigned which = 0; which < 3; ++which) {
            Scene s;
            s.level_byte = 5;
            s.no_person = which == 0 || which == 2;
            s.no_club = which == 1 || which == 2;
            add(entry, s, "no argument");
        }
    // The deal's level read again by 0x101a27d0 after 0x1018c340 (nothing in the game changes it between the
    // reads; the poke makes the replies 0x400 and 2 meet a positive level, which only the second read decides).
    for (const std::uint32_t late : {1u, 0x32u, 0x33u, 0x7fu, 0x80u, 0xffu})
        for (const std::uint32_t level_answer : {0xeu, 0xfu})
            for (const bool prominent : {false, true}) {
                Scene s;
                s.level_byte = 0;
                s.price_delta = -1;  // reply 2 (level < 15) or 4 (level >= 15, no post): 2 only with the low level
                s.level_answer = level_answer;
                s.late_level = late;
                s.outlook = prominent ? 0x20 : 0;
                s.record = prominent;
                s.record_value = 0x5b;
                add(apply, s, "late level, low price");
                s.price_delta = 1;  // reply 0x400 (low level) or 1 (high level)
                add(apply, s, "late level, high price");
            }
    // The held object (0x101a0c20): absent, present and answering 0 or non-zero in the low byte.
    for (const std::uint32_t answer : {0u, 1u, 0x80u, 0x100u, 0xffu, 0x1ff00u})
        for (const std::uint32_t held : {0u, 1u}) {
            Scene s;
            s.holds_cell = held;
            s.holds_answer = answer;
            s.level_byte = 3;
            s.price_delta = 1;
            add(refusal, s, "held");
        }
    // The owner chain with the price around 2,500,000 (0x101a2480), and the price against the limit.
    for (const unsigned owner : {0u, 1u, 2u, 3u, 4u, 5u, 6u})
        for (const std::uint32_t price : {2499999u, 2500000u, 2500001u, 0u, 0x80000000u, 0x7fffffffu, 0xffffffffu}) {
            Scene s;
            s.owner_mode = owner;
            s.price = price;
            s.level_byte = 3;
            add(reply, s, "owner");
            add(apply, s, "owner");
        }
    Rng r{0x7ea5e1};
    const std::int16_t reputations[] = {0x1000, 0, 1, -1, 0x7fff, -0x8000, 0x2710, 0x200, 0xdac};
    for (unsigned k = 0; k < 2400; ++k) {
        Scene s;
        s.person_k = r.below(8);
        s.club_k = 3 + r.below(30);
        s.reputation = reputations[r.below(9)];
        s.kind_byte = r.pick<std::uint32_t>({0, 0, 0, 0, 8, 0x0c, 0x18, 0x80});
        s.level_byte = r.pick<std::uint32_t>({0, 1, 2, 0x31, 0x32, 0x33, 0x7f, 0x80, 0xff, 0x100 + 5});
        s.owner_mode = r.chance(20) ? 3 + r.below(4) : 0;
        s.price_delta = r.pick<std::int64_t>({-1, 0, 1, -1000000, 1000000, 17});
        if (r.chance(10)) s.price = r.pick<std::uint32_t>({0, 2499999, 2500000, 0x80000000, 0x7fffffff});
        s.flag = r.pick<std::uint32_t>({0, 1, 0x100, 0xff, 0x80});
        s.level_answer = r.pick<std::uint32_t>({0xe, 0xf, 0x10, 0x80, 0x7f, 0x10e, 0xff, 0, 0x7f0f});
        s.post = r.chance(60);
        {  // the post's rating against 0x160 * (reputation - magic), around the cut
            const auto pool = sc.toc(-0x536c);
            const auto bits = [&](std::uint32_t at) { return std::bit_cast<double>((std::uint64_t(sc.r32(at)) << 32) | sc.r32(at + 4)); };
            const double cut = bits(pool + 0x160) * double(s.reputation);
            const auto base = std::int32_t(std::floor(std::fmin(std::fmax(cut, -40000.0), 40000.0)));
            s.post_rating = std::int16_t(r.pick<std::int32_t>({base - 1, base, base + 1, base + 2, -0x8000, 0x7fff, 0, 1}));
        }
        s.outlook = r.pick<std::uint32_t>({0x1f, 0x20, 0x21, 0x80, 0xff, 0x7f, 0x100, 0x2000, 0});
        s.record = r.chance(70);
        s.record_value = r.pick<std::uint32_t>({0x5a, 0x5b, 0x5c, 0x8000, 0xffff, 0, 0x100});
        s.rival_a = r.pick<std::uint32_t>({0, 1, 0x100, 0xff});
        s.rival_b = r.pick<std::uint32_t>({0, 1, 0x100, 0xff});
        const auto edge = [&] {
            return r.pick<std::uint32_t>({0, 1, 0x7fff, 0x8000, 0xffff, 0xd8f0, 0xd8f1, 0xd8ef, 0xd8f0 + 0x1f4, 0xd8f0 + 0x3e8,
                                          0xd8f0 + 0xfa, 0x8001, 0x1000, 0x4e2, 0x4e3, 0x19, 0x1a, 0x7d, 0x7e, 0x2ee, 0x2ef});
        };
        s.row6 = edge();
        s.row14 = edge();
        s.row16 = edge();
        s.event_year = r.pick<std::uint32_t>({2000, 2000, 2000, 2000, 2001, 2002, 0xffff});
        s.event_day = r.pick<std::uint32_t>({1, 99, 100, 101, 0x7fff, 0x8000, 0xffff});
        s.desk_takes = r.pick<std::uint32_t>({1, 1, 1, 0, 0x100, 0xff});
        s.amount = r.pick<std::uint32_t>({0x32, 1, 2, 0x800, 0x7fff, 0x8000, 0xffff, 0x12345, 0xffff8001u});
        s.junk = r.next();
        add(all.begin()[k % 4], s, "scene");
        if (k % 3 == 0) add(apply, s, "scene apply");
    }
    // Each reply of 0x101a2480 with the rival tests and the row's clamp edges (0x101a27d0).
    struct Way { const char* what; std::uint32_t level_byte; std::int64_t delta; std::uint32_t level_answer; bool post; std::int16_t rating; };
    const Way ways[] = {{"high price, low level, open deal", 5, 1, 0xe, false, 0}, {"high price, low level, closed deal", 0, 1, 0xe, false, 0},
                        {"high price, high level, open deal", 5, 1, 0xf, false, 0}, {"high price, high level, closed deal", 0, 1, 0xf, false, 0},
                        {"low price, open deal, low level", 5, -1, 0xe, false, 0}, {"low price, open deal, high level", 5, -1, 0xf, false, 0},
                        {"low price, closed, high post, low level", 0, -1, 0xe, true, 0x7fff}, {"low price, closed, high post, high level", 0, -1, 0xf, true, 0x7fff},
                        {"low price, closed, no post, low level", 0, -1, 0xe, false, 0}, {"low price, closed, no post, high level", 0, -1, 0xf, false, 0}};
    for (const auto& way : ways)
        for (const std::uint32_t level_byte : {0u, way.level_byte, 0x33u, 0x32u, 1u, 0x80u})
            for (const std::uint32_t outlook : {0x1fu, 0x20u, 0x4000u})
                for (const std::uint32_t record : {0u, 0x5au, 0x5bu})
                    for (const std::uint32_t rivals : {0u, 1u, 2u, 3u}) {
                        Scene s;
                        s.level_byte = level_byte ? level_byte : way.level_byte;
                        if (way.level_byte == 0 && level_byte != 0) s.level_byte = level_byte;
                        if (way.level_byte == 5 && level_byte == 0) s.level_byte = 5;
                        s.price_delta = way.delta;
                        s.level_answer = way.level_answer;
                        s.post = way.post;
                        s.post_rating = way.rating;
                        s.outlook = outlook;
                        s.record = record != 0;
                        s.record_value = record;
                        s.rival_a = rivals & 1;
                        s.rival_b = rivals >> 1;
                        add(apply, s, way.what);
                    }
}
}


// ---- 0x1019c590: the text of the people the owner has lined up ----
// The frame's list and count byte (the owner's list routines 0x100db060 and 0x100dafa0 fill them) are written
// by a poke when each is dispatched, so each case chooses the people of both lists; the deal of a person
// (0x10082f20, run for real) is the one the case writes into the deal table: index 0 holds the club, index 1
// another, a negative index none.
struct Who {
    unsigned person = 0;                    // into the case's people
    bool post = true;
    std::int16_t rating = 0;
    std::uint32_t status = 0xb, outlook = 0, since_a = 0x1000, since_b = 0x2000;
    int home = 0;                           // 0 the club, 1 another club, 2 none (a negative deal index)
};
struct TextScene {
    unsigned club_k = 6;
    bool club = true, buffer = true, ids = true;
    unsigned owner_mode = 2;                // 0 none, 1 no +0x1c, 2 present
    std::int16_t reputation = 0x1000;
    std::uint32_t club_flag = 0, level_answer = 0x10;
    bool employer = false;
    std::uint32_t relation = 0;
    std::uint32_t tactics = 0, keeps = 0;
    bool deal = true;
    std::uint32_t deal_flag = 0;            // the deal's byte +0x54
    std::optional<std::uint32_t> days;
    std::vector<Who> first, second;
};

Case text_case(const Scenario& sc, const TextScene& s, const std::vector<unsigned>& people, const std::string& label) {
    constexpr std::uint32_t buffer = scratch_base + 0x41000, ids = scratch_base + 0x42000, posts = scratch_base + 0x44000,
                            employer = scratch_base + 0x45000, deal = scratch_base + 0x45100, owner = scratch_base + 0x45200;
    const auto club = sc.club(s.club_k);
    Case item{.entry = text, .label = label};
    Put put{item};
    item.registers = {{3, 0x4444}, {4, s.buffer ? buffer : 0}, {5, s.club ? club : 0}, {6, s.ids ? ids : 0}};
    put(1, buffer, 0x55);
    put(1, buffer + 1, 0x66);
    for (unsigned k = 0; k < 20; ++k) put(4, ids + 4 * k, 0xdddddddd);
    put(2, club + 0x1ec, std::uint16_t(s.reputation));
    put(4, club + 0x80, s.owner_mode == 0 ? 0 : owner);
    put(4, owner + 0x1c, s.owner_mode == 1 ? 0 : 0x77777777);
    // the deal table: entries 0 and 1 name the club and another club; each person's row picks one
    const auto deals = sc.r32(sc.global(-0x7b7c)), rows = sc.global(-0x7b9c);
    const auto other = s.club_k + 1;
    put(4, deals + 4, sc.r32(club));
    put(4, deals + 0x64 + 4, sc.r32(sc.club(other)));
    unsigned slot = 0;
    const auto place = [&](const std::vector<Who>& list) {
        std::vector<std::uint32_t> pointers;
        for (const auto& who : list) {
            if (who.person == ~0u) { pointers.push_back(0); continue; }
            const auto person = sc.person(people[who.person % people.size()]);
            const auto post = posts + 0x40 * slot++;
            put(4, person + 0x14, who.post ? post : 0);
            put(2, post + 0xa, std::uint16_t(who.rating));
            put(1, person + 0x62, who.status);
            put(2, person + 0x5c, who.outlook);
            put(4, person + 0x4c, who.since_a);
            put(4, person + 0x50, who.since_b);
            put(4, rows + sc.r32(person) * 0x64, who.home == 0 ? 0 : who.home == 1 ? 1 : 0xffffffffu);
            pointers.push_back(person);
        }
        return pointers;
    };
    const auto base = std::uint32_t(sc.s.r<4>(guest::reg::gpr(1))) - 0xfa0;
    const auto poke = [&](std::uint32_t entry, const std::vector<std::uint32_t>& pointers) {
        Case::Poke p{entry, {{1, base + 0x38, std::uint32_t(pointers.size())}}};
        for (unsigned k = 0; k < pointers.size(); ++k) p.writes.push_back({4, base + 0x7c + 4 * k, pointers[k]});
        item.pokes.push_back(std::move(p));
    };
    poke(routine::owner_a, place(s.first));
    poke(routine::owner_b, place(s.second));
    put(4, employer + 0, 0x1234);
    put(1, deal + 0x54, s.deal_flag);
    item.answers = {{routine::club_flag, s.club_flag}, {routine::level, s.level_answer},
                    {routine::employer, s.employer ? employer : 0}, {routine::relation, s.relation},
                    {routine::tactics, s.tactics}, {routine::keeps, s.keeps}, {routine::deal, s.deal ? deal : 0},
                    {routine::owner_a, 0}, {routine::owner_b, 0}};
    if (s.days) item.answers.push_back({routine::days, *s.days});
    return item;
}

void text_cases(const Scenario& sc, std::vector<Case>& cases) {
    if (sc.match) return;
    const auto people = staff_people(sc, 24);
    if (people.size() < 24) return;
    unsigned n = 0;
    const auto add = [&](const TextScene& s, const char* what) {
        cases.push_back(text_case(sc, s, people, std::string("transfer text ") + what + " " + std::to_string(n++)));
    };
    // The gates.
    {
        TextScene s;
        s.buffer = false;
        add(s, "no buffer");
        s = {};
        s.club = false;
        add(s, "no club");
        s = {};
        s.owner_mode = 0;
        add(s, "no owner");
        s.owner_mode = 1;
        add(s, "no staff of the owner");
        s = {};
        s.club_flag = 1;
        add(s, "club flag");
        s.club_flag = 0x100;
        add(s, "club flag, low byte clear");
        s.club_flag = 0xff;
        add(s, "club flag, low byte set");
        s = {};
        s.ids = false;
        add(s, "no ids");
    }
    Rng r{0x91ad5};
    const std::int16_t reputations[] = {1999, 2000, 0x7d0 - 1, 0xcb1, 0xcb2, 0xdab, 0xdac, 0x1000, 0x1200, 0x1400, 0, -1, 0x7fff, -0x8000, 0x1500};
    const std::uint32_t relations[] = {0xff, 0xfe, 0xfd, 0, 1, 0x7f, 0x80, 0x1fe, 0xfffffffe, 0x2ff};
    const std::uint32_t levels[] = {0xe, 0xf, 0x1e, 0x1f, 0x28, 0x29, 0x2d, 0x2e, 0x50, 0x80, 0x10e, 0, 0xff};
    for (unsigned k = 0; k < 3000; ++k) {
        TextScene s;
        s.club_k = 3 + r.below(30);
        s.reputation = reputations[r.below(15)];
        s.level_answer = levels[r.below(13)];
        s.employer = r.chance(75);
        s.relation = relations[r.below(10)];
        s.tactics = r.pick<std::uint32_t>({0, 0, 0, 1, 0x100, 0xff});
        s.keeps = r.pick<std::uint32_t>({0, 0, 0, 1, 0x100, 0xff});
        s.deal = r.chance(90);
        s.deal_flag = r.pick<std::uint32_t>({0, 0, 0, 1, 0x80, 0x100});
        if (r.chance(50)) s.days = r.pick<std::uint32_t>({0, 0x1d, 0x1e, 0x1f, 0x80000000u, 0x7fffffffu});
        s.ids = r.chance(70);
        const std::int32_t rep = s.reputation;
        const auto who = [&](bool first, int home) {
            Who w;
            w.person = r.below(24);
            w.home = home;
            w.status = r.chance(90) ? 0xb : r.pick<std::uint32_t>({0, 0xa, 0xc, 0x10b});
            w.post = r.chance(95);
            w.outlook = r.pick<std::uint32_t>({0, 0x10, 0x22, 0x23, 0x24, 0x25, 0x80, 0xff, 0x100 + 0x20, 0x4000});
            w.since_a = r.below(0x2000);
            w.since_b = r.below(0x4000);
            if (first) {
                w.rating = std::int16_t(rep + r.pick<std::int32_t>({-1, 0, 1, -100, -3000, 500}));
            } else {
                w.rating = std::int16_t(r.pick<std::int32_t>({rep - 0x2ee - 1, rep - 0x2ee, rep - 0x2ee + 1, rep + 0x2ee - 1, rep + 0x2ee,
                                                              rep + 0x2ee + 1, rep, 0x1194, 0x1195, 0x1193, 0x1200, 0x1300, -5, 0x7fff, -0x8000}));
            }
            return w;
        };
        const unsigned na = r.pick<unsigned>({0, 0, 1, 1, 2, 3, 3, 4, 5, 8, 9, 15, 16});
        for (unsigned j = 0; j < na; ++j) s.first.push_back(who(true, r.chance(90) ? 0 : r.pick<int>({1, 2})));
        const unsigned nb = r.pick<unsigned>({0, 1, 1, 2, 3, 3, 4, 7});
        for (unsigned j = 0; j < nb; ++j) s.second.push_back(who(false, r.chance(55) ? 0 : r.pick<int>({1, 1, 2})));
        // Make a good share of the people eligible: ratings near the club's, outlook below the cuts.
        if (r.chance(60)) {
            for (auto& w : s.first) { w.status = 0xb; w.post = true; w.rating = std::int16_t(rep - 1 - std::int32_t(r.below(50))); w.home = 0; }
            for (auto& w : s.second) {
                w.status = 0xb;
                w.post = true;
                w.outlook = r.pick<std::uint32_t>({0, 0x10, 0x22});
                w.rating = std::int16_t(r.chance(50) ? std::max(rep - 0x2ee + 1 + std::int32_t(r.below(0x5dc)), 0x1195) : rep + 5);
            }
            s.tactics = 0;
            s.keeps = 0;
            s.deal = true;
            s.deal_flag = 0;
        }
        // an empty slot now and then
        if (r.chance(15) && !s.first.empty()) s.first[r.below(unsigned(s.first.size()))].person = ~0u;
        if (r.chance(15) && !s.second.empty()) s.second[r.below(unsigned(s.second.size()))].person = ~0u;
        add(s, "scene");
    }
    // The real routines: the owner's lists, the people and the answers the game gives.
    for (unsigned k = 0; k < 40; ++k) {
        Case item{.entry = text, .label = "transfer text real " + std::to_string(n++)};
        constexpr std::uint32_t buffer = scratch_base + 0x41000, ids = scratch_base + 0x42000;
        item.registers = {{3, 0x4444}, {4, buffer}, {5, sc.club(2 + k)}, {6, k % 2 ? ids : 0}};
        item.memory = {{1, buffer, 0x55}};
        cases.push_back(std::move(item));
    }
}

MANAGER_MANAGER_CASES("transfer") {
    approach_cases(scenario, cases);
    text_cases(scenario, cases);
}
}
