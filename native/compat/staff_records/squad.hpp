#pragma once
#include "rounds.hpp"
#include "media_adapter.hpp"
#include "shortlist_manager_adapter.hpp"

namespace cm::aot::staff_records {
// The victory or relegation applies to up to fifty squad members.
// The competition note can have a narrower list of recipients.
struct SquadLayout {
    unsigned team, player, count, transfers, contracts, date, factors;
};
inline constexpr SquadLayout cupWin{29, 15, 23, 25, 26, 22, 27}, leagueWin{27, 5, 21, 29, 30, 25, 31},
                             goingUp{24, 21, 31, 27, 28, 29, 30}, goingDown{30, 19, 28, 24, 25, 26, 27};

struct SquadEvent : CompetitionEvent {
    using CompetitionEvent::CompetitionEvent;
    static constexpr Word reputation = 492;
    bool eligible(SquadLayout l) {
        const Word person = c.r(l.player);
        c.compare_logical(0, person, 0);
        if (!person) return false;
        const bool league = l.player == 5;
        c.set(league ? 4 : 0, c.u32(person + 20));
        c.compare_logical(0, c.r(league ? 4 : 0), 0);
        if (!c.r(league ? 4 : 0)) return false;
        c.compare_logical(0, person, 0);
        c.set(3, c.u32(person));
        c.set(0, c.u32(c.r(l.count)));
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        if (Int(c.r(3)) >= Int(c.r(0))) return false;
        if (league) {
            c.set(0, c.u32(person + 36));
            c.compare_logical(0, c.r(0), c.r(l.team));
            if (c.r(0) != c.r(l.team)) return false;
        }
        c.set(0, c.u32(c.r(l.team) + 144));
        c.compare_logical(0, person, c.r(0));
        return person != c.r(0);
    }

    void media(unsigned queue, unsigned team, unsigned comp, Word back, bool cup) {
        c.set(3, c.u32(c.r(queue)));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(0, Word(c.i16(c.r(comp) + 24)));
        c.compare(0, Int(c.r(0)), cup ? 10 : 3);
        if (Int(c.r(0)) <= (cup ? 10 : 3)) return;
        c.set({{4, c.r(team)}, {5, c.r(comp)}, {6, 1}});
        owned<try_modern_media>(0x106a6e60, back);
        c.set(0, Word(c.i16(c.r(comp) + 24)));
        c.compare(0, Int(c.r(0)), 12);
        if (Int(c.r(0)) <= 12) {
            if (!cup) return;
            c.set(0, Word(c.i16(c.r(team) + reputation)));
            c.compare(0, Int(c.r(0)), 2500);
            if (Int(c.r(0)) >= 2500) return;
        }
        c.set(3, c.u32(c.r(queue)));
        c.set({{4, c.r(team)}, {5, c.r(comp)}, {6, 3}});
        owned<try_modern_media>(0x106a6e60, back + (cup ? 44 : 32));
    }

    bool adjust(SquadLayout l, Word back, Int amount, bool partial = false) {
        const bool league = l.player == 5;
        c.set(3, league ? c.u32(c.r(16)) : c.r(l.player));
        c.set({{4, Word(amount)}, {5, 1}});
        owned<try_modern_database>(0x100d3570, back);
        c.set(3, c.u32(c.r(l.contracts)));
        if (league) {
            c.set(5, c.r(l.team));
            c.set(4, c.u32(c.r(16)));
        } else c.set({{4, c.r(l.player)}, {5, c.r(l.team)}});
        owned<try_modern_contract_manager>(0x10082f90, back + 16);
        if (partial) c.compare_logical(0, c.r(3), 0);
        else {
            c.set(5, c.r(3));
            record(c.r(5));
        }
        return c.r(3);
    }
    void bonus(Word amount, bool partial = false) {
        const Word address = c.r(partial ? 3 : 5) + 76;
        const unsigned raw = partial ? 5 : 4, value = raw - 1;
        c.set(raw, c.u8(address));
        c.set(value, byte(c.r(raw)));
        c.set(0, c.r(value) + amount);
        c.compare(0, Int(c.r(0)), 100);
        if (Int(c.r(0)) > 100) c.set(0, 100);
        else {
            c.compare(0, Int(c.r(0)), -100);
            c.set(0, Int(c.r(0)) < -100 ? Word(-100) : c.r(raw) + amount);
        }
        c.put8(address, c.r(0));
    }
    Word contractKind() {
        c.set(0, c.u8(c.r(5) + 96) & 15);
        return c.r(0);
    }
    bool reviewable() {
        const Word kind = contractKind();
        c.compare(0, Int(kind), 4);
        if (kind == 4) return false;
        if (kind < 4) {
            c.compare(0, Int(kind), 1);
            return kind >= 1;
        }
        c.compare(0, Int(kind), 6);
        return kind < 6;
    }
    // The club's shortlist entry must still name the same person after
    // checking the contract age. League winners reload the player from
    // the squad slot at both points.
    void review(SquadLayout l, Word back) {
        const bool league = l.player == 5;
        c.set(0, c.u32(c.r(l.transfers)));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return;
        c.set(4, c.u32(c.r(5) + 40));
        c.set(3, c.r(l.date));
        c.set(5, c.u32(c.r(5) + 44));
        owned<try_modern_date>(0x10718130, back);
        c.compare(0, Int(c.r(3)), 300);
        if (Int(c.r(3)) <= 300) return;
        c.set(3, c.u32(c.r(l.transfers)));
        c.set(4, c.r(l.team));
        c.set(5, league ? c.u32(c.r(16)) : c.r(l.player));
        c.set(6, 0);
        c.set(3, c.u32(c.r(3) + 0x988));
        c.set(7, 0);
        owned<try_modern_shortlist_manager>(0x1036d240, back + 36);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        if (league) c.set(4, c.u32(c.r(16)));
        c.set(3, c.u32(c.r(3) + 16));
        c.set(0, c.u32(c.r(league ? 4 : l.player)));
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        if (c.r(3) != c.r(0)) return;
        c.set(3, c.u32(c.r(l.contracts)));
        if (league) c.set(5, 0);
        else c.set(4, c.r(l.player));
        c.set_f(1, c.f64(c.r(l.factors) + 16));
        c.set({{5, 0}, {6, 0}, {7, Word(-1)}, {10, 1}});
        owned<try_modern_contract_manager>(0x10080d30, back + 92);
    }
    void celebrate(SquadLayout l, unsigned cursor, Word back) {
        c.set(0, c.r(cursor) + 152);
        c.set(l.player, c.u32(c.r(l.team) + c.r(0)));
        if (!eligible(l) || !adjust(l, back, 15)) return;
        bonus(l.team == cupWin.team ? 100 : 75);
        if (reviewable()) review(l, back + 152);
    }
};
} // namespace cm::aot::staff_records
