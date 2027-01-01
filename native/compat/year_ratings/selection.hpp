#pragma once
#include "ranking.hpp"
#include "database_adapter.hpp"
#include "qsort4x_adapter.hpp"
#include "record_list_adapter.hpp"

namespace cm::aot::year_ratings {

struct Selection : Call {
    using Call::Call;
    const Word output = c.r(4);
    const int requested = std::int16_t(c.r(5));

    // One sort precedes all passes. Invalid orders leave the table as is.
    void sort(int statistic, Word first) {
        if (statistic < 0 || statistic > 5) return;
        if (statistic) c.compare(0, statistic, statistic);
        c.set({{3, history.rows()}, {5, History::stride}, {4, history.count()},
               {6, c.toc(-0x49c8 - 4 * statistic)}});
        const Word back = first + (statistic ? 4 + 32 * statistic : 0);
        owned<try_modern_qsort4x>(0x10768300, back);
    }

    // Both loops check the entire requested output, even before filling
    // the first slot. A stale row pointer in an unused slot can exclude it.
    template<bool Regional> bool alreadySelected(Word candidate) {
        constexpr unsigned cursor = Regional ? 4 : 7, offset = Regional ? 5 : 9;
        constexpr unsigned equal = Regional ? 6 : 10, value = Regional ? 0 : 8;
        c.set({{cursor, output}, {equal, 0}, {offset, 0}});
        c.s.wr<4>(guest::reg::ctr, Word(requested));
        c.compare(0, requested, 0);
        for (int i = 0; i < requested; ++i) {
            c.set(value, c.u32(output + 4 * i));
            if (c.r(value) == candidate) {
                c.set(equal, 1);
                break;
            }
            const Word next = (i + 1) * 4;
            c.set({{cursor, output + next}, {offset, next}});
            c.s.wr<4>(guest::reg::ctr, Word(requested - i - 1));
        }
        c.set(Regional ? 0 : 7, c.r(equal));
        record(c.r(equal));
        return c.r(equal) != 0;
    }
};

struct Players : Selection {
    using Selection::Selection;
    const Word nation = c.r(6), employer = c.r(7), exclude = c.r(8);
    const Word domestic = c.r(9), division = c.r(10);

    Word staff(Candidate row) {
        const Word id = row.id();
        c.set(8, c.u32(c.r(29)));
        return c.r(8) + id * 112;
    }

    bool clubNation(Candidate row, Word expected) {
        c.set(7, c.u32(staff(row) + 36));
        if (!c.r(7)) return false;
        c.set(7, c.u32(c.r(7) + 44));
        if (!c.r(7)) return false;
        c.set(7, c.u32(c.r(7) + 104));
        return c.r(7) == expected;
    }

    bool eligible(Candidate row) {
        c.set(7, Word(row.appearances()));
        if (Int(c.r(7)) < Int(c.r(0)) || alreadySelected<false>(row.row)) return false;
        // The national filters read the saved nation. Club and
        // division filters refer to the player's current employer.
        if (nation != Word(-1)) {
            c.set(7, row.nation());
            if (c.r(7) != nation) return false;
        }
        if (employer != Word(-1) && !clubNation(row, employer)) return false;
        if (exclude != Word(-1)) {
            c.set(7, row.nation());
            if (c.r(7) == exclude) return false;
        }
        if (domestic != Word(-1)) {
            if (!clubNation(row, domestic)) return false;
            c.set(7, row.nation());
            if (c.r(7) != domestic) return false;
        }
        const int ageLimit = std::int8_t(c.r(26));
        c.set(9, Word(ageLimit));
        if (ageLimit != -1) {
            c.set(7, Word(std::int8_t(c.i16(staff(row) + 92))));
            if (Int(c.r(7)) > ageLimit) return false;
        }
        if (division == Word(-1)) return true;
        c.set(7, c.u32(staff(row) + 36));
        if (!c.r(7)) return false;
        c.set(7, c.u32(c.r(7) + 48));
        if (!c.r(7)) return false;
        c.set(7, c.u32(c.r(7)));
        return c.r(7) == division;
    }

    void run() {
        save<19>();
        c.set({{11, c.toc(-0x7b80)}, {30, history.base}, {29, c.toc(-0x7be0)}, {31, output},
               {20, c.r(5)}, {21, nation}, {22, employer}, {23, exclude}, {24, domestic}, {25, division},
               {28, 0}, {19, 0}, {27, 25}});
        push(0x70);
        const auto year = c.u16(c.r(11) + 2);
        c.set(3, c.u8(c.sp() + 0xab));
        c.set(26, c.u8(c.sp() + 0xaf));
        if (year == 2001 && history.day() > 360) c.set(27, 15);
        const int criterion = std::int8_t(c.r(3));
        c.set(0, Word(criterion));
        record(c.r(0));
        sort(criterion, 0x1044ed14);
        c.set(5, Word(requested));

        int selected = 0;
        for (int minimum = Int(c.r(27)); minimum > 0; minimum -= 5) {
            c.set({{0, Word(minimum)}, {3, 0}, {6, 0}});
            for (Word i = 0; ; ++i) {
                c.set(4, history.count());
                if (Int(i) >= Int(c.r(4)) || selected >= requested) break;
                const Word row = history.rows() + i * History::stride;
                c.set(4, row);
                if (eligible({c, row})) {
                    c.put32(output + 4 * selected, row);
                    ++selected;
                }
                c.set({{3, (i + 1) * History::stride}, {6, i + 1}});
            }
            c.compare(0, selected, requested);
            if (selected == requested) return finish<19>(0x70, Word(selected));
        }
        record(0);
        finish<19>(0x70, Word(selected));
    }
};
inline void selectPlayers(State& s, Port* port) { Players(s, 0x1044ec90, port).run(); }

struct Positions : Selection {
    using Selection::Selection;
    const Word continent = c.r(6), excluded = c.r(9);
    const int positions = std::int16_t(c.r(7)), criterion = std::int8_t(c.r(8));

    bool regional(Candidate row) {
        if (continent == Word(-1)) return true;
        c.set(0, c.u32(c.r(21)));
        if (c.r(0) == continent) {
            const auto id = row.id();
            c.set(5, c.u32(c.r(22)));
            c.set(4, c.u32(c.r(5) + id * 112 + 36));
            if (!c.r(4)) return false;
            c.set(4, c.u32(c.r(4) + 44));
            if (!c.r(4)) return false;
            c.set(4, c.u32(c.r(4) + 116));
            if (!c.r(4)) return false;
            c.set(0, c.u32(c.r(4) + 8));
            if (c.r(0) != continent) return false;
        }
        const Word nation = row.nation();
        if (Int(nation) < 0) return true;
        c.set({{6, c.u32(c.r(20))}, {4, c.u32(c.r(19))}});
        c.set(5, c.u32(c.r(6) + nation * 296 + 116));
        c.set(0, c.r(4) + continent * 200);
        return c.r(5) == c.r(0);
    }

    bool position(Candidate row) {
        c.set(0, Word(positions));
        record(c.r(0));
        if (!positions) return true;
        const Word id = row.id();
        c.set(3, c.u32(c.r(22)) + id * 112);
        c.set(0, c.u32(c.r(3) + 20));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return true;
        owned<try_modern_database>(0x100db1b0, 0x1044f1e8);
        c.set(3, Word(std::int16_t(c.r(3))));
        c.set(0, Word(positions) & c.r(3));
        record(c.r(0));
        return c.r(0) != 0;
    }

    // A previous selection can contain this staff ID at a different row.
    // Reset the list cursor for each candidate. The list and the table
    // remain live across both the position and cursor calls.
    bool usedElsewhere(Word offset) {
        c.compare_logical(0, excluded, 0);
        if (!excluded) return false;
        c.set(0, c.u32(excluded + 4));
        c.set(16, 0);
        c.put32(excluded + 12, c.r(0));
        for (;;) {
            c.set(3, excluded);
            owned<try_modern_record_list>(0x10738e00, 0x1044f23c);
            c.compare_logical(0, c.r(3), 0);
            if (!c.r(3)) break;
            const Word person = c.u32(c.r(3));
            const auto rows = history.rows();
            c.set({{3, c.u32(person)}, {0, c.u32(rows + offset)}});
            c.compare(0, Int(c.r(3)), Int(c.r(0)));
            if (c.r(3) == c.r(0)) {
                c.set(16, 1);
                break;
            }
        }
        c.set(0, c.r(16));
        record(c.r(0));
        return c.r(0) != 0;
    }

    void run() {
        save<15>();
        c.set({{19, c.toc(-0x7520)}, {25, history.base}, {20, c.toc(-0x7b98)}, {26, output},
               {21, c.toc(-0x6b9c)}, {15, c.r(5)}, {22, c.toc(-0x7be0)}, {27, continent},
               {28, c.r(7)}, {29, excluded}, {31, 0}, {24, 0}, {30, 25}});
        push(0x80, 8);
        sort(criterion, 0x1044f010);
        c.set(17, Word(requested));

        int selected = 0;
        for (int minimum = 25; minimum > 0; minimum -= 5) {
            c.set({{30, Word(minimum)}, {23, Word(minimum)}, {15, 0}, {18, 0}});
            for (Word i = 0; ; ++i) {
                c.set(0, history.count());
                if (Int(i) >= Int(c.r(0)) || selected >= requested) break;
                const auto offset = i * History::stride;
                const Candidate row{c, history.rows() + offset};
                c.set(3, row.row);
                c.set(0, Word(row.appearances()));
                if (Int(c.r(0)) >= minimum && !alreadySelected<true>(row.row) && regional(row) &&
                    position(row) && !usedElsewhere(offset)) {
                    c.set(0, history.rows() + offset);
                    c.set(31, ++selected);
                    c.put32(output + c.r(24), c.r(0));
                    c.set(24, c.r(24) + 4);
                }
                c.set({{18, offset + History::stride}, {15, i + 1}});
            }
            c.compare(0, selected, requested);
            if (selected == requested) return finish<15>(0x80, Word(selected));
        }
        record(0);
        finish<15>(0x80, Word(selected));
    }
};
inline void selectByPosition(State& s, Port* port) { Positions(s, 0x1044efb0, port).run(); }
} // namespace cm::aot::year_ratings
