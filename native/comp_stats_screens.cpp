// COMP_STATS.CPP block 4b, the texts of the competition-statistics screens and printouts (tools/comp_stats_audit.py): COMP_SCREENS
// and PRINTOUTS ask for the title of a statistic, the text of one value of a club or player row, the name of a record and its
// sentence. Native-first like blocks 1 to 4a, but these routines only run for screens, so they keep the full image: the original's
// frame (its buffers at their offsets, the temporaries it leaves on the stack), the non-volatile registers it holds at each call (the
// callees save them) and every callee it calls, with the arguments it sets (a register left as it was is left). Each call below is
// `bl(address of the original's bl, routine)`; the sites are the listing's. The record sentence (0x1045a9d0) is the twin of the news
// text (comp_stats_news.cpp): the helpers they share are in comp_stats_text.hpp, but its kinds differ (a record's season, the club
// row's own dates, 0x10715e00's short dates, 0x1030db50's round names), so each is written from its own listing.
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"
#include "comp_stats_text.hpp"
#include "guest_fpu.hpp"
#include <initializer_list>

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;
using namespace text;

constexpr u32 season_text = 0x101924b0, short_date = 0x10715e00, round_text = 0x1030db50, concat = 0x1077dc60;
constexpr std::int32_t doubles_cell = -0x498c;
u32 at(const Frame& frame, u32 offset) { return frame.at(std::int32_t(offset)); }

// ---- The titles: a table of format strings picked by a kind ---------------------------------------------------------------------------

struct Title {
    u32 entry, minimum;              // the entry and the smallest buffer size (a signed compare)
    u32 first_at, first_line;        // the assertion of a null buffer or a size under the minimum
    u32 default_at, default_line;    // the assertion of a kind outside the table
    unsigned count;                  // the kinds 1..count
    const u32* calls;                // the bl of each kind's formatting call
    const u32* formats;              // the pool offset of each kind's format
};

bool title(Cpu& c, const Title& t, std::int8_t kind, u32 out, std::int32_t size) {
    Frame frame(c, t.entry, 0xa0, {.first_gpr = 29});
    c.set({{29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
    if (out == 0 || size < std::int32_t(t.minimum)) {
        assertion(c, frame, t.first_at, 0x68, 0x40, t.first_line, {});
        return false;
    }
    c.put8(out, 0);
    if (kind < 1 || kind > std::int8_t(t.count)) {
        assertion(c, frame, t.default_at, 0x48, 0x38, t.default_line, {});
        return false;
    }
    c.set({{3, out}, {4, pool(c) + t.formats[kind - 1]}});
    c.call(fn::format, t.calls[kind - 1] + 4);
    c.set(3, 1);
    return true;
}

constexpr u32 club_title_calls[] = {0x104578bc, 0x104578d0, 0x104578e4, 0x104578f8, 0x1045790c, 0x10457920, 0x10457934, 0x10457948, 0x1045795c,
                                    0x10457970, 0x10457984, 0x10457998, 0x104579ac, 0x104579c0, 0x104579d4, 0x104579e8, 0x104579fc};
constexpr u32 club_title_formats[] = {0x435, 0x43b, 0x44e, 0x453, 0x45d, 0x467, 0x478, 0x48a, 0x49f, 0x4b5, 0x4bb, 0x4c4, 0x4ce, 0x4e1, 0x4f1, 0x501, 0x50e};
constexpr u32 player_title_calls[] = {0x10457b3c, 0x10457b50, 0x10457b64, 0x10457b78, 0x10457b8c, 0x10457ba0, 0x10457bb4, 0x10457bc8, 0x10457bdc,
                                      0x10457bf0, 0x10457c04, 0x10457c18, 0x10457c40, 0x10457c54, 0x10457c68, 0x10457c7c, 0x10457c2c};
constexpr u32 player_title_formats[] = {0x518, 0x4b5, 0x4bb, 0x4c4, 0x524, 0x52c, 0x537, 0x545, 0x54f, 0x501, 0x50e, 0x55a, 0x576, 0x586, 0x595, 0x5a5, 0x567};
constexpr u32 scope_title_calls[] = {0x1045a478, 0x1045a48c};
constexpr u32 scope_title_formats[] = {0x643, 0x64c};
constexpr u32 record_title_calls[] = {0x1045a5cc, 0x1045a5e0, 0x1045a5f4, 0x1045a608, 0x1045a61c, 0x1045a630, 0x1045a644, 0x1045a658, 0x1045a66c, 0x1045a680, 0x1045a694,
                                      0x1045a6a8, 0x1045a6bc, 0x1045a6d0, 0x1045a6e4, 0x1045a6f8, 0x1045a70c, 0x1045a720, 0x1045a734, 0x1045a748, 0x1045a75c, 0x1045a770};
constexpr u32 record_title_formats[] = {0x654, 0x666, 0x677, 0x687, 0x69a, 0x6b0, 0x6c3, 0x6d5, 0x6f0, 0x6fc, 0x711,
                                        0x727, 0x73e, 0x758, 0x773, 0x782, 0x796, 0x7a3, 0x7ba, 0x7cc, 0x7dd, 0x7ed};
constexpr Title club_titles{0x10457800, 0x33, 0x10457848, 0x7b5, 0x10457a1c, 0x838, 17, club_title_calls, club_title_formats};
constexpr Title player_titles{0x10457a80, 0x33, 0x10457ac8, 0x84b, 0x10457c9c, 0x8ce, 17, player_title_calls, player_title_formats};
constexpr Title scope_titles{0x1045a3c0, 0x32, 0x1045a408, 0xdf0, 0x1045a4ac, 0xe0a, 2, scope_title_calls, scope_title_formats};
constexpr Title record_titles{0x1045a510, 0x32, 0x1045a558, 0xe1d, 0x1045a790, 0xec3, 22, record_title_calls, record_title_formats};

// ---- The text of a statistic's value in a club row -----------------------------------------------------------------------------------

// The results kinds 3, 4 and 5 build four small texts (a win, a score draw, a draw, a loss) and put them one after the other into
// the buffer, one for each of the row's five bytes (a byte's value says which).
struct Results {
    u32 first_byte;                 // the row's first byte (kind 3: 0x0c, 4: 0x11, 5: 0x16)
    u32 formats[4], concats[4];     // the bl of each outcome's sprintf and of its concatenation
};
constexpr Results results_of[] = {
    {0x0c, {0x10458de8, 0x10458df8, 0x10458e08, 0x10458e18}, {0x10458e48, 0x10458e60, 0x10458e78, 0x10458e90}},
    {0x11, {0x10458eb0, 0x10458ec0, 0x10458ed0, 0x10458ee0}, {0x10458f10, 0x10458f28, 0x10458f40, 0x10458f58}},
    {0x16, {0x10458f78, 0x10458f88, 0x10458f98, 0x10458fa8}, {0x10458fd8, 0x10458ff0, 0x10459008, 0x10459020}},
};
constexpr u32 result_formats[4] = {0x5c3, 0x5da, 0x5f7, 0x60f};   // W<%s - COMMENT - won>, X<..score draw>, D<..drawn>, L<..lost>
constexpr u32 result_slots[4] = {0x44, 0x40, 0x3c, 0x38};         // the frame's four words the outcomes go to
constexpr std::int32_t result_codes[4] = {3, 2, 1, -3};           // a byte's value for each
// Kinds 6..17 that print one count: (offset, bl of the call, a word); kind 12 prints two figures and has its own code.
struct Count {
    u32 offset, call;
    bool word;
};
constexpr Count club_counts[] = {{0x1c, 0x10459040, true},  {0x30, 0x10459058, true},  {0x44, 0x10459070, true},  {0x58, 0x10459088, true},
                                 {0x6c, 0x104590a0, false}, {0x6d, 0x104590b8, false}, {0, 0, false},             {0x70, 0x1045910c, false},
                                 {0x71, 0x10459124, false}, {0x72, 0x1045913c, false}, {0x73, 0x10459154, false}, {0x74, 0x1045916c, false}};

// ---- The text of a statistic's value in a player row ---------------------------------------------------------------------------------

// Kinds 5..12 print a byte of the row; kinds 1 and 4 print two figures. (offset, bl of the call) from kind 2.
struct Byte {
    u32 offset, call;
};
constexpr Byte player_bytes[] = {{0x0e, 0x1045939c}, {0x0f, 0x104593b4}, {0, 0},           {0x12, 0x10459408}, {0x13, 0x10459420}, {0x14, 0x10459438},
                                 {0x15, 0x10459450}, {0x16, 0x10459468}, {0x17, 0x10459480}, {0x18, 0x10459498}, {0x19, 0x104594b0}};

// The club's games for a player's ratio: the club of the row (null: an assertion, and no games), its row of this competition and the
// statistic 1 of that row. `site` is the case's own bls and frame offsets.
struct Games {
    u32 assertion_at, name, extension, find_at, value_at;
};
constexpr Games games_of[] = {
    {0x104594e4, 0xf8, 0x58, 0x1045952c, 0x10459540},  // kind 17
    {0x10459604, 0xd8, 0x50, 0x1045964c, 0x10459660},  // kind 13
    {0x10459758, 0xb8, 0x48, 0x104597a0, 0x104597b4},  // kind 14
    {0x10459880, 0x98, 0x40, 0x104598c8, 0x104598dc},  // kind 15
    {0x104599a8, 0x78, 0x38, 0x104599f0, 0x10459a04},  // kind 16
};
}

bool club_statistic_title(Cpu& c, std::int8_t kind, std::uint32_t out, std::int32_t size) { return title(c, club_titles, kind, out, size); }
bool player_statistic_title(Cpu& c, std::int8_t kind, std::uint32_t out, std::int32_t size) { return title(c, player_titles, kind, out, size); }
bool scope_title(Cpu& c, std::int8_t kind, std::uint32_t out, std::int32_t size) { return title(c, scope_titles, kind, out, size); }
bool record_title(Cpu& c, std::int8_t kind, std::uint32_t out, std::int32_t size) { return title(c, record_titles, kind, out, size); }

bool club_statistic_text(Cpu& c, std::uint32_t row, std::uint32_t kind, std::uint32_t out, std::int32_t size, std::uint32_t mode) {
    Frame frame(c, 0x10458c10, 0xe0, {.first_gpr = 25});
    u32 r26 = kind;
    const auto hold = [&] { c.set({{25, row}, {26, r26}, {27, out}, {28, mode}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}}); };
    const auto call = [&](u32 site, u32 routine) {
        hold();
        c.call(routine, site + 4);
    };
    // The count into the buffer: r3 the buffer, r4 the format at pool + `format`, r5 the count.
    const auto say = [&](u32 site, u32 format, u32 value) {
        c.set({{3, out}, {4, pool(c) + format}, {5, value}});
        call(site, fn::plain_format);
    };
    hold();
    if (out == 0 || size < 0x33) {
        assertion(c, frame, 0x10458c5c, 0xa0, 0x58, 0xac4, {});
        return false;
    }
    // The default text, "----" for the kinds 2..5 and "0" for the others; r5 and r6 hold the flags the original computes (kinds 3 and 4;
    // then also 5; then also 2) when the copy (a leaf that changes r0, r4 and r5) is called.
    const auto low = std::uint8_t(kind);
    const bool in_3_4 = std::uint8_t(low - 3) <= 1, in_3_to_5 = in_3_4 || low == 5, in_2_to_5 = in_3_to_5 || low == 2;
    c.set({{3, out}, {4, pool(c) + (in_2_to_5 ? 0x5b5u : 0x5bau)}, {5, in_3_to_5 ? 1u : 0u}, {6, in_3_4 ? 1u : 0u}});
    call(0x10458d18, fn::copy_name);
    if (row == 0) {
        assertion(c, frame, 0x10458d38, 0x80, 0x50, 0xacf, {});
        return false;
    }
    const auto k = std::int8_t(kind);
    if (k < 1 || k > 17) {
        assertion(c, frame, 0x1045918c, 0x60, 0x48, 0xb96, {});
        return false;
    }
    switch (k) {
    case 1: say(0x10458da8, 0x5bc, c.u8(row + 4)); break;
    case 2: {
        const auto games = c.u8(row + 5);
        c.set(5, games);
        if (games != 0) say(0x10458dd0, 0x5bf, u32(c.i32(row + 8) / std::int32_t(games)));
        break;
    }
    case 3:
    case 4:
    case 5: {
        const auto& r = results_of[k - 3];
        for (int n = 0; n < 4; ++n) {
            c.set({{3, at(frame, result_slots[n])}, {4, pool(c) + result_formats[n]}, {5, pool(c) + 0x5d9}});
            call(r.formats[n], fn::format);
        }
        c.put8(out, 0);
        for (std::int32_t index = 4; index >= 0; --index) {
            r26 = u32(index);
            const auto value = std::int32_t(std::int8_t(c.u8(row + r.first_byte + u32(index))));
            for (int n = 0; n < 4; ++n) {
                if (value != result_codes[n]) continue;
                c.set({{3, out}, {4, at(frame, result_slots[n])}});
                call(r.concats[n], concat);
                break;
            }
        }
        r26 = u32(-1);
        c.compare(0, -1, 0);
        break;
    }
    case 12:
        c.set(5, c.u8(row + 0x6e));
        if (c.u8(row + 0x6e) != 0 && std::uint8_t(mode) != 0) {
            c.set({{3, out}, {4, pool(c) + 0x626}, {6, c.u8(row + 0x6f)}});
            call(0x104590e4, fn::plain_format);
        } else {
            say(0x104590f4, 0x5bc, c.u8(row + 0x6e));
        }
        break;
    default: {
        const auto& count = club_counts[k - 6];
        say(count.call, 0x5bc, count.word ? c.u32(row + count.offset) : c.u8(row + count.offset));
        break;
    }
    }
    c.set(3, 1);
    return true;
}

bool player_statistic_text(Cpu& c, std::uint32_t stats, std::uint32_t row, std::uint32_t kind, std::uint32_t out, std::int32_t size,
                           std::uint32_t mode) {
    Frame frame(c, 0x104591e0, 0x1d0, {.first_gpr = 22, .gpr_offset = -0x38, .first_fpr = 31});
    u32 r23 = c.r(23);
    const auto hold = [&] {
        c.set({{22, mode}, {23, r23}, {24, c.toc(toc::clubs)}, {25, flag(c)}, {26, singles(c)}, {27, buffer(c)}, {28, stats}, {29, pool(c)},
               {30, out}, {31, row}});
    };
    const auto call = [&](u32 site, u32 routine) {
        hold();
        c.call(routine, site + 4);
    };
    const auto say = [&](u32 site, u32 format, std::initializer_list<u32> registers) {
        c.set({{3, out}, {4, pool(c) + format}});
        unsigned n = 5;
        for (const auto value : registers) c.set(n++, value);
        call(site, fn::plain_format);
    };
    hold();
    if (out == 0 || size < 0x33) {
        assertion(c, frame, 0x10459238, 0x158, 0x70, 0xbe5, {});
        return false;
    }
    r23 = ext(std::uint8_t(kind));
    const auto k = std::int8_t(kind);
    // The default text: "---" for kinds 13 and 16, "----" for 14, 15 and 17, "0" for the others.
    const bool dashes = k == 0x10 || k == 0xd, longer = (k > 0xd && k < 0x10) || k == 0x11;
    c.set({{3, out}, {4, pool(c) + (dashes ? 0x62eu : longer ? 0x5b5u : 0x5bau)}});
    call(dashes ? 0x104592b4 + 8 : longer ? 0x104592ac : 0x104592cc, fn::copy_name);
    if (row == 0) {
        assertion(c, frame, 0x104592ec, 0x138, 0x68, 0xbfd, {});
        return false;
    }
    if (k < 1 || k > 17) {
        assertion(c, frame, 0x10459af8, 0x118, 0x60, 0xcc7, {});
        return false;
    }
    guest::Fpu fpu(c);
    const auto doubles = c.toc(doubles_cell), singles_at = singles(c);
    const auto bias = [&] { return c.f64(doubles + 8); };
    const auto two_to_52 = [&] { return c.f64(doubles + 0x18); };
    // The games of the club of the row (kinds 13..17), in f1: the club's record (null: an assertion, and no games), the club's row of
    // this competition (0x10459b50, found in r3 and copied by `or.` into r4) and its statistic 1 (0x10457dc0); a lookup that finds
    // nothing, or a null club, leaves the single at +4. Both lookups are the original's, called as it calls them.
    const auto club_games = [&](const Games& g) {
        const auto none = double(c.f32(singles_at + 4));
        const auto club = c.u32(c.toc(toc::clubs)) + c.u32(row + player_row::club) * club_record_size;
        c.set(4, club);
        c.compare(0, std::int32_t(club), 0);
        if (club == 0) {
            c.set({{3, c.u32(c.toc(toc::clubs))}});
            hold();
            assertion(c, frame, g.assertion_at, g.name, g.extension, 0x8e2, {});
            c.set_f(1, none);
            return;
        }
        c.set(3, stats);
        call(g.find_at, 0x10459b50);
        const auto found = c.r(3);
        c.set(4, found);
        c.compare(0, std::int32_t(found), 0);
        if (found == 0) {
            c.set_f(1, none);
            return;
        }
        c.set({{3, stats}, {5, 1}});
        call(g.value_at, 0x10457dc0);
    };
    // The minutes against 35 a club game (the single at +8 times the games): false is the "less" that ends the text. `in`: the
    // registers the original holds there (kinds 13 and 16 keep the minutes in r5, 14 and 15 in r3).
    const auto enough_minutes = [&](u32 hi, bool word_in_r5) {
        const auto minutes = c.u32(row + player_row::minutes);
        const auto games = c.f(1);
        if (word_in_r5) c.set({{5, minutes}, {4, doubles}, {3, minutes ^ 0x80000000u}});
        else c.set({{3, minutes}, {6, 0x43300000}, {7, doubles}});
        c.put32(at(frame, hi + 4), minutes ^ 0x80000000u);
        c.put32(at(frame, hi), 0x43300000);
        const auto played = fpu.fsubs(c.f64(at(frame, hi)), bias());
        const auto needed = fpu.fmuls(double(c.f32(singles_at + 8)), games);
        c.set_f(1, played);
        fpu.fcmp(0, played, needed);
        return !(played < needed);
    };
    // The whole-number percent text: 100 * (the numerator halfword) / the denominator halfword, truncated, "%d%%".
    const auto percent = [&](std::int32_t numerator, std::int32_t denominator, u32 first_hi, u32 second_hi, u32 result_at, u32 site) {
        c.put32(at(frame, first_hi), 0x43300000);
        c.put32(at(frame, first_hi + 4), u32(numerator) ^ 0x80000000u);
        c.put32(at(frame, second_hi), 0x43300000);
        c.put32(at(frame, second_hi + 4), u32(denominator) ^ 0x80000000u);
        const auto top = fpu.fmuls(double(c.f32(singles_at + 0xc)), fpu.fsubs(c.f64(at(frame, first_hi)), bias()));
        const auto bottom = fpu.fsubs(c.f64(at(frame, second_hi)), bias());
        const auto truncated = fpu.fctiwz(0, fpu.fdivs(top, bottom));
        c.put64(at(frame, result_at), truncated);
        say(site, 0x638, {c.u32(at(frame, result_at + 4))});
    };
    // The ratio text of a count (a halfword) per appearance (a byte at +0xc), "%3.1f" or "%4.2f": the double goes through the stack.
    const auto ratio = [&](std::int32_t numerator, u32 appearances, u32 numerator_hi, u32 appearances_hi, u32 format, u32 site) {
        c.put32(at(frame, numerator_hi), 0x43300000);
        c.put32(at(frame, numerator_hi + 4), u32(numerator) ^ 0x80000000u);
        c.put32(at(frame, appearances_hi + 4), appearances);
        c.put32(at(frame, appearances_hi), 0x43300000);
        const auto top = fpu.fsubs(c.f64(at(frame, numerator_hi)), bias());
        const auto bottom = fpu.fsubs(c.f64(at(frame, appearances_hi)), two_to_52());
        c.put_f64(at(frame, 0x20), fpu.fdivs(top, bottom));
        const auto high = c.u32(at(frame, 0x20)), low = c.u32(at(frame, 0x24));
        c.set({{3, out}, {4, pool(c) + format}, {5, high}, {6, low}});
        call(site, fn::plain_format);
    };
    switch (k) {
    case 1: {  // the appearances and, when asked and there are some, the substitute ones
        const auto first = c.u8(row + 0xc), second = c.u8(row + 0xd);
        c.set(6, second);
        if (second != 0 && std::uint8_t(mode) != 0) say(0x10459370, 0x626, {u32(first - second), second});
        else say(0x10459384, 0x5bc, {first});
        break;
    }
    case 4: {  // the same for the +0x10 count and the +0x11 one
        const auto first = c.u8(row + 0x10);
        c.set(5, first);
        if (first != 0 && std::uint8_t(mode) != 0) say(0x104593e0, 0x626, {first, c.u8(row + 0x11)});
        else say(0x104593f0, 0x5bc, {first});
        break;
    }
    case 13: {  // percentage of +0x20 in +0x1e
        club_games(games_of[1]);
        if (!enough_minutes(0x180, true)) break;
        const std::int32_t attempts = c.i16(row + 0x1e), minutes = c.i32(row + player_row::minutes);
        c.set(6, u32(attempts));
        c.compare(0, attempts, 0x14);
        if (attempts <= 20) break;
        c.compare(0, attempts, 0x1f4);
        if (attempts <= 500) {
            const auto quarter = minutes / 4;
            c.compare(0, attempts, quarter);
            if (attempts <= quarter) break;
        }
        percent(c.i16(row + 0x20), attempts, 0x180, 0x188, 0x178, 0x10459724);
        break;
    }
    case 14:
    case 15: {  // +0x22 (+0x24) an appearance, from 150 minutes
        club_games(games_of[k == 14 ? 2 : 3]);
        if (!enough_minutes(0x178, false)) break;
        c.compare(0, c.i32(row + player_row::minutes), 0x96);
        if (c.i32(row + player_row::minutes) < 150) break;
        ratio(c.i16(row + (k == 14 ? 0x22 : 0x24)), c.u8(row + 0xc), 0x178, 0x180, 0x63d, k == 14 ? 0x1045984c : 0x10459974);
        break;
    }
    case 16: {  // percentage of +0x28 in +0x26
        club_games(games_of[4]);
        if (!enough_minutes(0x178, true)) break;
        const std::int32_t attempts = c.i16(row + 0x26), minutes = c.i32(row + player_row::minutes);
        c.set(6, u32(attempts));
        c.compare(0, attempts, 0x18);
        bool counted = attempts > 24;
        if (!counted) {
            c.compare(0, attempts, 4);
            if (attempts > 4) {
                const auto per = minutes / attempts;
                c.set(0, u32(per));
                c.compare(0, per, 0x2d);
                counted = per <= 45;
            }
            if (!counted) {
                c.compare(0, minutes, 0x21c);
                if (minutes > 540) {
                    c.compare(0, attempts, 10);
                    counted = attempts > 10;
                }
            }
        }
        if (!counted) break;
        percent(c.i16(row + 0x28), attempts, 0x178, 0x180, 0x188, 0x10459ad8);
        break;
    }
    case 17: {  // +0x1a an appearance, for half the club's games
        club_games(games_of[0]);
        const auto games = c.f(1);
        c.set_f(31, games);
        c.set({{3, stats}, {4, row}, {5, 1}});
        call(0x1045955c, 0x10458340);
        const auto value = c.f(1);
        c.set(5, doubles);
        const auto limit = fpu.fmul(games, c.f64(doubles + 0x20));
        fpu.fcmp(0, value, limit);
        c.set_cr(0, std::uint8_t((c.cr(0) & ~2) | ((c.cr(0) & 6) ? 2 : 0)));  // cror eq,gt,eq
        if (!(value > limit || value == limit)) break;
        const auto appearances = c.u8(row + 0xc);
        c.set(6, appearances);
        c.compare_logical(0, appearances, 0);
        if (appearances == 0) break;
        ratio(c.i16(row + 0x1a), appearances, 0x188, 0x180, 0x632, 0x104595d0);
        break;
    }
    default: {
        const auto& byte = player_bytes[k - 2];
        say(byte.call, 0x5bc, {c.u8(row + byte.offset)});
        break;
    }
    }
    c.set(3, 1);
    return true;
}

namespace {
// ---- The sentence of a record (0x1045a9d0) ---------------------------------------------------------------------------------------------

constexpr u32 frame_size = 0x2790, sentence_offset = 0x2564;

class Record : public Teller<Record> {
public:
    Record(Cpu& cpu, const Frame& frame, u32 stats, u32 block, u32 kind, u32 text)
        : Teller(cpu, frame, stats, text, block, sentence_offset), kind(kind) {
        r22 = buffer(c);
        r23 = flag(c);
    }
    // The registers the original holds at every call: r21 the kind (the caller's word), r22 and r23 the cells (and the flags of the
    // clubs' records that the kinds take into them), r24 the match cell, r25 the competitions' cell, r26 the persons' cell.
    void hold() {
        c.set({{21, kind}, {22, r22}, {23, r23}, {24, c.toc(cell_match)}, {25, c.toc(cell_competitions)}, {26, c.toc(cell_persons)}, {27, stats},
               {28, pool(c)}, {29, c.toc(toc::clubs)}, {30, text}, {31, block}});
    }
    bool tell(std::int8_t kind);

    u32 kind, r22 = 0, r23 = 0;

private:
    // The season text of the record's season halfword into `buffer`.
    void season(u32 call, u32 field, u32 buffer) {
        c.set({{3, u16(field)}, {4, c.u32(c.u32(stats + stats::competition) + 4)}, {5, local(buffer)}, {6, 0x14}});
        bl(call, season_text);
    }
    void competition_name(u32 call, u32 field, u32 buffer) {
        c.set({{3, u32(s16(field))}, {4, u32(s16(field + 2))}, {5, local(buffer)}, {6, name_size}, {7, 1}});
        bl(call, fn::competition_name);
    }
    void date_text(u32 call, u32 field, u32 buffer) {
        c.set({{3, date(field)}, {4, local(buffer)}, {5, 0x14}, {6, 0xff}});
        bl(call, short_date);
    }
    void round_name(u32 call, u32 field, u32 buffer) {
        c.set({{3, u8(field)}, {4, local(buffer)}, {5, 5}});
        bl(call, round_text);
    }
    bool named(u32 buffer) {
        const auto first = std::int8_t(c.u8(local(buffer)));
        c.compare(0, first, 0);  // extsb.
        return first != 0;
    }

    void kind1();
    struct SeasonClub {
        u32 value, club, season, buffer, season_buffer, with_season, without_season, copy, season_call, with_call, without_call, append_call, link_call;
    };
    void season_club(const SeasonClub& s);
    void kind5();
    struct Pair {
        u32 value, first_club, second_club, first_buffer, second_buffer, name_buffer, date_buffer, halfwords, date, competition;
        u32 copy_first, copy_second, name_call, date_call, named_call, unnamed_call, append_call, link_first, link_second, link_competition;
    };
    void pair(const Pair& p);
    void kind8();
    struct Match {
        u32 value, scores, score_buffer, first_club, second_club, first_buffer, second_buffer, name_buffer, date_buffer, halfwords, date, match_id;
        u32 plain_call, copy_first, copy_second, name_call, date_call, calls[4], append_call, link_first, link_second, link_competition,
            known_call, link_match;
    };
    void match(const Match& m);
    struct Dated {
        u32 value, club, first_date, second_date, club_buffer, first_buffer, second_buffer, many_format, one_format;
        u32 copy_call, first_call, second_call, many_call, one_call, append_call, link_call;
    };
    void dated(const Dated& d);
    struct RowDated {
        u32 value, club, first_date, second_date, club_buffer, first_buffer, second_buffer, many_format, one_format, row_offset, temporary;
        u32 copy_call, first_call, find_call, same_call, second_call, many_call, one_call, append_call, link_call;
    };
    void row_dated(const RowDated& d);
    void kind15();
    void kind16();
    struct PersonClub {
        u32 value, names, index, person_date, club, season, person_buffer, club_buffer, season_buffer, with_format, without_format;
        u32 person_call, copy_call, season_call, with_call, without_call, append_call, link_call, known_call, known_link;
    };
    void person_club(const PersonClub& p);
    void kind18();
    void kind20();
    struct Move {
        u32 value, names, index, person_date, range_to, range_from, person_buffer, range_buffer, first_buffer, second_buffer, round_buffer,
            name_buffer, date_buffer, first_club, second_club, round, halfwords;
        u32 person_call, range_call, copy_first, copy_second, round_call, name_call, date_call, named_call, unnamed_call, append_call, link_first,
            link_second, link_competition, known_call, known_link;
    };
    void move(const Move& m);
};

void Record::kind1() {
    if (s8(0x0) <= -1) return;
    const auto index = u32(word(0x4));
    copy_club_name(0x1045ab24, 0x249c, index);
    format(0x1045ab3c, 0x7fd, {local(0x249c), ext(u8(0x0))});
    append(0x1045ab48);
    link(0x1045ab68, 0x249c, link_club, club(index));
}

void Record::season_club(const SeasonClub& s) {
    if (s16(s.value) <= -1) return;
    const auto index = u32(word(s.club));
    copy_club_name(s.copy, s.buffer, index);
    r22 = flag_of(index);
    if (u16(s.season) != 0) {
        season(s.season_call, s.season, s.season_buffer);
        format(s.with_call, s.with_season, {ext(r22), ext(r22), u32(s16(s.value)), local(s.buffer), local(s.season_buffer)});
    } else {
        format(s.without_call, s.without_season, {ext(r22), ext(r22), u32(s16(s.value)), local(s.buffer)});
    }
    append(s.append_call);
    link(s.link_call, s.buffer, link_club, club(index));
}

void Record::kind5() {
    if (s8(0x2c) <= -1) return;
    const auto index = u32(word(0x30));
    copy_club_name(0x1045ae0c, 0x217c, index);
    r22 = flag_of(index);
    if (u16(0x34) != 0) {
        season(0x1045ae40, 0x34, 0x274);
        format(0x1045ae6c, 0x8cb, {ext(r22), ext(r22), local(0x217c), ext(u8(0x2c)), ext(u8(0x2d)), local(0x274)});
    } else {
        format(0x1045ae98, 0x936, {ext(r22), ext(r22), local(0x217c), ext(u8(0x2c)), ext(u8(0x2d))});
    }
    append(0x1045aea4);
    link(0x1045aec4, 0x217c, link_club, club(index));
}

// Kinds 6 and 7: two clubs, a competition's name and a date.
void Record::pair(const Pair& p) {
    if (word(p.value) <= -1) return;
    const auto first = u32(word(p.first_club)), second = u32(word(p.second_club));
    copy_club_name(p.copy_first, p.first_buffer, first);
    r22 = flag_of(first);
    copy_club_name(p.copy_second, p.second_buffer, second);
    r23 = flag_of(second);
    competition_name(p.name_call, p.halfwords, p.name_buffer);
    date_text(p.date_call, p.date, p.date_buffer);
    const bool has_name = named(p.name_buffer);
    argument(0, local(p.first_buffer));
    argument(1, local(p.second_buffer));
    if (has_name) {
        argument(2, local(p.name_buffer));
        argument(3, local(p.date_buffer));
        format(p.named_call, 0x986, {ext(r22), ext(r22), ext(r23), ext(r23), 0x64, u32(word(p.value))});
    } else {
        argument(2, local(p.date_buffer));
        format(p.unnamed_call, 0x9f2, {ext(r22), ext(r22), ext(r23), ext(r23), 0x64, u32(word(p.value))});
    }
    append(p.append_call);
    link(p.link_first, p.first_buffer, link_club, club(first));
    link(p.link_second, p.second_buffer, link_club, club(second));
    named(p.name_buffer);
    if (has_name) link(p.link_competition, p.name_buffer, link_competition, competition(u32(word(p.competition))));
}

// Kind 8: a club's count (a word), with the season when there is one.
void Record::kind8() {
    if (word(0x88) <= -1) return;
    const auto index = u32(word(0x8c));
    copy_club_name(0x1045b23c, 0x1c04, index);
    r22 = flag_of(index);
    const auto count = u32(word(0x88));
    if (u16(0x90) != 0) {
        season(0x1045b270, 0x90, 0x238);
        c.set(7, count);
        if (std::int32_t(count) > 0) format(0x1045b298, 0xa42, {ext(r22), ext(r22), count, local(0x1c04), local(0x238)});
        else say(0x1045b2ac, fn::plain_format, 0xa8f, {pool(c) + 0x7fb});
    } else {
        c.set(7, count);
        if (std::int32_t(count) > 0) format(0x1045b2d4, 0xa92, {ext(r22), ext(r22), count, local(0x1c04)});
        else say(0x1045b2e8, fn::plain_format, 0xa8f, {pool(c) + 0x7fb});
    }
    append(0x1045b2f4);
    link(0x1045b314, 0x1c04, link_club, club(index));
}

// Kinds 9 and 10: a match, as the news tells it. Both read the mode byte at +0xc8 (kind 9's own is +0xa4).
void Record::match(const Match& m) {
    if (word(m.value) <= -1) return;
    c.set({{3, local(m.score_buffer)}, {4, pool(c) + 0xabf}, {5, ext(u8(m.scores))}, {6, ext(u8(m.scores + 1))}});
    bl(m.plain_call, fn::plain_format);
    const auto first = u32(word(m.first_club)), second = u32(word(m.second_club));
    copy_club_name(m.copy_first, m.first_buffer, first);
    r23 = flag_of(first);
    copy_club_name(m.copy_second, m.second_buffer, second);
    r22 = flag_of(second);
    competition_name(m.name_call, m.halfwords, m.name_buffer);
    date_text(m.date_call, m.date, m.date_buffer);
    const bool has_name = named(m.name_buffer);
    const bool swapped = u8(0xc8) == 2;
    argument(0, local(swapped ? m.second_buffer : m.first_buffer));
    argument(1, local(swapped ? m.first_buffer : m.second_buffer));
    if (has_name) {
        argument(2, local(m.name_buffer));
        argument(3, local(m.date_buffer));
    } else {
        argument(2, local(m.date_buffer));
    }
    format(m.calls[(has_name ? 0 : 2) + (swapped ? 0 : 1)], has_name ? 0xac5 : 0xb2a,
           {ext(r23), ext(r23), ext(r22), ext(r22), 0x64, local(m.score_buffer)});
    append(m.append_call);
    link(m.link_first, m.first_buffer, link_club, club(first));
    link(m.link_second, m.second_buffer, link_club, club(second));
    named(m.name_buffer);
    if (has_name) link(m.link_competition, m.name_buffer, link_competition, competition(u32(word(m.value))));
    c.set({{3, c.u32(c.toc(cell_match))}, {4, u32(word(m.match_id))}, {5, u32(word(m.first_club))}, {6, u32(word(m.second_club))},
           {7, u16(m.date)}, {8, u16(m.date + 2)}});
    bl(m.known_call, fn::match_known);
    c.compare(0, std::int8_t(c.r(3)), 0);
    if (std::int8_t(c.r(3)) != 0) link(m.link_match, m.score_buffer, link_match, u32(word(m.match_id)));
}

// Kinds 11 and 12: a club's count above 1 with two dates, or the one sentence below.
void Record::dated(const Dated& d) {
    const auto count = word(d.value);
    if (count <= -1) return;
    const auto index = u32(word(d.club));
    copy_club_name(d.copy_call, d.club_buffer, index);
    r22 = flag_of(index);
    c.set(7, u32(count));
    if (count > 1) {
        date_text(d.first_call, d.first_date, d.first_buffer);
        date_text(d.second_call, d.second_date, d.second_buffer);
        argument(0, local(d.second_buffer));
        format(d.many_call, d.many_format, {ext(r22), ext(r22), 0x64, u32(count), local(d.club_buffer), local(d.first_buffer)});
    } else {
        format(d.one_call, d.one_format, {ext(r22), ext(r22), u32(count), local(d.club_buffer)});
    }
    append(d.append_call);
    link(d.link_call, d.club_buffer, link_club, club(index));
}

// Kinds 13 and 14: the same with one date, which a club row that counts the same and dates the same replaces by its own text.
void Record::row_dated(const RowDated& d) {
    const auto count = word(d.value);
    if (count <= -1) return;
    const auto index = u32(word(d.club));
    copy_club_name(d.copy_call, d.club_buffer, index);
    r23 = flag_of(index);
    c.set(7, u32(count));
    if (count > 1) {
        date_text(d.first_call, d.first_date, d.first_buffer);
        hold();
        c.set({{3, stats}, {4, club(index)}});
        c.link(d.find_call + 4);
        const auto found = find_club_row(c, stats, club(index));
        c.set(3, found);
        bool same = false;
        if (found != 0 && count == c.i32(found + d.row_offset)) {
            c.put32(local(d.temporary), c.u32(found + d.row_offset + 4));
            c.put32(local(d.temporary + 4), c.u32(found + d.row_offset + 8));
            same = c.u16(local(d.temporary + 2)) == u16(d.first_date + 2) && c.i16(local(d.temporary)) == s16(d.first_date);
        }
        if (same) {
            c.set({{3, local(d.second_buffer)}, {4, pool(c) + 0xc6f}});
            bl(d.same_call, fn::copy_name);
        } else {
            date_text(d.second_call, d.second_date, d.second_buffer);
        }
        format(d.many_call, d.many_format, {ext(r23), ext(r23), u32(count), local(d.club_buffer), local(d.first_buffer), local(d.second_buffer)});
    } else {
        format(d.one_call, d.one_format, {ext(r23), ext(r23), u32(count), local(d.club_buffer)});
    }
    append(d.append_call);
    link(d.link_call, d.club_buffer, link_club, club(index));
}

// Kind 15: a person of a club, with the season when there is one.
void Record::kind15() {
    if (s8(0x13c) <= -1) return;
    person_name(0x1045bd24, 0x140, 0x136c, 0x14c);
    const auto index = u32(word(0x158));
    copy_club_name(0x1045bd40, 0x12a4, index);
    if (u16(0x15c) != 0) {
        season(0x1045bd60, 0x15c, 0x15c);
        format(0x1045bd80, 0xd79, {local(0x136c), local(0x12a4), ext(u8(0x13c)), local(0x15c)});
    } else {
        format(0x1045bda0, 0xdc4, {local(0x136c), local(0x12a4), ext(u8(0x13c))});
    }
    append(0x1045bdac);
    link(0x1045bdcc, 0x12a4, link_club, club(index));
    link_person_known(0x1045bdf0, 0x1045be18, 0x140, 0x14c, 0x150, 0x136c);
}

// Kind 16: a person, two clubs, a round and a competition.
void Record::kind16() {
    if (s8(0x160) <= -1) return;
    person_name(0x1045be50, 0x164, 0x11dc, 0x170, 2);
    const auto first = u32(word(0x190)), second = u32(word(0x194));
    copy_club_name(0x1045be6c, 0x1114, first);
    copy_club_name(0x1045be88, 0x104c, second);
    r22 = flag_of(second);
    round_name(0x1045beac, 0x18c, 0x80);
    competition_name(0x1045bec4, 0x188, 0xf84);
    date_text(0x1045bed8, 0x17c, 0x148);
    const bool has_name = named(0xf84);
    argument(0, local(0x104c));
    argument(1, local(0x80));
    if (has_name) {
        argument(2, local(0xf84));
        argument(3, local(0x148));
        format(0x1045bf2c, 0xdf4, {ext(r22), ext(r22), 0x64, ext(u8(0x160)), local(0x11dc), local(0x1114)});
    } else {
        argument(2, local(0x148));
        format(0x1045bf70, 0xe81, {ext(r22), ext(r22), 0x64, ext(u8(0x160)), local(0x11dc), local(0x1114)});
    }
    append(0x1045bf7c);
    link(0x1045bf9c, 0x1114, link_club, club(first));
    link(0x1045bfbc, 0x104c, link_club, club(second));
    named(0xf84);
    if (has_name) link(0x1045bfe8, 0xf84, link_competition, competition(u32(word(0x184))));
    link_person_known(0x1045c00c, 0x1045c034, 0x164, 0x170, 0x174, 0x11dc);
}

// Kinds 17 and 19: a person of a club with a count (a byte), the season when there is one.
void Record::person_club(const PersonClub& p) {
    if (s8(p.value) <= -1) return;
    person_name(p.person_call, p.names, p.person_buffer, p.index);
    const auto index = u32(word(p.club));
    copy_club_name(p.copy_call, p.club_buffer, index);
    if (u16(p.season) != 0) {
        season(p.season_call, p.season, p.season_buffer);
        format(p.with_call, p.with_format, {ext(u8(p.value)), local(p.person_buffer), local(p.club_buffer), local(p.season_buffer)});
    } else {
        format(p.without_call, p.without_format, {ext(u8(p.value)), local(p.person_buffer), local(p.club_buffer)});
    }
    append(p.append_call);
    link(p.link_call, p.club_buffer, link_club, club(index));
    link_person_known(p.known_call, p.known_link, p.names, p.index, p.person_date, p.person_buffer);
}

// Kind 18: the same with a fraction (a single, passed to the formatter as a double in r5 and r6).
void Record::kind18() {
    const auto fraction = c.f32(block + 0x1c4);
    const auto doubles = c.toc(doubles_cell);
    guest::Fpu(c).fcmp(0, double(fraction), c.f64(doubles + 0x10));
    c.set_f(1, double(fraction));
    c.set(3, doubles);
    if (!(double(fraction) > c.f64(doubles + 0x10))) return;
    person_name(0x1045c19c, 0x1c8, 0xd2c, 0x1d4);
    const auto index = u32(word(0x1e4));
    copy_club_name(0x1045c1b8, 0xc64, index);
    if (u16(0x1e8) != 0) {
        season(0x1045c1d8, 0x1e8, 0x120);
        c.put_f64(local(0x20), double(fraction));
        format(0x1045c208, 0xf71, {c.u32(local(0x20)), c.u32(local(0x24)), local(0xd2c), local(0xc64), ext(u8(0x1e0)), local(0x120)});
    } else {
        c.put_f64(local(0x20), double(fraction));
        format(0x1045c238, 0xfe2, {c.u32(local(0x20)), c.u32(local(0x24)), local(0xd2c), local(0xc64), ext(u8(0x1e0))});
    }
    append(0x1045c244);
    link(0x1045c264, 0xc64, link_club, club(index));
    link_person_known(0x1045c288, 0x1045c2b0, 0x1c8, 0x1d4, 0x1d8, 0xd2c);
}

// Kind 20: the same with two bytes.
void Record::kind20() {
    if (s8(0x210) <= -1) return;
    person_name(0x1045c414, 0x214, 0xa0c, 0x220);
    const auto index = u32(word(0x22c));
    copy_club_name(0x1045c430, 0x944, index);
    if (u16(0x230) != 0) {
        season(0x1045c450, 0x230, 0xf8);
        format(0x1045c478, 0x10c1, {local(0xa0c), local(0x944), ext(u8(0x210)), ext(u8(0x211)), local(0xf8)});
    } else {
        format(0x1045c4a0, 0x113d, {local(0xa0c), local(0x944), ext(u8(0x210)), ext(u8(0x211))});
    }
    append(0x1045c4ac);
    link(0x1045c4cc, 0x944, link_club, club(index));
    link_person_known(0x1045c4f0, 0x1045c518, 0x214, 0x220, 0x224, 0xa0c);
}

// Kinds 21 and 22: a person's move between two clubs, with the dates of the contract (0x100cd7c0), a round and the competition.
void Record::move(const Move& m) {
    if (word(m.value) <= -1) return;
    person_name(m.person_call, m.names, m.person_buffer, m.index, 2);
    c.set({{3, date(m.range_to)}, {4, date(m.range_from)}, {5, local(m.range_buffer)}, {6, 5}});
    bl(m.range_call, fn::date_range);
    const auto first = u32(word(m.first_club)), second = u32(word(m.second_club));
    copy_club_name(m.copy_first, m.first_buffer, first);
    copy_club_name(m.copy_second, m.second_buffer, second);
    r22 = flag_of(second);
    round_name(m.round_call, m.round, m.round_buffer);
    competition_name(m.name_call, m.halfwords, m.name_buffer);
    date_text(m.date_call, m.range_to, m.date_buffer);
    const bool has_name = named(m.name_buffer);
    argument(0, local(m.second_buffer));
    argument(1, local(m.round_buffer));
    if (has_name) {
        argument(2, local(m.name_buffer));
        argument(3, local(m.date_buffer));
        format(m.named_call, 0x119e, {ext(r22), ext(r22), 0x64, local(m.person_buffer), local(m.first_buffer), local(m.range_buffer)});
    } else {
        argument(2, local(m.date_buffer));
        format(m.unnamed_call, 0x1229, {ext(r22), ext(r22), 0x64, local(m.person_buffer), local(m.first_buffer), local(m.range_buffer)});
    }
    append(m.append_call);
    link(m.link_first, m.first_buffer, link_club, club(first));
    link(m.link_second, m.second_buffer, link_club, club(second));
    named(m.name_buffer);
    if (has_name) link(m.link_competition, m.name_buffer, link_competition, competition(u32(word(m.value))));
    link_person_known(m.known_call, m.known_link, m.names, m.index, m.person_date, m.person_buffer);
}

bool Record::tell(std::int8_t which) {
    switch (which) {
    case 1: kind1(); break;
    case 2: season_club({0x8, 0xc, 0x10, 0x23d4, 0x2b0, 0x817, 0x852, 0x1045ab98, 0x1045abcc, 0x1045abec, 0x1045ac0c, 0x1045ac18, 0x1045ac38}); break;
    case 3: season_club({0x14, 0x18, 0x1c, 0x230c, 0x29c, 0x872, 0x8ac, 0x1045ac68, 0x1045ac9c, 0x1045acbc, 0x1045acdc, 0x1045ace8, 0x1045ad08}); break;
    case 4: season_club({0x20, 0x24, 0x28, 0x2244, 0x288, 0x872, 0x8ac, 0x1045ad38, 0x1045ad6c, 0x1045ad8c, 0x1045adac, 0x1045adb8, 0x1045add8}); break;
    case 5: kind5(); break;
    case 6:
        pair({0x38, 0x50, 0x54, 0x20b4, 0x1fec, 0x1f24, 0x260, 0x48, 0x3c, 0x44, 0x1045aef4, 0x1045af20, 0x1045af4c, 0x1045af60, 0x1045afb0, 0x1045aff0,
              0x1045affc, 0x1045b01c, 0x1045b03c, 0x1045b068});
        break;
    case 7:
        pair({0x60, 0x78, 0x7c, 0x1e5c, 0x1d94, 0x1ccc, 0x24c, 0x70, 0x64, 0x6c, 0x1045b098, 0x1045b0c4, 0x1045b0f0, 0x1045b104, 0x1045b154, 0x1045b194,
              0x1045b1a0, 0x1045b1c0, 0x1045b1e0, 0x1045b20c});
        break;
    case 8: kind8(); break;
    case 9:
        match({0x9c, 0xb0, 0xa4, 0xa8, 0xac, 0x1b3c, 0x1a74, 0x19ac, 0x224, 0xa0, 0x94, 0xb4, 0x1045b344, 0x1045b360, 0x1045b38c, 0x1045b3b8, 0x1045b3cc,
               {0x1045b428, 0x1045b470, 0x1045b4bc, 0x1045b4fc}, 0x1045b508, 0x1045b528, 0x1045b548, 0x1045b574, 0x1045b594, 0x1045b5b0});
        break;
    case 10:
        match({0xc0, 0xd4, 0x98, 0xcc, 0xd0, 0x18e4, 0x181c, 0x1754, 0x210, 0xc4, 0xb8, 0xd8, 0x1045b5e0, 0x1045b5fc, 0x1045b628, 0x1045b654, 0x1045b668,
               {0x1045b6c4, 0x1045b70c, 0x1045b758, 0x1045b798}, 0x1045b7a4, 0x1045b7c4, 0x1045b7e4, 0x1045b810, 0x1045b830, 0x1045b84c});
        break;
    case 11:
        dated({0xdc, 0xf0, 0xe0, 0xe8, 0x168c, 0x1fc, 0x1e8, 0xb73, 0xbc5, 0x1045b87c, 0x1045b8b0, 0x1045b8c0, 0x1045b8f0, 0x1045b90c, 0x1045b918, 0x1045b938});
        break;
    case 12:
        dated({0xf4, 0x108, 0xf8, 0x100, 0x15c4, 0x1d4, 0x1c0, 0xbf0, 0xc43, 0x1045b968, 0x1045b99c, 0x1045b9b0, 0x1045b9dc, 0x1045b9f8, 0x1045ba04, 0x1045ba24});
        break;
    case 13:
        row_dated({0x10c, 0x120, 0x110, 0x118, 0x14fc, 0x1ac, 0x198, 0xc71, 0xcc5, 0x44, 0x50, 0x1045ba54, 0x1045ba88, 0x1045baa0, 0x1045bb04, 0x1045bb1c,
                   0x1045bb40, 0x1045bb5c, 0x1045bb68, 0x1045bb88});
        break;
    case 14:
        row_dated({0x124, 0x138, 0x128, 0x130, 0x1434, 0x184, 0x170, 0xcf4, 0xd49, 0x58, 0x48, 0x1045bbb8, 0x1045bbec, 0x1045bc04, 0x1045bc68, 0x1045bc80,
                   0x1045bca4, 0x1045bcc0, 0x1045bccc, 0x1045bcec});
        break;
    case 15: kind15(); break;
    case 16: kind16(); break;
    case 17:
        person_club({0x1a0, 0x1a4, 0x1b0, 0x1b4, 0x1bc, 0x1c0, 0xebc, 0xdf4, 0x134, 0xef2, 0xf3f, 0x1045c06c, 0x1045c088, 0x1045c0a8, 0x1045c0c8, 0x1045c0e8,
                     0x1045c0f4, 0x1045c114, 0x1045c138, 0x1045c160});
        break;
    case 18: kind18(); break;
    case 19:
        person_club({0x1ec, 0x1f0, 0x1fc, 0x200, 0x208, 0x20c, 0xb9c, 0xad4, 0x10c, 0x1038, 0x108a, 0x1045c2e8, 0x1045c304, 0x1045c324, 0x1045c344, 0x1045c364,
                     0x1045c370, 0x1045c390, 0x1045c3b4, 0x1045c3dc});
        break;
    case 20: kind20(); break;
    case 21:
        move({0x25c, 0x23c, 0x248, 0x24c, 0x254, 0x234, 0x87c, 0x78, 0x7b4, 0x6ec, 0x70, 0x624, 0xe4, 0x268, 0x26c, 0x264, 0x260, 0x1045c54c, 0x1045c560,
              0x1045c57c, 0x1045c598, 0x1045c5bc, 0x1045c5d4, 0x1045c5e8, 0x1045c638, 0x1045c678, 0x1045c684, 0x1045c6a4, 0x1045c6c4, 0x1045c6f0, 0x1045c714,
              0x1045c73c});
        break;
    case 22:
        move({0x2a0, 0x280, 0x28c, 0x290, 0x298, 0x278, 0x55c, 0x68, 0x494, 0x3cc, 0x60, 0x304, 0xd0, 0x2ac, 0x2b0, 0x2a8, 0x2a4, 0x1045c770, 0x1045c784,
              0x1045c7a0, 0x1045c7bc, 0x1045c7e0, 0x1045c7f8, 0x1045c80c, 0x1045c85c, 0x1045c89c, 0x1045c8a8, 0x1045c8c8, 0x1045c8e8, 0x1045c914, 0x1045c938,
              0x1045c960});
        break;
    default: return false;
    }
    return true;
}
}

bool record_text(Cpu& c, std::uint32_t stats, std::uint32_t which, std::uint32_t kind, std::uint32_t text) {
    Frame frame(c, 0x1045a8a0, 0x80, {.first_gpr = 26});
    u32 r30 = buffer(c);
    const auto hold = [&] { c.set({{26, stats}, {27, which}, {28, kind}, {29, text}, {30, r30}, {31, pool(c)}}); };
    hold();
    if (text == 0) {
        assertion(c, frame, 0x1045a8e0, 0x40, 0x38, 0xf08, {});
        return false;
    }
    c.set(3, text);
    hold();
    c.call(fn::text_reset, 0x1045a930);
    c.set({{3, text}, {4, pool(c) + 0x7fb}});
    hold();
    c.call(fn::text_append, 0x1045a93c);
    if (std::int8_t(which) == 1) {
        r30 = stats + stats::record_block;
    } else {
        r30 = stats + stats::best_block;
        // The best records of the leaders' kinds are made first when the block still says "no leader" (-1).
        if (std::int8_t(kind) == record_kind::club_leader) {
            if (c.i32(r30 + 0x88) == -1) {
                c.set(3, stats);
                hold();
                c.call(0x10461530, 0x1045a974);
            }
        } else if (std::int8_t(kind) == record_kind::player_leader) {
            guest::Fpu fpu(c);
            const auto value = double(c.f32(r30 + 0x1c4)), minus_one = c.f64(c.toc(doubles_cell) + 0x10);
            fpu.fcmp(0, minus_one, value);
            if (minus_one == value) {
                c.set(3, stats);
                hold();
                c.call(0x104615e0, 0x1045a99c);
            }
        }
    }
    c.set({{3, stats}, {4, r30}, {5, kind}, {6, text}});
    hold();
    c.link(0x1045a9b0);
    return tell_record(c, stats, r30, kind, text);
}

bool tell_record(Cpu& c, std::uint32_t stats, std::uint32_t block, std::uint32_t kind, std::uint32_t text) {
    Frame frame(c, 0x1045a9d0, frame_size, {.first_gpr = 21});
    Record record(c, frame, stats, block, kind, text);
    record.hold();
    if (text == 0) {
        assertion(c, frame, 0x1045aa24, 0x2e4, 0x90, 0xf47, {});
        return false;
    }
    c.set(3, text);
    record.bl(0x1045aa6c, fn::text_reset);
    c.set({{3, text}, {4, pool(c) + 0x7fb}});
    record.bl(0x1045aa78, fn::text_append);
    if (block == 0) {
        assertion(c, frame, 0x1045aa98, 0x2c4, 0x88, 0xf53, {});
        return false;
    }
    if (!record.tell(std::int8_t(kind))) {
        assertion(c, frame, 0x1045c980, 0xb0, 0x58, 0x136d, {});
        return false;
    }
    c.set(3, 1);
    return true;
}
}
