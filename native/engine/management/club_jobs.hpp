#pragma once

#include <algorithm>
#include <cstdint>

namespace cm::engine::management {

// A manual application is never subject to this wait. A manager without a
// club is available immediately, including after a short previous job.
inline constexpr int invitation_wait_days = 60;

// Competition reputation is the database's 0..20 value, independent of
// country, season and the language of the competition name. Some real
// competitions, including national cups, have a zero rating.
constexpr int title_months(int reputation) {
    if (reputation < 0 || reputation > 20) return 0;
    if (reputation >= 18) return 36;
    if (reputation >= 14) return 18;
    if (reputation >= 10) return 12;
    if (reputation >= 6) return 6;
    return 3;
}

struct LocalExperience {
    int days = 0;
    int months_from_titles = 0;

    // One country adjustment, falling linearly from 10% to zero. Use
    // twelfths of a day so the monthly credits add up to whole years.
    constexpr int adjust(int score) const {
        if (score <= 0) return score;
        constexpr int full = 36 * 365;
        const int earned = 12 * std::clamp(days, 0, 3 * 365) + 365 * std::clamp(months_from_titles, 0, 36);
        const int missing = std::max(0, full - earned);
        return score - int((std::int64_t(score) * missing + 5 * full) / (10 * full));
    }
};

// Dates are absolute days. The live appointment is authoritative, even
// when the saved history begins part-way through it. Earlier appointments
// contribute only their own days. Neither gaps nor overlapping records count.
struct Appointment {
    int club = -1;
    int start = 0;
    bool local = false;
};

class Career {
public:
    constexpr Career(int today, Appointment current) : today(today), current(current) {}

    constexpr void hired(Appointment appointment) {
        if (appointment.start > today) return;
        if (previous.club != -1) left(previous.club, appointment.start);
        previous = appointment;
    }
    constexpr void left(int club, int day) {
        if (previous.club != club || day < previous.start || day > today) return;
        const int end = current.club == -1 ? day : std::min(day, current.start);
        if (previous.local && end > previous.start) past.days += end - previous.start;
        previous = {};
    }
    constexpr void won(int club, int day, int reputation) {
        if (day > today) return;
        // The same file awards honours to players and directors. A title
        // must belong to the club the candidate managed on the day.
        // A final and a move can share a date. The old job stays eligible
        // through that day only until its departure or the next hiring event.
        const bool live = current.local && current.club == club && day >= current.start;
        const bool earlier = previous.local && previous.club == club && day >= previous.start &&
                             (current.club == -1 || day <= current.start);
        if (live || earlier)
            past.months_from_titles += title_months(reputation);
    }
    constexpr LocalExperience experience() const {
        auto result = past;
        if (current.local && today > current.start) result.days += today - current.start;
        return result;
    }

private:
    int today;
    Appointment current, previous{};
    LocalExperience past{};
};

}  // namespace cm::engine::management
