#include "inter_amer_cup_retirement.hpp"
#include "season_competition_rules.hpp"
#include "guest_abi.hpp"
#include "compat/key_nation/calendar.hpp"
#include "engine/inter_amer_cup/season.hpp"

namespace cm::aot {
namespace {
using cm::engine::inter_amer_cup::Season;
int current_year(guest::Cpu& c) {
    return c.i16(c.toc(-0x7b80) + 2);
}
bool retired(const State& s, Season season) {
    const auto rules = competition_rules(s, RuleCompetition::inter_american_cup, season.start);
    return season.retired(rules.international.inter_american_cup_last_edition);
}
bool is_cup(guest::Cpu& c, std::uint32_t object) {
    return object && c.u32(object) == c.toc(-0x5cc0);
}
Season stored_season(guest::Cpu& c, std::uint32_t object) {
    return {c.i16(object + 0x40)};
}
Season current_season(guest::Cpu& c) {
    // Row 2 owns the intercontinental factory. Use the same changeover
    // day as GAME's annual loop, including in a loaded historical career.
    using key_nation::Calendar;
    const auto today = c.toc(key_nation::slot::date);
    const auto year = c.i16(today + 2);
    const auto row = c.toc(key_nation::slot::table) + 2 * Calendar::bytes;
    const auto day = c.i16(today);
    return Season::on_date(year, day, c.u16(row + Calendar::changeover));
}

// This is an initialization-call context, never persistent game state. A load
// must restore the old object and its statistics through the original reader.
thread_local State* creating_career = nullptr;
struct CreationScope {
    State* previous = creating_career;
    explicit CreationScope(State& s) { creating_career = &s; }
    ~CreationScope() { creating_career = previous; }
};
} // namespace
std::uint32_t inter_amer_cup_creation_id(State& s, std::uint32_t configured_id) {
    // The ruling-body factory already supports an absent competition (-1).
    // Both its count and creation checks use this value; the database ID stays
    // intact for historical lookups and binary save compatibility.
    if (creating_career != &s || configured_id == 0xffffffffu) return configured_id;
    guest::Cpu c(s);
    // The factory passes today's year as the new object's start year.
    return retired(s, Season{current_year(c)}) ? 0xffffffffu : configured_id;
}
void inter_amer_cup_initialize_new_career(State& s) {
    CreationScope scope(s);
    guest::Cpu(s).call(0x10191cd0, 0x10345bb4);
}
bool inter_amer_cup_retired_object(State& s, std::uint32_t object) {
    guest::Cpu c(s);
    if (!is_cup(c, object)) return false;
    const auto stored = stored_season(c, object);
    return retired(s, stored.at_least(current_season(c)));
}
bool inter_amer_cup_skip_rollover(State& s, std::uint32_t object) {
    guest::Cpu c(s);
    if (!is_cup(c, object)) return false;
    // The factory increments the stored start year. On this day the
    // calendar already names the season about to begin.
    const auto next = stored_season(c, object).next();
    return retired(s, next.at_least(Season{current_year(c)}));
}
bool inter_amer_cup_skip_daily(State& s) {
    guest::Cpu c(s);
    if (!inter_amer_cup_retired_object(s, c.r(3))) return false;
    c.set(3, 0); // The original CUP daily routine's ordinary return value.
    c.finish();
    return true;
}
bool inter_amer_cup_cancel_pending(State& s, std::uint32_t fixture) {
    guest::Cpu c(s);
    const auto id = c.u32(c.toc(-0x6af8));
    // Serialized FIX_MAN rows are 0x50 bytes. A score of -1 is the original
    // pending-game marker; played results and pre-retirement editions survive.
    return id != 0xffffffffu && c.u32(fixture) == id && retired(s, Season::ending_in(c.i16(fixture + 0x28))) &&
           c.i8(fixture + 0x43) == -1;
}
bool inter_amer_cup_skip_host_announcement(State& s, std::uint32_t row) {
    guest::Cpu c(s);
    const auto id = c.u32(c.toc(-0x6af8));
    return id != 0xffffffffu && c.u32(row) == id && retired(s, Season::ending_in(c.u16(row + 4)));
}
} // namespace cm::aot
