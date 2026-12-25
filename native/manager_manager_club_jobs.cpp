#include "manager_manager_club_jobs.hpp"
#include "calendar.hpp"
#include "manager_manager_rematch_detail.hpp"
#include "platform.hpp"
#include "rule_fixes.hpp"
#include <array>

namespace cm::aot::manager_manager {
using namespace rematch;
using engine::management::Appointment;
using engine::management::Career;
namespace {
constexpr int nation_count = -0x7b04, competitions = -0x7bbc, competition_count = -0x7b60;
constexpr unsigned secondary_nationality = 0x10;

// DATABASE 0x100c7d00. The national sides occupy the final two groups.
int domestic_clubs(const Cpu& c) {
    return club_count(c) - 2 * c.i32(c.toc(nation_count));
}

bool valid_date(calendar::Date date) {
    return date.year != 0 && date.day >= 0 && date.day < int(calendar::year_length(date.year));
}

calendar::Date date_at(const Cpu& c, std::uint32_t at) {
    return {c.i16(at), c.u16(at + 2)};
}
}  // namespace

bool corrected_club_job(const Cpu& c, std::uint32_t club) {
    return rule_fixes_enabled() && club && c.i32(club) >= 0 && c.i32(club) < domestic_clubs(c) &&
           c.u32(club + club::region) != 0;
}

ClubHiring::ClubHiring(const Cpu& c, std::uint32_t club, std::uint32_t incumbent)
    : c(c), club(club), country(c.u32(club + club::region)), incumbent(incumbent),
      today(calendar::absolute_days(date_at(c, c.toc(cell::today)))) {}

bool ClubHiring::can_invite(std::uint32_t person) const {
    const auto owner = c.u32(person + person::job_club);
    if (!owner) return true;
    if (owner == club) return false;
    const auto start = date_at(c, person + person::since_a);
    if (valid_date(start) && today - calendar::absolute_days(start) < engine::management::invitation_wait_days)
        return false;
    // Lateral moves and steps up. Division ratings from two different
    // countries need not be comparable. Smaller jobs remain open on request.
    const auto from = c.u32(owner + club::league), to = c.u32(club + club::league);
    if (from && to && c.u32(owner + club::region) == country)
        return c.i16(to + 0x18) >= c.i16(from + 0x18);
    return c.i16(club + club::reputation) >= c.i16(owner + club::reputation);
}

bool ClubHiring::native_to_country(std::uint32_t person) const {
    return c.u32(person + person::home) == country || c.u32(person + secondary_nationality) == country;
}

int ClubHiring::reputation(std::uint32_t person) const {
    const auto staff = c.u32(person + person::staff);
    const auto owner = c.u32(person + person::job_club);
    if (person == incumbent || (owner && c.u32(owner + club::region) == country)) return c.i16(staff + staff::b);
    const auto world = c.i16(staff + staff::c);
    return native_to_country(person) ? std::max(world, c.i16(staff + staff::a)) : world;
}

int ClubHiring::adjust(std::uint32_t person, int score) {
    if (score <= 0 || person == incumbent || native_to_country(person)) return score;
    Appointment current;
    const auto owner = c.u32(person + person::job_club);
    if (owner && c.u32(owner + club::manager) == person) {
        const auto start = date_at(c, person + person::since_a);
        if (valid_date(start) && calendar::absolute_days(start) <= today)
            current = {c.i32(owner), calendar::absolute_days(start), c.u32(owner + club::region) == country};
    }
    const Career live(today, current);
    if (live.experience().days >= 3 * 365) return score;
    auto career = live;
    if (!load_history(person, career)) career = live;
    return career.experience().adjust(score);
}

// STAFF_RECORDS 0x10388860 appends to one chain per person, indexed by
// person ID at +0xc. FILE_LLIST 0x10748ce0 writes a 56-byte record and a
// big-endian link to the next file offset. Read only that chain. No guest
// file handles, list cursors, save members or session caches are changed.
bool ClubHiring::load_history(std::uint32_t person, Career& career) {
    if (!c.s.platform) return false;
    const auto records = c.u32(c.toc(cell::deals));
    const auto id = c.i32(person);
    if (!records || id < 0 || id >= people_count(c)) return false;
    const auto file = c.u32(records), index = c.u32(records + 0xc);
    constexpr int payload = 56, stride = payload + 4;
    if (!file || !index || c.i32(file + 4) != payload) return false;
    const auto chain = index + std::uint32_t(id) * 8;
    auto offset = c.i32(chain);
    const int last = c.i32(chain + 4);
    if (offset < 0 || last < offset || offset % stride || last % stride) return false;
    if (!history) {
        history.emplace();
        if (auto path = c.s.platform->staff_history_file()) history->open(*path, std::ios::binary);
    }
    if (!history->is_open()) return false;
    history->clear();
    const auto clubs = c.u32(c.toc(cell::clubs));
    const auto competitions_at = c.u32(c.toc(competitions));
    const auto count = c.i32(c.toc(competition_count));
    const auto ordinary = domestic_clubs(c);
    for (;;) {
        std::array<std::uint8_t, stride> row;
        if (!history->seekg(offset).read(reinterpret_cast<char*>(row.data()), stride)) return false;
        const auto word = [&](int at) { return std::int32_t(read_be<4>(row.data() + at)); };
        const auto team = word(8), detail = word(16);
        const auto kind = row[12];
        if (team >= 0 && team < ordinary && (kind == 150 || kind == 0 || kind == 5)) {
            const calendar::Date date{std::int16_t(read_be<2>(row.data())), std::uint16_t(read_be<2>(row.data() + 2))};
            if (!valid_date(date)) return false;
            const auto day = calendar::absolute_days(date);
            const auto employer = clubs + std::uint32_t(team) * club::size;
            if (kind == 150) {  // 0x10382890, appointment or departure
                if (detail == 1) career.hired({team, day, c.u32(employer + club::region) == country});
                else if (detail == 0 || detail == 2) career.left(team, day);
            } else if (competitions_at && detail >= 0 && detail < count) {
                // 0x10383410 (cup winner) and 0x10381b70 (league champion).
                // Credit the employer's country even for international cups.
                const auto competition = competitions_at + std::uint32_t(detail) * 0x6c;
                if (c.i32(competition) == detail) career.won(team, day, c.i16(competition + 0x18));
            }
        }
        const auto next = word(payload);
        if (offset == last) return next == -1;
        if (next <= offset || next > last || next % stride) return false;
        offset = next;
    }
}
}  // namespace cm::aot::manager_manager
