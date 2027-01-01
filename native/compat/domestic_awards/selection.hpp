#pragma once
#include "calendar.hpp"

namespace cm::aot::domestic_awards {
enum class Nationality { unrestricted, domestic, foreign };
enum class Scope { clubAndPlayer, club, player, either };

struct Selection : Daily {
    using Daily::Daily;
    static constexpr Word any = Word(-1);

    void manager(Word slot, unsigned league, Word back) {
        c.set(5, c.u32(group.awards()));
        c.set(3, group.address);
        c.set(6, c.u32(c.r(league)));
        c.set(4, today);
        c.set(5, c.u32(Group::slot(c.r(5), slot)));
        owned<try_modern_nation_awards>(0x10444c40, back);
    }

    void team(Word slot, unsigned league, Word back) {
        c.set(5, c.u32(group.awards()));
        c.set(3, group.address);
        c.set(4, c.u32(c.r(league)));
        c.set(5, c.u32(Group::slot(c.r(5), slot)));
        owned<try_modern_nation_awards>(0x10446040, back);
    }

    // The last three filters for a league selection live on the caller's
    // stack. Italy passes the same nation in two different filter positions
    // to distinguish the domestic and foreign awards.
    void player(Word slot, unsigned league, Word back, Word statistic, Int age = -1, Word positions = 0,
                Nationality filter = Nationality::unrestricted) {
        const bool exclude = filter == Nationality::foreign;
        c.set(exclude ? 4 : 0, any);
        if (league == 4) c.set(4, c.toc(-0x6968));
        else c.set(3, group.address);
        c.put32(c.sp() + 0x38, any);
        c.set(3, group.address);
        c.set(5, today);
        c.set(7, Word(age));
        c.set(8, positions);
        if (exclude) c.set(0, c.u32(c.r(31)));
        c.put32(c.sp() + 0x3c, c.r(0));
        c.set(9, statistic);
        if (filter != Nationality::domestic) c.set(10, any);
        c.put32(c.sp() + 0x40, any);
        c.set(6, c.u32(group.awards()));
        c.set(4, c.u32(c.r(league)));
        c.set(6, c.u32(Group::slot(c.r(6), slot)));
        if (filter == Nationality::domestic) c.set(10, c.u32(c.r(31)));
        owned<try_modern_nation_awards>(0x104450c0, back);
    }

    void world(Word slot, Scope scope, Word back, Word positions, Word statistic = 17, Int age = -1) {
        if (scope == Scope::clubAndPlayer) c.set(6, c.u32(c.r(31)));
        c.set(scope == Scope::clubAndPlayer ? 4 : 3, positions);
        c.set(0, statistic);
        if (scope == Scope::clubAndPlayer) c.set(3, group.address);
        c.put32(c.sp() + 0x38, positions);
        c.set(3, group.address);
        c.set(4, today);
        if (scope == Scope::either || scope == Scope::player) c.set(6, any);
        if (scope != Scope::player) c.set(7, scope == Scope::clubAndPlayer ? c.r(6) : any);
        c.set(8, any);
        c.put32(c.sp() + 0x3c, statistic);
        if (scope != Scope::either) c.set(9, any);
        c.set(10, Word(age));
        c.set(5, c.u32(group.awards()));
        if (scope != Scope::clubAndPlayer) {
            const unsigned filter = scope == Scope::club ? 6 : scope == Scope::player ? 7 : 9;
            c.set(filter, c.u32(c.r(31)));
        }
        c.set(5, c.u32(Group::slot(c.r(5), slot)));
        owned<try_modern_nation_awards>(0x104459a0, back);
    }
};
} // namespace cm::aot::domestic_awards
