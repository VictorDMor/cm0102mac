#pragma once
#include "selection.hpp"

namespace cm::aot::domestic_awards {
// Award groups with an annual ranking in addition to league statistics.
// The annual ratings pointer lives on the award manager, not on the group.
struct Ranking : Selection {
    using Selection::Selection;
    void publish(Word back) { owned<try_modern_nation_awards>(0x10444580, back); }

    void national(Word slot, unsigned filter, Int nation, Word back, Word ratingsOffset = 12) {
        c.set(6, any);
        c.set(0, 0);
        c.put32(c.sp() + 0x38, any);
        c.set(3, group.address);
        c.set(5, c.toc(-0x7bb4));
        c.set(4, today);
        c.put32(c.sp() + 0x3c, 0);
        c.set(filter == 7 ? 8 : 7, any);
        c.set(filter, c.toc(nation));
        c.set(9, any);
        c.put32(c.sp() + 0x40, any);
        c.set(10, any);
        c.set(11, c.u32(group.awards()));
        c.set(6, c.u32(c.r(5)));
        c.set(5, c.u32(Group::slot(c.r(11), slot)));
        c.set(6, c.u32(c.r(6) + ratingsOffset));
        c.set(filter, c.u32(c.r(filter)));
        publish(back);
    }
    // France and Sweden use different nationality fields, but retain
    // their original ratings object for all these selections.
    void category(Word slot, Word kind, unsigned filter, Word back, unsigned ratings = 27) {
        c.set(5, any);
        c.set(0, kind);
        c.put32(c.sp() + 0x38, any);
        c.set(3, group.address);
        c.set(4, today);
        c.set(6, c.r(ratings));
        c.put32(c.sp() + 0x3c, kind);
        c.set(7, any);
        if (filter != 8) c.set(8, any);
        c.set(9, any);
        if (filter != 10) c.set(10, any);
        c.put32(c.sp() + 0x40, any);
        c.set(5, c.u32(group.awards()));
        c.set(filter, c.u32(c.r(31)));
        c.set(5, c.u32(Group::slot(c.r(5), slot)));
        publish(back);
    }

    // The national selector keeps the same ratings list for the next
    // categories. France reads the first list and Ireland the second.
    void firstNational(Word slot, Word back, unsigned ratings, Word offset) {
        c.set(4, c.toc(-0x7bb4));
        c.set(5, any);
        c.set(0, 0);
        c.set(3, group.address);
        c.set(6, c.u32(c.r(4)));
        c.set(4, today);
        c.set(8, any);
        c.set(9, any);
        c.set(ratings, c.u32(c.r(6) + offset));
        c.set(10, any);
        c.put32(c.sp() + 0x38, any);
        c.set(6, c.r(ratings));
        c.put32(c.sp() + 0x3c, 0);
        c.put32(c.sp() + 0x40, any);
        c.set(5, c.u32(group.awards()));
        c.set(7, c.u32(c.r(31)));
        c.set(5, c.u32(Group::slot(c.r(5), slot)));
        publish(back);
    }

    void frenchRankings(Word back = 0x1043ef38, unsigned ratings = 27) {
        firstNational(1, back, ratings, 12);

        c.set(8, c.u32(c.r(31)));
        c.set(5, any);
        c.set(0, 0);
        c.set(3, group.address);
        c.put32(c.sp() + 0x38, any);
        c.set(4, today);
        c.set(6, c.r(ratings));
        c.set(9, c.r(8));
        c.put32(c.sp() + 0x3c, 0);
        c.set(7, any);
        c.set(10, any);
        c.put32(c.sp() + 0x40, any);
        c.set(5, c.u32(group.awards()));
        c.set(5, c.u32(Group::slot(c.r(5), 2)));
        publish(back + 0x3c);

        category(4, 3, 8, back + 0x78, ratings);
        category(5, 4, 8, back + 0xb4, ratings);
    }

    void dutchRankings() {
        c.set(3, c.toc(-0x7bb4));
        c.set(5, 0);
        c.set(6, c.u32(c.r(30)));
        c.set(0, any);
        c.set(8, c.u32(c.r(3)));
        c.set(3, group.address);
        c.set(4, today);
        c.set(7, any);
        c.set(26, c.u32(c.r(8) + 12));
        c.set(9, any);
        c.set(10, any);
        c.put32(c.sp() + 0x38, c.r(6));
        c.set(6, c.r(26));
        c.put32(c.sp() + 0x3c, 0);
        c.put32(c.sp() + 0x40, any);
        c.set(5, c.u32(group.awards()));
        c.set(8, c.u32(c.r(31)));
        c.set(5, c.u32(Group::slot(c.r(5), 6)));
        publish(0x104403e8);

        c.set(4, c.u32(c.r(29)));
        c.set(5, 0);
        c.set(0, any);
        c.set(3, group.address);
        c.put32(c.sp() + 0x38, c.r(4));
        c.set(4, today);
        c.set(6, c.r(26));
        c.set(7, any);
        c.put32(c.sp() + 0x3c, 0);
        c.set(9, any);
        c.set(10, any);
        c.put32(c.sp() + 0x40, any);
        c.set(5, c.u32(group.awards()));
        c.set(8, c.u32(c.r(31)));
        c.set(5, c.u32(Group::slot(c.r(5), 9)));
        publish(0x10440428);
    }

    void swedishManager() {
        c.set(6, c.toc(-0x7bb4));
        c.set(3, group.address);
        c.set(5, c.u32(group.awards()));
        c.set(4, today);
        c.set(6, c.u32(c.r(6)));
        c.set(5, c.u32(c.r(5)));
        c.set(27, c.u32(c.r(6) + 12));
        c.set(6, c.u32(c.r(30)));
        owned<try_modern_nation_awards>(0x10444c40, 0x1044a3cc);
    }
};
} // namespace cm::aot::domestic_awards
