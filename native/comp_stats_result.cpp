// COMP_STATS.CPP block 2b: a competition's statistics after one match result (0x104537b0, tools/comp_stats_audit.py).
// For each side of the fixture (the home club, then the away club) the routine updates the club's row (results, form,
// goals, runs, discipline, fines), the records those figures can break, and the rows of the players who played; at the
// end the match's lineup goes into the totals (block 2a's add_match_totals). Native-first like block 2a
// (comp_stats_update.cpp): the original's frame stays (0x190 bytes, r13-r31), because
//  - the four reads of tools/stack_contract.py (0x10455cf8, 0x10455e0c, 0x10455fa8, 0x104560bc) take a word of the frame
//    at the date that DATE 0x10717dd0 has just written, five bytes of its eight: the rest is what earlier calls left at
//    that depth, so the dates stay at their original offsets in the frame and the copies read them there;
//  - the summary of the match (0x24 bytes at 0x118, filled by 0x1030d4a0) and the other buffers a callee gets are frame
//    locals at their original offsets;
//  - every callee runs at the original stack pointer with the non-volatile registers the original holds there (the
//    registers are mirrored where the original assigns them: r15-r22, r31 change meaning between the club part and the
//    player part).
// Everything that never leaves a register is a native local. The record kinds are numbered as the news and the flags
// are (stats::record_flags + kind): 2..5 goals in a match, goals scored and conceded, cards; 6, 7 crowds; 9, 10 the
// biggest win and the most goals (inferred names); 0xb..0xe the runs of wins, defeats, games unbeaten and without a
// win; 0xf..0x14 the players' records; 0x15, 0x16 the dates of players.
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"
#include "comp_util.hpp"

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;
using u32 = std::uint32_t;
using i32 = std::int32_t;

// Callees outside the module (the module's own routines are called directly).
constexpr u32 fill_summary = 0x1030d4a0;        // RECORD_UTILS.CPP (inferred): the club's summary of the fixture, into a buffer
constexpr u32 result_letter = 0x1030e790;       // the summary's result as a letter
constexpr u32 summary_beats_far = 0x1030d860;   // whether the summary beats a stored one (the records of kinds 9, 0xb..)
constexpr u32 summary_beats_near = 0x1030da60;  // the same, for the most goals (kind 10)
constexpr u32 copy_name = 0x1030d6e0;           // a person's name into a record
constexpr u32 date_shift = 0x10717dd0;          // DATE.CPP: a date moved by a record's two words
constexpr u32 reseed = 0x1077b770;              // the pooled generator's refill
constexpr u32 news_event = 0x106891b0;          // (the event object, club, code, person, fixture, value, -1)
constexpr u32 club_account = 0x10103510;        // FINANCE.CPP: the club's account
constexpr u32 fine_club = 0x100ed700, debit_account = 0x100f70a0;  // (club, category, amount), (account, amount): inferred

// The unit's small-data cells (the prologue's loads).
namespace cell {
constexpr std::int32_t clubs_table = -0x7b38;    // the players' table (0x48 bytes each): *cell -> base
constexpr std::int32_t person_count = -0x7be4, persons = -0x7be0;
constexpr std::int32_t salt = -0x7b90, pool_base = -0x7b8c, pool_cursor = -0x7b84, pool_limit = -0x7b88, defaults = -0x7b80;
constexpr std::int32_t finance = -0x7ab8, discipline_owner = -0x79f0, events = -0x7b94;
}

// The frame (0x190 bytes).
namespace local {
constexpr u32 summary = 0x118;      // the club's summary of the fixture, 0x24 bytes (summary::)
constexpr u32 side_offset = 0x13c;  // 0, then 0x664: the second side's part of the match record
constexpr u32 first_points = 0x1b6, second_points = 0x1ba;  // the caller's parameter area: r6, r7
}
// The summary's fields (offsets in it).
namespace summary {
constexpr u32 venue = 0x10, goals_for = 0x1c, goals_against = 0x1d;  // (the summary is 0x24 bytes)
}
// The match record the callers pass (r5), and its side parts.
namespace match {
constexpr u32 crowd = 0x34, competition_ref = 0x3c, played = 0x4c, minutes = 0x4e, totals = 0x132;
constexpr u32 cards_first = 0x123, yellow = 0x12f, red = 0x130, slots = 0x194, slot_size = 0x4c, side_size = 0x664;
}
// The fixture (r4): its two clubs and the competition id's cell.
namespace fixture_record {
constexpr u32 owner = 0x14, home = 0x1c, away = 0x20;
}
// A club's row (comp_stats.hpp: 0x7c bytes), by what this routine adds (inferred names).
namespace cr {
constexpr u32 games = 4, home_games = 5, crowd = 8, form = 0xc, form_home = 0x11, form_away = 0x16;
constexpr u32 win_run = 0x1c, loss_run = 0x30, unbeaten_run = 0x44, winless_run = 0x58;
constexpr u32 goals_for = 0x6c, goals_against = 0x6d, discipline_sums = 0x6e, yellow = 0x73, red = 0x74;
}
// A club record (r22, 0x248 bytes) and a person record (0x70 bytes), by what this routine reads.
namespace club_record {
constexpr u32 owner = 0x30, manager = 0x2c, staff = 0x90, reputation = 0x1ec;
}
namespace person_record {
constexpr u32 link = 0x14, club = 0x24, birth = 0x34;
}
// The records' places in the object: each kind's best record, and its candidate in the twin block record_block_size
// (0x2bc) above it. Value, then what the kind keeps with it.
namespace best {
constexpr u32 goals_match = 0x34, goals_scored = 0x40, goals_conceded = 0x4c, cards = 0x58, crowd_high = 0x64, crowd_low = 0x8c;
constexpr u32 biggest_win = 0xc0, most_goals = 0xe4;
constexpr u32 win_streak = 0x108, loss_streak = 0x120, unbeaten_streak = 0x138, winless_streak = 0x150;
constexpr u32 player_goals_season = 0x168, player_goals_match = 0x18c, player_assists = 0x1cc, player_apps = 0x218,
              player_cards = 0x23c, first_dated = 0x260, second_dated = 0x2a4;
}
constexpr u32 twin = stats::record_block_size;
}

namespace {
class ResultUpdate {
public:
    ResultUpdate(Cpu& cpu, const Frame& fr, u32 object, u32 fixture_ptr, u32 extra_ptr)
        : c(cpu), frame(fr), stats(object), fixture(fixture_ptr), extra(extra_ptr) {}

    void run() {
        defaults = c.toc(cell::defaults);
        for (side = 0; side < 2; ++side) {
            side_part();
            c.set(16, side + 1);  // the loop counter (r16) after the part
            c.put32(frame.at(local::side_offset), c.u32(frame.at(local::side_offset)) + match::side_size);
        }
        c.put32(stats + stats::club_leader_value, 0xffffffffu);
        c.put32(stats + stats::player_leader_value, c.u32(singles(c)));  // lfs, stfs of -1.0
        if (c.i16(extra + match::totals) != 0) {
            c.set({{3, stats}, {4, extra}});
            c.link(0x10456278);
            add_match_totals(c, stats, extra);
        }
    }

private:
    // ---- the object's records ---------------------------------------------------------------------------------
    u32 summary_at() const { return frame.at(local::summary); }
    i32 goals_for() const { return std::int8_t(c.u8(summary_at() + summary::goals_for)); }
    i32 goals_against() const { return std::int8_t(c.u8(summary_at() + summary::goals_against)); }
    i32 venue() const { return std::int8_t(c.u8(summary_at() + summary::venue)); }
    i32 season() const { return c.i16(c.u32(stats + stats::competition) + competition_record::season); }
    i32 results_counted() const { return c.i16(stats + stats::results_counter); }
    void flag(u32 kind) {
        c.put8(stats + stats::record_flags + kind, 1);
        c.put8(stats + stats::pending_news, 1);
    }
    bool records(std::int8_t kind, u32 back) {
        c.link(back);
        return records_statistic(c, stats, kind);
    }
    bool current_competition(u32 back) {
        c.link(back);
        return comp_util::competition_is_active(c, i32(competition_id(c, c.u32(stats + stats::competition))));
    }
    // The pooled generator's next value (a halfword of the pool plus the salt); refilled past the limit.
    i32 draw(u32 back) {
        const auto cursor = c.toc(cell::pool_cursor), salt = c.toc(cell::salt);
        const auto next = c.u32(cursor) + 2;
        const auto limit = c.u32(c.toc(cell::pool_limit));
        c.put32(cursor, next);
        if (next > limit) {
            c.put32(cursor, c.toc(cell::pool_base));
            c.call(reseed, back);
            c.put32(salt, c.r(3) & 0xffff);
        }
        return i32(c.u16(c.u32(cursor)) + c.u32(salt));
    }

    // ---- copies of record fields (the original's widths and order) ---------------------------------------------
    // The summary of a match, 0x24 bytes in these fields.
    void copy_summary(u32 to, u32 from) {
        c.put16(to + 2, c.u16(from + 2));
        c.put16(to, c.u16(from));
        c.put8(to + 4, c.u8(from + 4));
        c.put32(to + 8, c.u32(from + 8));
        c.put16(to + 0xc, c.u16(from + 0xc));
        c.put16(to + 0xe, c.u16(from + 0xe));
        c.put8(to + 0x10, c.u8(from + 0x10));
        c.put32(to + 0x14, c.u32(from + 0x14));
        c.put32(to + 0x18, c.u32(from + 0x18));
        c.put8(to + 0x1c, c.u8(from + 0x1c));
        c.put8(to + 0x1d, c.u8(from + 0x1d));
        c.put32(to + 0x20, c.u32(from + 0x20));
    }
    // A name (0x15 bytes: four words, two halfwords, a byte), as copy_name leaves it in a record.
    void move_name(u32 to, u32 from) {
        for (u32 word = 0; word < 16; word += 4) c.put32(to + word, c.u32(from + word));
        c.put16(to + 0x12, c.u16(from + 0x12));
        c.put16(to + 0x10, c.u16(from + 0x10));
        c.put8(to + 0x14, c.u8(from + 0x14));
    }
    // A record of a value and a summary (the crowds): the best (or its candidate) at `to`.
    void move_valued_summary(u32 to, u32 from) {
        c.put32(to, c.u32(from));
        copy_summary(to + 4, from + 4);
    }

    // ---- the club part of a side --------------------------------------------------------------------------------
    struct CrowdSites {
        u32 high, high_active, low, low_active;  // return addresses of the calls
    };
    // Kinds 6 and 7: the match's crowd against the highest and the lowest.
    void crowd_records(const CrowdSites& s) {
        if (records(6, s.high)) {
            const auto crowd = c.i32(extra + match::crowd);
            const auto candidate = stats + best::crowd_high + twin;
            if (crowd > 0 && (c.i32(candidate) == -1 || crowd > c.i32(candidate))) {
                c.put32(candidate, c.u32(extra + match::crowd));
                copy_summary(candidate + 4, summary_at());
                const auto record = stats + best::crowd_high;
                if (c.i32(record) == -1 || c.i32(extra + match::crowd) > c.i32(record)) {
                    if (results_counted() >= 3 && current_competition(s.high_active)) flag(6);
                    move_valued_summary(record, candidate);
                }
            }
        }
        if (records(7, s.low)) {
            const auto crowd = c.i32(extra + match::crowd);
            const auto candidate = stats + best::crowd_low + twin;
            if (crowd > 0 && (c.i32(candidate) == -1 || crowd < c.i32(candidate))) {
                c.put32(candidate, c.u32(extra + match::crowd));
                copy_summary(candidate + 4, summary_at());
                const auto record = stats + best::crowd_low;
                if (c.i32(record) == -1 || c.i32(extra + match::crowd) < c.i32(record)) {
                    if (results_counted() >= 3 && current_competition(s.low_active)) flag(7);
                    move_valued_summary(record, candidate);
                }
            }
        }
    }

    // The runs: `counter` is the club row's counter (start date at +4, end date at +0xc), `record` the kind's best (the
    // candidate at +twin: value, start date +4, end date +0xc, club id +0x14), the frame slot where the original keeps
    // the best's start date for its comparison, and the length from which a record is news.
    struct RunRecord {
        std::int8_t kind;
        u32 counter, record, slot, news_length, stat_back;
    };
    void run_record(const RunRecord& r) {
        c.put32(row + r.counter, c.u32(row + r.counter) + 1);
        if (c.i32(row + r.counter) == 1) copy_date(c, defaults, row + r.counter + 4);
        copy_date(c, defaults, row + r.counter + 0xc);
        if (!records(r.kind, r.stat_back)) return;
        const auto length = [&] { return c.i32(row + r.counter); };
        const auto candidate = stats + r.record + twin, record = stats + r.record;
        if (!(c.i32(candidate) == -1 || length() > c.i32(candidate))) return;
        c.put32(candidate, c.u32(row + r.counter));
        copy_date(c, row + r.counter + 4, candidate + 4);
        copy_date(c, row + r.counter + 0xc, candidate + 0xc);
        c.put32(candidate + 0x14, c.u32(club));
        if (!(c.i32(record) == -1 || length() > c.i32(record))) return;
        if (length() >= i32(r.news_length)) {
            // The best's start date through the frame (two words), compared halfword by halfword.
            c.put32(frame.at(r.slot), c.u32(record + 4));
            c.put32(frame.at(r.slot + 4), c.u32(record + 8));
            const bool same_start = c.u16(frame.at(r.slot + 2)) == c.u16(row + r.counter + 6) &&
                                    c.i16(frame.at(r.slot)) == c.i16(row + r.counter + 4);
            if (!same_start || c.u32(club) != c.u32(record + 0x14)) flag(u32(r.kind));
        }
        c.put32(record, c.u32(candidate));
        copy_date(c, candidate + 4, record + 4);
        copy_date(c, candidate + 0xc, record + 0xc);
        c.put32(record + 0x14, c.u32(candidate + 0x14));
    }

    // The person (a 0x70-byte record) who belongs to the match's competition and whose club is (or is not) `club`: the
    // news event's subject; 0 for none.
    u32 event_person(bool of_club) {
        const auto count = c.i32(c.toc(cell::person_count));
        auto person = c.u32(c.toc(cell::persons));
        for (i32 left = count; left > 0; --left, person += person_record_size) {
            const auto link = c.u32(person + person_record::link);
            if (link == 0 || c.u32(link) != c.u32(extra + match::competition_ref)) continue;
            if (person != 0 && !(c.i32(person) < count)) continue;
            if ((c.u32(person + person_record::club) == club) != of_club) continue;
            return person;
        }
        return 0;
    }
    // After a run of wins (or of defeats) of a club that has a manager's staff: three draws of the pooled generator and
    // the event 0x51 (0x50): `length` the row's counter of the opposite run, `draws` the return addresses of the three
    // reseeds, `call_back` the event's.
    void run_event(bool wins, u32 length, const u32 (&draws)[3], u32 call_back) {
        const auto owner = c.u32(club + club_record::owner);
        if (owner == 0 || c.u32(fixture + fixture_record::owner) != owner) return;
        const auto manager = c.u32(club + club_record::manager);
        if (manager == 0 || std::int8_t(c.u8(manager + 0x120)) == 0 || c.u32(club + club_record::staff) == 0) return;
        const auto first = draw(draws[0]);
        const auto run = c.i32(row + length);
        if (!(run > first % 10 + 10 && c.u8(row + cr::games) >= run)) return;
        const auto second = draw(draws[1]);
        if (!(c.i16(club + club_record::reputation) > second % 10000)) return;
        const auto third = draw(draws[2]);
        if (third % 3 != 0) return;
        const auto person = event_person(wins);
        c.set({{3, c.u32(c.toc(cell::events))}, {4, club}, {5, wins ? 0x51u : 0x50u}, {6, person}, {7, fixture},
               {8, u32(i32(std::int8_t(c.u8(row + length + 3))))}, {9, 0xffffffffu}});
        c.call(news_event, call_back);
    }

    // The category kept in the club record's flags byte (the top three bits of the byte at +0x40 of its 0x4c-byte
    // entry in the owner's table), raised by one.
    u32 discipline_cell() {
        const auto owner = c.u32(c.toc(cell::discipline_owner));
        return c.u32(owner) + c.u32(club) * 0x4c + 0x40;
    }
    // A fine: the club and its category, the amount; then the category goes up by one, and the amount is debited.
    void fine(i32 category, i32 amount, u32 account, u32 fine_back, u32 debit_back) {
        c.set(18, u32(amount));
        c.set({{3, club}, {4, u32(category)}, {5, u32(amount)}});
        c.call(fine_club, fine_back);
        if (club != 0) {
            const auto at = discipline_cell();
            const auto byte = c.u8(at);
            const auto top = i32(std::int8_t(byte & 0xe0)) >> 5;
            if (top < 4) c.put8(at, std::uint8_t((byte & 0x1f) | (((top + 1) << 5) & 0xe0)));
        }
        c.set({{3, account}, {4, u32(amount)}});
        c.call(debit_account, debit_back);
    }

    void side_part() {
        club = c.u32(fixture + (side == 0 ? fixture_record::home : fixture_record::away));
        c.set(22, club);
        c.set({{3, fixture}, {4, club}, {5, summary_at()}});
        c.call(fill_summary, 0x104538f4);
        base = extra + c.u32(frame.at(local::side_offset));
        c.set(20, base);
        c.set({{3, stats}, {4, club}});
        c.link(0x10453908);
        row = find_club_row(c, stats, club);
        c.set(15, row);
        if (row == 0) {
            c.set({{3, stats}, {4, club}});
            c.link(0x1045391c);
            row = add_club_row(c, stats, club);
            c.set(15, row);
        }
        c.put8(row + cr::games, c.u8(row + cr::games) + 1);
        c.set(3, summary_at());
        c.call(result_letter, 0x10453934);
        const auto letter = c.r(3) & 0xff;
        c.set(17, c.r(3));

        const auto shift_form = [&](u32 first) {  // five results, the newest first
            for (u32 n = 4; n > 0; --n) c.put8(row + first + n, c.u8(row + first + n - 1));
            c.put8(row + first, letter);
        };
        if (venue() == 1) {
            c.put8(row + cr::home_games, c.u8(row + cr::home_games) + 1);
            c.put32(row + cr::crowd, c.u32(row + cr::crowd) + c.u32(extra + match::crowd));
            shift_form(cr::form_home);
            crowd_records({0x10453994, 0x10453a58, 0x10453ae0, 0x10453ba4});
        } else if (venue() == 3 && side == 0) {
            crowd_records({0x10453c40, 0x10453d04, 0x10453d8c, 0x10453e50});
        } else if (venue() == 2) {
            shift_form(cr::form_away);
        }
        shift_form(cr::form);

        if (goals_for() > goals_against()) {
            biggest_win();
            run_record({0xb, cr::win_run, best::win_streak, 0x70, 12, 0x104540cc});
            run_event(true, cr::winless_run, {0x10454254, 0x104542c8, 0x1045432c}, 0x104543f4);
            c.put32(row + cr::loss_run, 0);
            c.put32(row + cr::winless_run, 0);
        } else if (goals_for() < goals_against()) {
            run_record({0xc, cr::loss_run, best::loss_streak, 0x68, 12, 0x1045445c});
            run_event(false, cr::unbeaten_run, {0x104545dc, 0x10454650, 0x104546b4}, 0x10454778);
            c.put32(row + cr::win_run, 0);
            c.put32(row + cr::unbeaten_run, 0);
        }
        if (goals_for() >= goals_against()) {
            run_record({0xd, cr::unbeaten_run, best::unbeaten_streak, 0x60, 24, 0x104547f0});
            c.put32(row + cr::loss_run, 0);
        }
        if (goals_for() <= goals_against()) {
            run_record({0xe, cr::winless_run, best::winless_streak, 0x58, 24, 0x10454984});
            c.put32(row + cr::win_run, 0);
        }

        goals_in_match();
        goals_totals();
        discipline();
        most_goals();
        players();
    }

    // Kind 9: a win by eight goals or more is news; the summary of the biggest is kept.
    void biggest_win() {
        if (!records(9, 0x10453f48)) return;
        const auto candidate = stats + best::biggest_win + twin, record = stats + best::biggest_win;
        const auto beats = [&](u32 against, u32 back) {
            c.set({{3, summary_at()}, {4, against}});
            c.call(summary_beats_far, back);
            return std::int8_t(c.r(3)) != 0;
        };
        // The summary's third word (+8) is -1 while the record is empty.
        if (!(c.i32(candidate + 8) == -1 || beats(candidate, 0x10453f68))) return;
        copy_summary(candidate, summary_at());
        if (!(c.i32(record + 8) == -1 || beats(record, 0x10453fe8))) return;
        if (goals_for() - goals_against() >= 8) flag(9);
        copy_summary(record, candidate);
    }

    // Kind 10: the most goals in a match, in the first side's part only.
    void most_goals() {
        if (!records(10, 0x10455200) || side != 0) return;
        if (!(goals_for() + goals_against() > 0)) return;
        const auto candidate = stats + best::most_goals + twin, record = stats + best::most_goals;
        const auto beats = [&](u32 against, u32 back) {
            c.set({{3, summary_at()}, {4, against}});
            c.call(summary_beats_near, back);
            return std::int8_t(c.r(3)) != 0;
        };
        if (!(c.i32(candidate + 8) == -1 || beats(candidate, 0x10455240))) return;
        copy_summary(candidate, summary_at());
        if (!(c.i32(record + 8) == -1 || beats(record, 0x104552c0))) return;
        if (goals_for() + goals_against() >= 10) flag(10);
        copy_summary(record, candidate);
    }

    // Kind 2: most goals by a side in a match (`points`: this side's score, a halfword).
    void goals_in_match() {
        const auto points = std::int16_t(c.u16(frame.at(side == 0 ? local::first_points : local::second_points)));
        c.set(17, u32(i32(points)));
        if (!records(2, 0x10454ac8)) return;
        raise_small(best::goals_match, points, 0x10454b58, 2, true);
    }
    // The records of kinds 2..4 (a halfword value, the club's id, the season): `value` against the candidate and the
    // best (-1 while empty); news past the third result of a current competition when the holder changes.
    void raise_small(u32 record_at, i32 value, u32 active_back, std::uint32_t kind, bool needs_positive) {
        if (needs_positive && !(value > 0)) return;
        const auto candidate = stats + record_at + twin, record = stats + record_at;
        if (!(c.i16(candidate) == -1 || value > c.i16(candidate))) return;
        c.put16(candidate, u32(value));
        c.put32(candidate + 4, c.u32(club));
        c.put16(candidate + 8, 0);
        if (!(c.i16(record) == -1 || value > c.i16(record))) return;
        if (results_counted() >= 3) {
            const auto owner = c.u32(stats + stats::competition);
            if ((c.i16(owner + competition_record::season) != i32(c.u16(record + 8)) || c.u32(club) != c.u32(record + 4)) &&
                current_competition(active_back))
                flag(kind);
        }
        c.put16(record, c.u16(candidate));
        c.put32(record + 4, c.u32(candidate + 4));
        c.put16(record + 8, c.u16(candidate + 8));
        c.put16(record + 8, u32(season()));
    }
    // Kinds 3 and 4: the club's goals scored and conceded this competition.
    void goals_totals() {
        const auto scored = [&](u32 total, u32 record_at, std::int8_t kind, u32 stat_back, u32 active_back, i32 goals) {
            if (goals == 0) return;
            c.put8(row + total, c.u8(row + total) + goals);
            if (!records(kind, stat_back)) return;
            raise_small(record_at, c.u8(row + total), active_back, u32(kind), false);
        };
        scored(cr::goals_for, best::goals_scored, 3, 0x10454bb4, 0x10454c40, goals_for());
        scored(cr::goals_against, best::goals_conceded, 4, 0x10454c9c, 0x10454d28, goals_against());
    }

    // The five sums of the match's cards, the yellow and red cards (fines for the club) and kind 5.
    void discipline() {
        for (u32 n = 0; n < 5; ++n)
            c.put8(row + cr::discipline_sums + n, c.u8(row + cr::discipline_sums + n) + c.u8(base + match::cards_first + n));
        const auto yellow = c.u8(base + match::yellow), red = c.u8(base + match::red);
        if (yellow == 0 && red == 0) return;
        c.put8(row + cr::yellow, c.u8(row + cr::yellow) + yellow);
        c.put8(row + cr::red, c.u8(row + cr::red) + red);
        const auto points = i32(std::int16_t(c.u8(row + cr::yellow) + (std::int16_t(c.u8(row + cr::red)) << 2)));
        c.set(19, u32(points));
        const auto finance = c.u32(c.toc(cell::finance));
        if (finance != 0 && c.u32(c.toc(cell::discipline_owner)) != 0) {
            i32 category = 0;
            if (club != 0) category = i32(std::int8_t(c.u8(discipline_cell()) & 0xe0)) >> 5;
            c.set(18, u32(category));
            c.set({{3, finance}, {4, club}});
            c.call(club_account, 0x10454e50);
            const auto account = c.r(3);
            c.set(17, account);
            const auto reputation = [&] { return i32(c.i16(club + club_record::reputation)); };
            if (category == 0 && points > 0x41) {
                fine(category, reputation() * 3 + 0x9c4, account, 0x10454e80, 0x10454ed4);
            } else if (category == 1 && points > 0x5a) {
                fine(category, reputation() * 5 + 10000, account, 0x10454f08, 0x10454f5c);
            } else if (category == 2 && points > 0x73) {
                fine(category, reputation() * 10 + 25000, account, 0x10454f90, 0x10454fe4);
            } else if (category > 2 && points > 0x8c) {
                if (draw(0x10455020) % 10 == 0)
                    fine(category, reputation() * 10 + 25000, account, 0x10455078, 0x104550cc);
            }
        }
        const auto score = i32(c.u8(row + cr::yellow)) + i32(c.u8(row + cr::red)) * 3;
        c.set(17, u32(score));
        if (!records(5, 0x104550e8)) return;
        const auto candidate = stats + best::cards + twin, record = stats + best::cards;
        const auto worse = [&](u32 at) {  // the stored pair (two signed bytes): -1 while empty, else its weight
            const auto first = i32(std::int8_t(c.u8(at)));
            return first == -1 || score > first + i32(std::int8_t(c.u8(at + 1))) * 3;
        };
        if (!worse(candidate)) return;
        c.put8(candidate, c.u8(row + cr::yellow));
        c.put8(candidate + 1, c.u8(row + cr::red));
        c.put32(candidate + 4, c.u32(club));
        c.put16(candidate + 8, 0);
        if (!worse(record)) return;
        if (results_counted() >= 3 && c.u8(row + cr::yellow) >= 2 && c.u8(row + cr::red) >= 2) {
            const auto owner = c.u32(stats + stats::competition);
            if ((c.i16(owner + competition_record::season) != i32(c.u16(record + 8)) || c.u32(club) != c.u32(record + 4)) &&
                current_competition(0x104551b4))
                flag(5);
        }
        c.put8(record, c.u8(candidate));
        c.put8(record + 1, c.u8(candidate + 1));
        c.put32(record + 4, c.u32(candidate + 4));
        c.put16(record + 8, c.u16(candidate + 8));
        c.put16(record + 8, u32(season()));
    }

    // ---- the players of a side ----------------------------------------------------------------------------------
    // A record that keeps a player's name (copy_name of the person), the club's id and the season: the candidate's byte
    // `value` (an unsigned byte), then the best's.
    struct Named {
        std::int8_t kind;
        u32 record;
        u32 stat_back, name_back, active_back;
    };
    void named_record(const Named& r, u32 person, u32 value) {
        if (!records(r.kind, r.stat_back)) return;
        const auto candidate = stats + r.record + twin, record = stats + r.record;
        const auto weaker = [&](u32 at) {
            const auto stored = i32(std::int8_t(c.u8(at)));
            return stored == -1 || i32(value) > stored;
        };
        if (!weaker(candidate)) return;
        c.put8(candidate, value);
        c.set({{3, person}, {4, candidate + 4}});
        c.call(copy_name, r.name_back);
        c.put32(candidate + 0x1c, c.u32(club));
        c.put16(candidate + 0x20, 0);
        if (!weaker(record)) return;
        if (results_counted() >= 3) {
            const auto owner = c.u32(stats + stats::competition);
            if ((c.u32(record + 0x10) != c.u32(person) || c.u16(record + 0x20) != u32(c.i16(owner + competition_record::season))) &&
                current_competition(r.active_back))
                flag(u32(r.kind));
        }
        move_named(record, candidate, 1);
        c.put32(record + 0x1c, c.u32(candidate + 0x1c));
        c.put16(record + 0x20, c.u16(candidate + 0x20));
        c.put16(record + 0x20, u32(season()));
    }
    // The bytes and the name of a named record: `bytes` bytes of value, then the name (+4).
    void move_named(u32 to, u32 from, u32 bytes) {
        for (u32 n = 0; n < bytes; ++n) c.put8(to + n, c.u8(from + n));
        move_name(to + 4, from + 4);
    }
    // Kind 0x10: goals in this match, five or more are news; no club id, no season.
    void goals_record(u32 person, u32 goals) {
        if (!records(0x10, 0x10455564)) return;
        const auto candidate = stats + best::player_goals_match + twin, record = stats + best::player_goals_match;
        const auto weaker = [&](u32 at) {
            const auto stored = i32(std::int8_t(c.u8(at)));
            return stored == -1 || i32(goals) > stored;
        };
        if (!weaker(candidate)) return;
        c.put8(candidate, goals);
        c.set({{3, person}, {4, candidate + 4}});
        c.call(copy_name, 0x1045559c);
        copy_summary(candidate + 0x1c, summary_at());
        if (!weaker(record)) return;
        if (goals >= 5) flag(0x10);
        move_named(record, candidate, 1);
        copy_summary(record + 0x1c, candidate + 0x1c);
    }
    // Kind 0x14: the player's cards (yellow, red), by yellow + 3 * red.
    void cards_record(u32 person, u32 player_row) {
        const auto score = i32(c.u8(player_row + 0x17)) + i32(c.u8(player_row + 0x18)) * 3;
        c.set(17, u32(score));
        if (!records(0x14, 0x104558f0)) return;
        const auto candidate = stats + best::player_cards + twin, record = stats + best::player_cards;
        const auto weaker = [&](u32 at) {
            const auto first = i32(std::int8_t(c.u8(at)));
            return first == -1 || score > first + i32(std::int8_t(c.u8(at + 1))) * 3;
        };
        if (!weaker(candidate)) return;
        c.put8(candidate, c.u8(player_row + 0x17));
        c.put8(candidate + 1, c.u8(player_row + 0x18));
        c.set({{3, person}, {4, candidate + 4}});
        c.call(copy_name, 0x1045593c);
        c.put32(candidate + 0x1c, c.u32(club));
        c.put16(candidate + 0x20, 0);
        if (!weaker(record)) return;
        if (results_counted() >= 3 && c.u8(player_row + 0x17) >= 2 && c.u8(player_row + 0x18) >= 2) {
            const auto owner = c.u32(stats + stats::competition);
            if ((c.u32(record + 0x10) != c.u32(person) || c.u16(record + 0x20) != u32(c.i16(owner + competition_record::season))) &&
                current_competition(0x104559cc))
                flag(0x14);
        }
        move_named(record, candidate, 2);
        c.put32(record + 0x1c, c.u32(candidate + 0x1c));
        c.put16(record + 0x20, c.u16(candidate + 0x20));
        c.put16(record + 0x20, u32(season()));
    }

    // Kinds 0x15 and 0x16: dates of players (a person's date at +0x34, shifted by DATE against the record's own).
    struct DateCheck {
        u32 summary, date, first, copy, second, back_first, back_second;
        bool first_later;  // the order the check asks of the two dates: the first later (kind 0x15), earlier (0x16)
    };
    struct Dated {
        std::int8_t kind;
        u32 record, flag_date, back_flag;
        bool flag_when_below;  // the date's second halfword is below (kind 0x15) or above (0x16) the limit
        u32 limit, stat_back, name_back;
        DateCheck scratch_check, record_check;
    };
    // Whether the person's date, shifted, orders against the record's as the check asks: the two shifted dates are
    // frame locals; the original copies the first one's eight bytes (the bytes past its five are stack leftovers).
    bool date_check(const DateCheck& k, u32 person) {
        c.set({{3, frame.at(k.first)}, {4, stats + k.summary}, {5, c.u32(stats + k.date)}, {6, c.u32(stats + k.date + 4)}});
        c.call(date_shift, k.back_first);
        const auto word = c.u32(frame.at(k.first)), tail = c.u32(frame.at(k.first + 4));
        c.put32(frame.at(k.copy), word);
        c.put32(frame.at(k.copy + 4), tail);
        c.set({{3, frame.at(k.second)}, {4, defaults}, {5, c.u32(person + person_record::birth)},
               {6, c.u32(person + person_record::birth + 4)}});
        c.call(date_shift, k.back_second);
        const auto a = c.u16(frame.at(k.copy + 2)), b = c.u16(frame.at(k.second + 2));
        if (k.first_later) {
            if (a > b) return true;
            if (a < b) return false;
        } else {
            if (a < b) return true;
            if (a > b) return false;
        }
        const i32 first = c.i16(frame.at(k.copy)), second = c.i16(frame.at(k.second));
        const i32 x = first ^ second;
        const i32 result = (x >> 1) - (x & (k.first_later ? first : second));
        return result < 0;
    }
    void dated_record(const Dated& k, u32 person) {
        if (!records(k.kind, k.stat_back)) return;
        const auto candidate = stats + k.record + twin, record = stats + k.record;
        if (c.i32(candidate + 0x28) != -1 && !date_check(k.scratch_check, person)) return;
        copy_date(c, person + person_record::birth, candidate);
        c.set({{3, person}, {4, candidate + 8}});
        c.call(copy_name, k.name_back);
        copy_summary(candidate + 0x20, summary_at());
        if (c.i32(record + 0x28) != -1 && !date_check(k.record_check, person)) return;
        if (results_counted() >= 3) {
            c.set({{3, frame.at(k.flag_date)}, {4, defaults}, {5, c.u32(person + person_record::birth)},
                   {6, c.u32(person + person_record::birth + 4)}});
            c.call(date_shift, k.back_flag);
            const auto year = c.u16(frame.at(k.flag_date + 2));
            if ((k.flag_when_below ? year < k.limit : year > k.limit) && c.u32(record + 0x14) != c.u32(person)) {
                flag(u32(k.kind));
            }
        }
        copy_date(c, candidate, record);
        move_name(record + 8, candidate + 8);
        copy_summary(record + 0x20, candidate + 0x20);
    }

    void players() {
        const auto count = c.i32(c.toc(cell::person_count));
        c.set({{19, 0}, {21, 0}});
        for (u32 n = 0; n < 20; ++n) {
            c.set({{19, n}, {21, n * match::slot_size}});
            slot = base + match::slots + n * match::slot_size;
            c.set(15, slot);
            if (c.i32(slot) == -1 || c.i32(slot + 4) == -1) continue;
            if (n > 10 && std::int8_t(c.u8(slot + 0x32)) == -1) continue;
            const auto person = c.u32(c.toc(cell::persons)) + c.u32(slot) * person_record_size;
            const auto player = c.u32(c.toc(cell::clubs_table)) + c.u32(slot + 4) * 0x48;
            c.set({{18, person}, {17, player}});
            if (person != 0 && !(c.i32(person) < count)) continue;
            c.set({{3, stats}, {4, player}});
            c.link(0x104553d4);
            auto player_row = find_player_row(c, stats, player);
            c.set(31, player_row);
            if (player_row == 0) {
                c.set({{3, stats}, {4, player}, {5, c.u32(person)}});
                c.link(0x104553ec);
                player_row = add_player_row(c, stats, player, c.u32(person));
                c.set(31, player_row);
            }
            player_part(n, person, player_row);
        }
    }

    void player_part(u32 n, u32 person, u32 pr) {
        c.put32(pr + player_row::club, c.u32(club));
        c.put8(pr + 0x1c, c.u16(fixture + 0x34));
        c.put8(pr + 0xc, c.u8(pr + 0xc) + 1);
        if (n > 10) c.put8(pr + 0xd, c.u8(pr + 0xd) + 1);
        const auto add_byte = [&](u32 to, u32 value) { c.put8(pr + to, c.u8(pr + to) + value); };
        if (c.u8(slot + 0x21) != 0) {
            add_byte(0xe, c.u8(slot + 0x21));
            named_record({0xf, best::player_goals_season, 0x10455444, 0x1045547c, 0x104554e8}, person, c.u8(pr + 0xe));
            goals_record(person, c.u8(slot + 0x21));
        }
        add_byte(0xf, c.u8(slot + 0x22));
        add_byte(0x10, c.u8(slot + 0x23));
        add_byte(0x11, c.u8(slot + 0x24));
        if (c.u8(slot + 0x27) != 0) {
            add_byte(0x12, c.u8(slot + 0x27));
            named_record({0x11, best::player_assists, 0x10455724, 0x1045575c, 0x104557c8}, person, c.u8(pr + 0x12));
        }
        if (goals_for() != 0) add_byte(0x13, c.u8(summary_at() + summary::goals_for));
        if (goals_against() != 0) add_byte(0x14, c.u8(summary_at() + summary::goals_against));
        if (goals_for() > goals_against()) add_byte(0x15, 1);
        else if (goals_for() < goals_against()) add_byte(0x16, 1);
        if (c.u8(slot + 0x2c) != 0 || c.u8(slot + 0x2d) != 0) {
            add_byte(0x17, c.u8(slot + 0x2c));
            add_byte(0x18, c.u8(slot + 0x2d));
            cards_record(person, pr);
        }
        if (c.u32(slot + 4) == c.u32(extra + match::competition_ref)) {
            add_byte(0x19, 1);
            named_record({0x13, best::player_apps, 0x10455a6c, 0x10455aa4, 0x10455b10}, person, c.u8(pr + 0x19));
        }
        c.put16(pr + 0x1a, c.u16(pr + 0x1a) + c.u8(slot + 0x35));
        if (std::int8_t(c.u8(extra + match::played)) == 0) {
            const auto add_half = [&](u32 to, u32 value) { c.put16(pr + to, c.u16(pr + to) + value); };
            add_half(0x1e, c.u8(slot + 0x3e));
            add_half(0x20, c.u8(slot + 0x3f));
            add_half(0x22, c.u8(slot + 0x42));
            add_half(0x24, c.u8(slot + 0x28));
            add_half(0x26, c.u8(slot + 0x25));
            add_half(0x28, c.u8(slot + 0x26));
            minutes(n, pr);
        }
        dated_record({0x15, best::first_dated, 0xa0, 0x10455e9c, true, 0x14, 0x10455cd0, 0x10455d8c,
                      {0x53c, 0x51c, 0xb8, 0x50, 0xc0, 0x10455cf8, 0x10455d1c, true},
                      {0x280, 0x260, 0xa8, 0x48, 0xb0, 0x10455e0c, 0x10455e30, true}},
                     person);
        dated_record({0x16, best::second_dated, 0x78, 0x1045614c, false, 0x23, 0x10455f80, 0x1045603c,
                      {0x580, 0x560, 0x90, 0x40, 0x98, 0x10455fa8, 0x10455fcc, false},
                      {0x2c4, 0x2a4, 0x80, 0x38, 0x88, 0x104560bc, 0x104560e0, false}},
                     person);
    }
    // The minutes a player was on: the starter's own count (a byte at +0x34, else +0x30, else the match's length), a
    // substitute's minus the minute he came on.
    void minutes(u32 n, u32 pr) {
        const auto sum = [&](i32 amount) { c.put32(pr + player_row::minutes, c.u32(pr + player_row::minutes) + u32(amount)); };
        const auto signed_byte = [&](u32 at) { return i32(std::int8_t(c.u8(slot + at))); };
        const auto played = [&] { return i32(c.i16(extra + match::minutes)); };
        if (n < 11) {
            if (signed_byte(0x34) > -1) sum(signed_byte(0x34));
            else if (signed_byte(0x30) > -1) sum(signed_byte(0x30));
            else sum(played());
        } else {
            const auto on = signed_byte(0x32);
            if (on == -1) return;
            if (signed_byte(0x34) > -1) sum(signed_byte(0x34) - on);
            else if (signed_byte(0x30) > -1) sum(signed_byte(0x30) - on);
            else sum(played() - on);
        }
    }

    Cpu& c;
    const Frame& frame;
    u32 stats, fixture, extra;
    u32 defaults = 0, side = 0, club = 0, row = 0, base = 0, slot = 0;
};
}

std::uint32_t apply_result(Cpu& c, std::uint32_t stats, std::uint32_t fixture, std::uint32_t extra, std::uint32_t first_points,
                           std::uint32_t second_points) {
    Frame frame(c, 0x104537b0, 0x190, guest::Saves{.first_gpr = 13});
    c.set({{14, c.toc(cell::clubs_table)}, {28, stats}, {23, c.toc(cell::person_count)}, {29, fixture}, {24, c.toc(cell::persons)},
           {30, extra}, {25, c.toc(cell::salt)}, {13, c.toc(cell::pool_base)}, {26, c.toc(cell::pool_cursor)},
           {27, c.toc(cell::defaults)}, {17, flag(c)}, {16, buffer(c)}, {15, pool(c)}});
    c.put16(frame.at(local::first_points), first_points);
    c.put16(frame.at(local::second_points), second_points);
    put_default_date(c, frame.at(local::summary));
    if (fixture == 0) {
        assertion(c, frame, 0x10453820, 0xf8, 0xd0, 0xed, {});
        c.put8(flag(c), 0);
        return 0;
    }
    if (extra == 0) {
        assertion(c, frame, 0x10453880, 0xd8, 0xc8, 0xf5, {});
        c.put8(flag(c), 0);
        return 0;
    }
    c.put32(frame.at(local::side_offset), 0);
    c.set(16, 0);
    ResultUpdate update(c, frame, stats, fixture, extra);
    update.run();
    return 1;
}
}
