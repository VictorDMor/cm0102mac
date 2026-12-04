// MATCH_STATS.CPP, the match record: 0x1029f920 (builds the 0xdfc-byte record from the match object) and 0x102a0f80 (the incidents'
// qsort comparator), native-first. The store, the bucket and the entry after a match are match_stats_store.cpp.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module MATCH_STATS.CPP`, ref-week: 0 routines of the unit leave bytes a reader
// reads; one reader, at 0x1029fa38, which reads the match object's stale halfwords): the record build reads the match object as it
// is, copying fields no one wrote (the object lies in a caller's frame and its unset halfwords hold what QSORT4X once left), so
// every field is read where the original reads it. The sort of the incidents runs at the original's stack pointer (this frame has
// the original's size, 0xf0, and its register save image), so QSORT4X's own leftovers fall where the original's do. Every other
// local is native.
#include "match_stats.hpp"
#include "match_stats_detail.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include <array>

namespace cm::aot::match_stats {
namespace {
using guest::Frame;
using namespace detail;

namespace global {
inline constexpr std::int32_t weather_service = -0x7aac, finance_service = -0x7ab8, squad_service = -0x7a98, tactics_service = -0x7a6c,
    club_table = -0x7be8, stadium_table = -0x7be0, default_date = -0x517c, rating_scale = -0x5184;
inline constexpr std::uint32_t club_size = 0x248, stadium_size = 0x70, stadium_person = 0x14;
}
// A match object's per-team offsets, and the lists' fields.
namespace fields {
inline constexpr std::uint32_t team_row = 0x36, referee_stride = 0xd8, referee_object = 0x7acc, referee_halves = 0x7aac, form_half = 0x1f0,
    pool_value = 0xb3b4;
inline constexpr std::uint32_t incident_count = 6, incident_rows = 0x978, incident_size = 0x14;  // the incident list object
}

// One byte or halfword copy of the record: destination offset, source offset, width.
struct Copy { std::uint32_t destination, source, width; };
// A team row's 0x34 bytes: sources are offsets of the match object (match + 0x36 per team), as the original loads them.
constexpr std::array<Copy, 44> team_copies{{
    {0x0, 0xe03d, 1}, {0x1, 0xe03c, 1}, {0x2, 0xe042, 1}, {0x3, 0xe040, 1}, {0x4, 0xe041, 1}, {0x5, 0xe043, 1}, {0x6, 0xe044, 1}, {0x7, 0xe045, 1},
    {0x8, 0xe03e, 1}, {0x9, 0xe03f, 1}, {0xa, 0xe047, 1}, {0xb, 0xe046, 1}, {0xc, 0xe048, 1}, {0xd, 0xe049, 1}, {0xe, 0xe04a, 1}, {0xf, 0xe04c, 1},
    {0x10, 0xe04b, 1}, {0x12, 0xe062, 2}, {0x14, 0xe064, 2}, {0x16, 0xe066, 2}, {0x18, 0xe068, 2}, {0x1a, 0xe06a, 2}, {0x1c, 0xe06c, 2},
    {0x1e, 0xe070, 2}, {0x20, 0xe04e, 1}, {0x21, 0xe04f, 1}, {0x22, 0xe050, 1}, {0x23, 0xe051, 1}, {0x24, 0xe052, 1}, {0x25, 0xe05d, 1},
    {0x26, 0xe05e, 1}, {0x27, 0xe05f, 1}, {0x28, 0xe060, 1}, {0x29, 0xe061, 1}, {0x2a, 0xe058, 1}, {0x2b, 0xe059, 1}, {0x2c, 0xe05a, 1},
    {0x2d, 0xe05b, 1}, {0x2e, 0xe05c, 1}, {0x2f, 0xe053, 1}, {0x30, 0xe054, 1}, {0x31, 0xe055, 1}, {0x32, 0xe056, 1}, {0x33, 0xe057, 1}}};
constexpr std::uint32_t team_unlisted_source = 0xe04d;  // the sub-captain when the tactics object is not asked
// A player slot's plain copies: sources are offsets of the player's row (match + 0x311c + side * 0x2350 + n * 0x1c4).
constexpr std::array<Copy, 37> player_copies{{
    {0x1d, 0x19, 1}, {0x1e, 0x1a, 1}, {0x1f, 0x1c, 1}, {0x21, 0xc, 1}, {0x22, 0xf, 1}, {0x23, 0xd, 1}, {0x24, 0xe, 1}, {0x25, 0xa, 1},
    {0x26, 0xb, 1}, {0x27, 0x10, 1}, {0x28, 0x11, 1}, {0x29, 0x14, 1}, {0x2a, 0x15, 1}, {0x2b, 0x13, 1}, {0x2c, 0x24, 1}, {0x2d, 0x23, 1},
    {0x2e, 0x25, 1}, {0x2f, 0x26, 1}, {0x30, 0x20, 1}, {0x31, 0x17, 1}, {0x32, 0x1f, 1}, {0x33, 0x22, 1}, {0x34, 0x21, 1}, {0x35, 0x1b, 1},
    {0x38, 0x48, 2}, {0x3a, 0x4a, 2}, {0x3c, 0x4c, 2}, {0x3e, 0x1, 1}, {0x3f, 0x2, 1}, {0x40, 0x3, 1}, {0x41, 0x4, 1}, {0x42, 0x5, 1},
    {0x43, 0x6, 1}, {0x44, 0x7, 1}, {0x45, 0x8, 1}, {0x46, 0x9, 1}, {0x47, 0x12, 1}}};
// The row's own fields the special slots read.
namespace row {
inline constexpr std::uint32_t manager_link = 0x70, person = 0x6c, word_60 = 0x60, word_64 = 0x64, word_68 = 0x68, rating_float = 0x50, shirt_float = 0x54;
}

void copy(Cpu& c, std::uint32_t to, std::uint32_t from, std::uint32_t width) {
    if (width == 1) c.put8(to, c.u8(from)); else c.put16(to, c.u16(from));
}

// The incident list's entries (0x14 bytes: a halfword code, a value at +4, a detail at +5 and a flag at +6) are kept when their code
// has a category: 1 for 0x1fcc, 0x2013..0x201b and 0x2114; 2 for 0x1fcd; 3 for 0x1fcf; 4 for 0x1fce; 5 for 0x1ff5..0x1ff8; 6 for
// 0x1f56 and 0x1f57; 7 for 0x2000 and 8 for 0x2008 (which also set the record's flag byte and keep the order as their value).
// The decision tree is the original's (the listing's compares), not a table.
int category_of(std::int32_t code) {
    if (code >= 0x1ff9) {
        if (code >= 0x2013) {
            if (code == 0x2114) return 1;
            if (code >= 0x2114) return 0;
            return code >= 0x201c ? 0 : 1;
        }
        if (code == 0x2008) return 8;
        if (code >= 0x2008) return 0;
        return code == 0x2000 ? 7 : 0;
    }
    if (code == 0x1fcd) return 2;
    if (code >= 0x1fcd) {
        if (code == 0x1fcf) return 3;
        if (code < 0x1fcf) return 4;
        return code >= 0x1ff5 ? 5 : 0;
    }
    if (code >= 0x1f58) return code >= 0x1fcc ? 1 : 0;
    return code >= 0x1f56 ? 6 : 0;
}
}

// ---- 0x102a0f80 --------------------------------------------------------------------------------------------------------------
std::int32_t compare(Cpu& c, std::uint32_t a, std::uint32_t b) {
    const auto first = c.i8(a + incident::category), second = c.i8(b + incident::category);
    const auto group = [](std::int8_t category) { return category >= 1 && category <= 3 ? 1 : category == 7 || category == 8 ? 2 : 0; };
    // Categories of one group (1..3, or 7 and 8) are equal; otherwise they compare as signed bytes.
    std::int32_t difference = group(first) != 0 && group(first) == group(second) ? 0 : std::int32_t(first) - std::int32_t(second);
    if (difference != 0) return difference;
    difference = std::int32_t(std::uint32_t(c.u8(a + incident::value)) - std::uint32_t(c.u8(b + incident::value)));
    if (difference != 0) return difference;
    // The order, in the byte's upper seven bits (an arithmetic shift of the signed byte).
    return (std::int32_t(c.i8(a + incident::flag_and_order)) >> 1) - (std::int32_t(c.i8(b + incident::flag_and_order)) >> 1);
}

// ---- 0x1029f920 --------------------------------------------------------------------------------------------------------------
std::uint32_t build_record(Cpu& c, std::uint32_t, std::uint32_t match_at, std::uint32_t record_at, std::uint32_t flag) {
    Frame frame(c, 0x1029f920, 0xf0, {.first_gpr = 13});
    const auto pool = c.toc(toc::strings);
    const auto success_cell = c.toc(toc::success_flag);
    // The registers the assertion report reads, as the original holds them: r13 the pool, r14 the message buffer, r15 the match, r16 the
    // record, r17 the success flag, r28..r30 the unit's cells.
    c.set({{13, pool}, {14, c.toc(toc::message_buffer)}, {15, match_at}, {16, record_at}, {17, success_cell}, {28, c.toc(global::rating_scale)},
           {29, c.toc(global::squad_service)}, {30, c.toc(global::default_date)}});
    // The flag byte is kept in the caller's parameter area (`stb r6,0x117(r1)`), and read from there at both its uses.
    c.put8(frame.at(0x117), flag);
    const auto flagged = [&] { return c.i8(frame.at(0x117)) != 0; };
    // The unit's default date (a static the pool's cell points at) is built on the first call, before anything is checked.
    const auto built = c.r(2) + std::uint32_t(-0x38e7);
    if (c.i8(built) == 0) {
        c.set({{3, c.toc(global::default_date)}, {4, 0x29}, {5, 0x7b4}});
        c.call(routine::date_construct, 0x1029f970);
        c.put8(built, 1);
    }
    if (match_at == 0) { report(c, frame, 0x1029f994, 0x68, 0x40, 0x2bd); return 0; }
    if (record_at == 0) { report(c, frame, 0x1029f9f4, 0x48, 0x38, 0x2c5); return 0; }

    const auto fixture_at = [&] { return c.u32(match_at + match::fixture); };
    // The header: the fixture's clubs and date, the team statistics, the competition, the income (filled below), the stadium and the
    // supervisor's ids (-1 for none) and the match's own bytes.
    c.put32(record_at + record::first_club_id, c.u32(fixture_at() + fixture::first_club_id));
    c.put32(record_at + record::second_club_id, c.u32(fixture_at() + fixture::second_club_id));
    c.put16(record_at + record::date_b, c.u16(fixture_at() + fixture::date_b));
    c.put16(record_at + record::date_a, c.u16(fixture_at() + fixture::date_a));
    c.put32(record_at + record::competition, c.u32(match_at + match::competition));
    for (std::uint32_t n = 0; n < 20; ++n) c.put16(record_at + record::team_stats + 2 * n, c.u16(match_at + match::team_stats + 2 * n));
    c.put32(record_at + record::income, 0);
    const auto stadium_index = c.i32(match_at + match::stadium_index);
    if (stadium_index > -1) {
        const auto holder = c.u32(c.u32(c.toc(global::stadium_table)) + std::uint32_t(stadium_index) * global::stadium_size + global::stadium_person);
        c.put32(record_at + record::stadium, holder != 0 ? c.u32(holder) : 0xffffffffu);
    } else {
        c.put32(record_at + record::stadium, 0xffffffffu);
    }
    const auto supervisor = c.u32(match_at + match::supervisor);
    const auto supervisor_id = std::int32_t(supervisor != 0 ? c.u32(supervisor) : 0xffffffffu);
    c.put32(record_at + record::supervisor, supervisor_id > -1 ? std::uint32_t(supervisor_id) : 0xffffffffu);
    // A signed quotient by 11 as the compiler wrote it (a multiply by 0x2e8ba2e9, the high word halved and corrected for a negative).
    const auto minute = std::int64_t(c.i16(match_at + match::minute));
    auto quotient = std::int32_t((minute * 0x2e8ba2e9LL) >> 32) >> 1;
    quotient += quotient < 0 ? 1 : 0;
    c.put16(record_at + record::minute_eleventh, std::uint32_t(quotient));
    c.put16(record_at + record::half_50, c.u16(match_at + match::half_794c));
    c.put16(record_at + record::half_52, c.u16(match_at + match::half_794a));
    c.put8(record_at + record::kind, c.u8(match_at + match::kind));
    c.put8(record_at + record::flags, c.i8(match_at + match::level) == 1 || c.i8(match_at + match::level) == 4 ? 1 : 0);
    // The weather of the fixture (WEATHER 0x10433410 writes four bytes at +0xdf8), and the income unless the flag is set.
    c.set({{3, c.u32(c.toc(global::weather_service))}, {4, record_at + record::weather}, {5, fixture_at()}});
    c.call(routine::weather, 0x1029fc18);
    if (!flagged()) {
        c.set({{3, c.u32(c.toc(global::finance_service))}, {4, fixture_at()}, {5, c.u32(record_at + record::competition)}});
        c.call(routine::income, 0x1029fc38);
        c.put32(record_at + record::income, c.r(3));
    }

    // The incidents: each listed one with a category becomes a 4-byte entry (at most fifty), sorted by the comparator; then each keeps
    // only its sign flag.
    std::uint32_t count = 0;
    // What the original's loop leaves in r8..r10 when the sort is called (its comparator glue passes r3..r10 on): the last entry kept's detail
    // (an entry of category 7 or 8: its order with the flag), flag and signed flag byte. r7 is the list's count, read at the loop's last test.
    std::uint32_t left_r8 = 0, left_r9 = 0, left_r10 = 0;
    const auto incidents = c.u32(match_at + match::incidents);
    if (incidents != 0) {
        for (std::int32_t n = 0; n < c.i16(incidents + fields::incident_count); ++n) {
            const auto entry = incidents + std::uint32_t(n) * fields::incident_size + fields::incident_rows;
            const auto category = category_of(c.i16(entry));
            if (category == 0 || count == record::max_incidents) continue;
            const auto at = record_at + record::incidents + incident::size * count;
            const bool special = category >= 7;
            if (special) c.put8(record_at + record::flags, 1);
            c.put8(at + incident::flag_and_order, c.i8(entry + 6) != 0 ? 1 : 0);
            c.put8(at + incident::flag_and_order, c.u8(at + incident::flag_and_order) | ((count + 1) << 1));
            c.put8(at + incident::detail, c.u8(entry + 5));
            c.put8(at + incident::category, std::uint32_t(category));
            c.put8(at + incident::value, special ? count : c.u8(entry + 4));
            const std::uint32_t flag_bit = c.i8(entry + 6) != 0 ? 1 : 0;
            left_r8 = special ? (((count + 1) << 1) | flag_bit) : c.u8(entry + 5);
            left_r9 = flag_bit;
            left_r10 = std::uint32_t(std::int32_t(c.i8(entry + 6)));
            ++count;
        }
        if (count > 0) {
            c.set({{3, record_at + record::incidents}, {4, count}, {5, incident::size}, {6, c.toc(toc::comparator)},
                   {7, std::uint32_t(std::int32_t(c.i16(incidents + fields::incident_count)))}, {8, left_r8}, {9, left_r9}, {10, left_r10}});
            c.call(routine::sort, 0x102a004c);
            for (std::uint32_t n = 0; n < count; ++n) {
                const auto at = record_at + record::incidents + incident::size * n + incident::flag_and_order;
                c.put8(at, c.u8(at) & 1);
            }
        }
    }
    if (count < record::max_incidents) c.put8(record_at + record::incidents + incident::size * count, 0xff);

    // The two team blocks.
    guest::Fpu fp(c);
    for (std::uint32_t side = 0; side < 2; ++side) {
        const auto block = record_at + record::teams + side * team::size;
        const auto club_id = c.u32(record_at + (side == 0 ? record::first_club_id : record::second_club_id));
        const auto club = c.u32(c.toc(global::club_table)) + club_id * global::club_size;
        // Whether the side's lineup is a kept one and the squad manager confirms it (the second asked only then).
        bool confirmed = false;
        if (c.i8(fixture_at() + (side == 0 ? fixture::played : fixture::away_played)) != 0) {
            c.set({{3, c.u32(c.toc(global::squad_service))}, {4, club}, {5, 0}});
            c.call(routine::squad_check, 0x102a01d8);
            confirmed = std::int8_t(c.r(3)) != 0;
        }
        for (const auto& item : team_copies) copy(c, block + item.destination, match_at + side * fields::team_row + item.source, item.width);
        c.put8(block + team::captain, c.u8(match_at + (side == 0 ? match::captain_a : match::captain_b)));
        if (flagged()) {
            const bool away = side != 0;
            const auto kept = c.i8(fixture_at() + (away ? fixture::away_played : fixture::played));
            c.set({{3, c.u32(c.toc(global::tactics_service))}, {4, c.u32(fixture_at() + (away ? fixture::second_club : fixture::first_club))},
                   {5, std::uint32_t(kept == 0 ? 1 : 0)}, {6, 0}});
            c.call(routine::tactics_slot, 0x102a03d4);
            const auto chosen = std::int32_t(std::int8_t(c.r(3)));
            c.put8(block + team::sub_captain, c.u8(match_at + match::rows + side * match::side_stride + std::uint32_t(chosen * std::int32_t(match::row_size))));
        } else {
            c.put8(block + team::sub_captain, c.u8(match_at + side * fields::team_row + team_unlisted_source));
        }
        const auto formation = match_at + match::formation + side * match::formation_stride;
        for (std::uint32_t n = 0; n < team::lineup; ++n) {
            c.set({{3, formation}, {4, n}, {5, 0}});
            c.call(routine::formation, 0x102a042c);
            c.put16(block + team::formation_a + 2 * n, c.r(3));
            c.set({{3, formation}, {4, n}, {5, 1}});
            c.call(routine::formation, 0x102a0444);
            c.put16(block + team::formation_b + 2 * n, c.r(3));
        }
        c.put32(block + team::pool_value, c.u32(match_at + fields::pool_value + side * match::formation_stride));
        const auto referee = match_at + side * fields::referee_stride;
        if (const auto object = c.u32(referee + fields::referee_object)) {
            c.put32(block + team::referee_id, c.u32(object));
            c.put16(block + team::referee_halves, c.u16(referee + fields::referee_halves));
            c.put16(block + team::referee_halves + 2, c.u16(referee + fields::referee_halves + 2));
            c.put16(block + team::referee_halves + 4, c.u16(referee + fields::referee_halves + 4));
        } else {
            c.put32(block + team::referee_id, 0xffffffffu);
            c.put16(block + team::referee_halves, 0xffff);
            c.put16(block + team::referee_halves + 2, 0xffff);
            c.put16(block + team::referee_halves + 4, 0xffff);
        }
        c.put16(block + team::form, c.u16(match_at + fields::form_half + 2 * side));
        for (std::uint32_t n = 0; n < team::player_count; ++n) {
            const auto row_at = match_at + match::rows + side * match::side_stride + n * match::row_size;
            const auto slot = block + team::players + n * player_slot::size;
            const auto link = [&] { return c.u32(row_at + row::manager_link); };
            const auto person = [&] { return c.u32(row_at + row::person); };
            if (confirmed) {
                if (link() == 0) {
                    c.put8(slot + player_slot::squad_number, 0);
                } else {
                    const auto rate = [&](std::uint32_t back_rating, std::uint32_t back_abs) {
                        c.set({{3, c.u32(c.toc(global::squad_service))}, {4, person()}, {5, club}});
                        c.call(routine::squad_rating, back_rating);
                        c.set(3, std::uint32_t(std::int32_t(std::int8_t(c.r(3)))));
                        c.call(routine::abs_byte, back_abs);
                        c.put8(slot + player_slot::squad_number, c.r(3));
                    };
                    rate(0x102a0510, 0x102a0518);
                    if (c.i8(slot + player_slot::squad_number) == 0) {
                        c.set({{3, c.u32(c.toc(global::squad_service))}, {4, club}, {5, person()}});
                        c.call(routine::squad_register, 0x102a0538);
                        rate(0x102a0548, 0x102a0550);
                    }
                }
            } else {
                c.put8(slot + player_slot::squad_number, person() != 0 ? n + 1 : 0);
            }
            c.put32(slot + player_slot::person, person() != 0 ? c.u32(person()) : 0xffffffffu);
            for (const auto& item : player_copies)
                if (item.destination < 0x1f) copy(c, slot + item.destination, row_at + item.source, item.width);
            if (c.i32(slot + player_slot::person) <= -1) continue;
            c.put32(slot + player_slot::club_person, link() != 0 ? c.u32(link()) : 0xffffffffu);
            c.put32(slot + player_slot::word_08, c.u32(row_at + row::word_60));
            c.put32(slot + player_slot::word_0c, c.u32(row_at + row::word_64));
            c.put32(slot + player_slot::word_10, c.u32(row_at + row::word_68));
            const auto date = person() != 0 ? person() + 0x34 : c.toc(global::default_date);
            const auto scale = c.f64(c.toc(global::rating_scale));
            c.put16(slot + player_slot::registration_a, c.u16(date + 2));
            c.put16(slot + player_slot::registration_b, c.u16(date));
            c.put8(slot + player_slot::registration_c, c.u8(date + 4));
            for (const auto& item : player_copies)
                if (item.destination == 0x1f) copy(c, slot + item.destination, row_at + item.source, item.width);
            const auto scaled = fp.fctiwz(0, fp.fmul(scale, double(c.f32(row_at + row::rating_float))));
            c.put8(slot + player_slot::scaled_rating, std::uint32_t(scaled));
            for (const auto& item : player_copies)
                if (item.destination > 0x1f) copy(c, slot + item.destination, row_at + item.source, item.width);
            const auto shirt = fp.fctiwz(0, double(c.f32(row_at + row::shirt_float)));
            c.put16(slot + player_slot::shirt, std::uint32_t(shirt));
        }
    }
    return 1;
}
}
