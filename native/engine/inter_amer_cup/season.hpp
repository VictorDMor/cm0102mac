#pragma once

namespace cm::engine::inter_amer_cup {
// The October draw sets up two legs in January. The 1997/98 season
// therefore plays the 1998 edition.
struct Season {
    int start;
    static constexpr int match_year_offset = 1;
    constexpr int edition() const { return start + match_year_offset; }
    static constexpr Season ending_in(int year) { return {year - match_year_offset}; }
    static constexpr Season on_date(int year, int day, int changeover) {
        return day < changeover ? ending_in(year) : Season{year};
    }
    constexpr bool retired(int last_edition) const { return edition() > last_edition; }
    constexpr Season next() const { return {start + 1}; }

    // A legacy object can still refer to an earlier season when the
    // calendar rolls over. Its stored year must never reopen the cup.
    constexpr Season at_least(Season current) const { return start < current.start ? current : *this; }
};
} // namespace cm::engine::inter_amer_cup
