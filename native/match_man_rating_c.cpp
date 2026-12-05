// MATCH_MAN.CPP rating_c block (match_man_rating_c.hpp): 0x10211e70, the entry and its shared parts,
// native-first (match_man_rating_c_detail.hpp).
#include "match_man_rating_c.hpp"
#include "match_man_adapter.hpp"
#include "match_man_rating_c_detail.hpp"
#include "match_man_rating_c_cache.hpp"
#include "match_man_rating_c_cache_detail.hpp"

namespace cm::aot::match_man {
using namespace placement;

Placement::Placement(Cpu& cpu, u32 frame_base, u32 person_arg, u32 data_arg, u32 record_arg, u32 flags_arg, u32 club_arg,
                     u32 judge_in)
    : c(cpu), fp(cpu), base(frame_base), relation(cpu.r(13)), adjust(cpu.r(14)), person(person_arg), data(data_arg),
      record(record_arg), flags(flags_arg), club(club_arg), judge_arg(judge_in), second_word(cpu.r(21)), alt_role(cpu.r(22)),
      age(cpu.r(23)), staff(cpu.r(26)), worth(cpu.r(29)), doubles(cpu.toc(-0x5278)), f31(cpu.f(31)), singles(cpu.toc(-0x527c)) {}

bool Placement::in_people_table() const {
    if (!person) return true;
    return c.i32(person) < c.i32(c.toc(-0x7be4));
}

// The running average (200 times the total over the count, or over 1 right after the first
// component) below the floor ends the routine with -10000.
bool Placement::floor_fails(bool by_count) const {
    const i32 scaled = i32(total * 200);
    const i32 average = by_count ? divw(scaled, counted()) : scaled;  // the first check divides by a literal 1
    return average < floor();
}

// The inlined 8-byte date compare: true when the date at `date` (copied to sp+`copy_at`) is earlier than the
// person's date at +0x4c (years as unsigned halves, days by the original's bit-trick signed compare).
bool Placement::date_before_person(u32 date, u32 copy_at) {
    // lwz, lwz, stw, stw: the 8 bytes to the stack (a date 0x10717b20 wrote has 4 stale bytes after it, read here).
    const u32 first = c.u32(date), second_half = c.u32(date + 4);
    c.put32(at(copy_at), first);
    c.put32(at(copy_at) + 4, second_half);
    const u32 year = first & 0xffff, person_year = c.u16(person + appraisal::person::birth_year);
    if (year != person_year) return year < person_year;
    const i32 day = s16(first >> 16), person_day = c.i16(person + appraisal::person::birth_day);
    const i32 difference = day ^ person_day;
    return ((i32(reg(difference >> 1) - reg(difference & person_day)) >> 31) & 1) != 0;
}

// The judge's date (judge+0x4c) is before the person's, then so is the date 365 days after today (0x10717b20
// into the frame's buffer). True when both hold.
bool Placement::judge_date_window(const DateSlots& slots) {
    if (!date_before_person(judge_arg + appraisal::person::birth_day, slots.judge_date)) return false;
    call(appraisal::callee::add_days, slots.return_after_call, {at(slots.buffer), c.toc(appraisal::slot::date), appraisal::days_in_year});
    return date_before_person(at(slots.buffer), slots.later_date);
}

// The club is the person's own and the judge's date lies within the window: the person is still developing.
bool Placement::inside_window(const DateSlots& slots) {
    return club == c.u32(person + appraisal::person::club) && judge_arg && judge_date_window(slots);
}

namespace {
i32 rate(Cpu& c, std::uint32_t person, std::uint32_t data, std::uint32_t record, std::uint32_t role, std::uint32_t flags,
         std::uint32_t club, std::uint32_t side, std::uint32_t judge);
// The generator's state (its word and the pooled cursor of 0x101d3c90): a rating that moves either is not stored.
std::array<u32, 2> generator_state(Cpu& c) { return {c.toc(-0x34c4), c.u32(c.toc(-0x7b84))}; }
}

i32 rating_c(Cpu& c, std::uint32_t person, std::uint32_t data, std::uint32_t record, std::uint32_t role, std::uint32_t flags,
             std::uint32_t club, std::uint32_t side, std::uint32_t judge) {
    auto* const table = rating_cache::table();
    if (!table) [[likely]] return rate(c, person, data, record, role, flags, club, side, judge);
    // Within a set-up (match_man_rating_c_cache.hpp): the arguments and the caller's stack words at sp+0x38.
    rating_cache::Key key{person, data, record, role, flags, club, side, judge};
    const u32 sp = c.sp();
    for (unsigned i = 0; i < 7; ++i) key[8 + i] = c.u32(sp + 0x38 + 4 * i);
    const auto found = table->find(key);
    if (found != table->end()) {
        if (rating_cache_mode() != RatingCacheMode::verify) {
            c.set(3, reg(found->second));
            return found->second;
        }
        const i32 value = rate(c, person, data, record, role, flags, club, side, judge);
        rating_cache::verified(found->second, value, key);
        return value;
    }
    const auto before = generator_state(c);
    const i32 value = rate(c, person, data, record, role, flags, club, side, judge);
    if (generator_state(c) == before) table->emplace(key, value);
    return value;
}

namespace {
i32 rate(Cpu& c, std::uint32_t person, std::uint32_t data, std::uint32_t record, std::uint32_t role, std::uint32_t flags,
         std::uint32_t club, std::uint32_t side, std::uint32_t judge) {
    // The original's prologue: f31 and r13-r31 (the caller's values) saved below the entry stack pointer, where later
    // stale reads find them (ref-week stack audit). Before each call out the locals are written to r13-r31/f31 as
    // the original holds them (callees save them where stale readers find them); the epilogue's reload gives the
    // caller's values back.
    Frame frame(c, entry, 0x160, {.first_gpr = 13, .gpr_offset = -0x5c, .first_fpr = 31});
    Placement p(c, frame.base(), person, data, record, flags, club, judge);
    const auto run = [&]() -> i32 {
        if (const auto early = p.begin(role, side)) return *early;
        p.load_context();
        p.position_values();
        if (const auto early = p.averages()) return *early;
        p.trends();
        p.form();
        p.overall();
        p.place_bonuses();
        p.club_factor();
        if (const auto early = p.development()) return *early;
        if (const auto early = p.market()) return *early;
        p.staff_fit();
        p.side_and_nation();
        p.relations();
        p.ending();
        return p.finish();
    };
    const i32 value = run();
    c.set(3, reg(value));
    return value;
}
}
}
