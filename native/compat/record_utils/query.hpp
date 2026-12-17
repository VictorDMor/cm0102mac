#pragma once

#include "layout.hpp"
#include "record_utils_adapter.hpp"

// Club and competition records share the same summary and notification
// formats. Keep each caller's live return address. The generated routing
// layer still chooses probes, bounded entries and original execution.
namespace cm::aot::record_utils {
struct NewsFields {
    std::uint32_t item, cursor;

    void write(guest::Cpu& c, auto row, std::uint32_t back) const {
        c.set({{3, row.at}, {4, item}, {5, cursor}});
        c.call_in_place(codec(row).encode, back);
    }
    void read(guest::Cpu& c, auto row, std::uint32_t back) const {
        c.set({{3, item}, {4, cursor}, {5, row.at}});
        c.call_in_place(codec(row).decode, back);
    }

private:
    struct Codec {
        std::uint32_t encode, decode;
    };
    static constexpr Codec codec(MatchRecord) { return {entry::write_match, entry::read_match}; }
    static constexpr Codec codec(PersonRecord) { return {entry::write_person, entry::read_person}; }
    static constexpr Codec codec(DatedTotal) { return {entry::write_total, entry::read_total}; }
};

inline void summarize(guest::Cpu& c, std::uint32_t fixture, std::uint32_t club, MatchRecord to, std::uint32_t back) {
    c.set({{3, fixture}, {4, club}, {5, to.at}});
    c.call_in_place(entry::summarize_match, back);
}
inline void identify(guest::Cpu& c, std::uint32_t staff, PersonRecord to, std::uint32_t back) {
    c.set({{3, staff}, {4, to.at}});
    c.call_in_place(entry::identify_person, back);
}
inline std::uint32_t outcome(guest::Cpu& c, MatchRecord match, std::uint32_t back) {
    c.set(3, match.at);
    c.call_in_place(entry::result_code, back);
    return c.r(3);
}
enum class Comparison : std::uint32_t {
    win = entry::bigger_win,
    defeat = entry::heavier_defeat,
    goals = entry::more_goals
};
// Some callers record the signed byte in CR0. Leave that comparison
// with them, along with the decision to accept an empty incumbent.
inline std::uint32_t compare(guest::Cpu& c, Comparison by, MatchRecord candidate, MatchRecord held,
                             std::uint32_t back) {
    c.set({{3, candidate.at}, {4, held.at}});
    c.call_in_place(static_cast<std::uint32_t>(by), back);
    return c.r(3);
}
} // namespace cm::aot::record_utils
