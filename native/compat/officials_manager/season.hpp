#pragma once
#include "groups.hpp"
#include "turnover.hpp"

namespace cm::aot::officials_manager {
namespace season {
inline void select(Call& call, Word competition, Manager manager) {
    auto& c = call.cpu;
    c.set(3, c.u32(competition + 8));
    if (call.present(c.r(3))) c.set(0, c.u32(Nation{c.r(3)}.id()));
    else {
        c.set(3, c.toc(slot::nations));
        const auto count = c.i32(c.r(3));
        c.set(21, count);
        c.compare(0, count, 0);
        if (count) {
            call.advance<26>(0x102d47a0);
            SelectionDraw(call, c.r(26), c.r(23)).select(count, 20, 0x102d486c);
        } else c.set(20, 0);
        c.set(0, c.r(20));
    }
    grades::find_group<19, 30, 31>(call, manager, competition);
}

struct Clearance {
    Call& call;
    guest::Cpu& c;
    Manager manager;
    Word first, count;

    // The unrolled loop prepares offsets for later rows as it clears
    // each field. The base can change between any two stores, and the
    // partial register image is visible if the next store faults.
    void batch(Word index) const {
        const Word start = first + index;
        const auto row = [=](Word i) { return Record{(start + i) * Record::bytes}; };
        const auto base = [&](unsigned reg) {
            const auto value = c.u32(manager.grades());
            c.set(reg, value);
            return value;
        };
        const auto clear = [&](Record r, unsigned flags, unsigned points, unsigned total, unsigned matches,
                               unsigned average) {
            c.put8(base(flags) + r.flags(), 0);
            c.put16(base(points) + r.points(), 0);
            c.put16(base(total) + r.total(), 0);
            c.put16(base(matches) + r.matches(), 0);
            c.put_f32(base(average) + r.average(), float(c.f(0)));
        };

        c.set(3, start);
        base(9);
        c.set({{12, row(0).at}, {0, 0}, {6, start + 1}, {4, start + 2}, {8, row(0).flags()}, {5, start + 3}});
        c.put8(c.r(9) + row(0).flags(), 0);
        c.set({{18, row(1).at}, {6, start + 4}});
        base(9);
        c.set({{8, row(0).points()}, {4, row(2).at}, {11, row(0).total()}});
        c.put16(c.r(9) + row(0).points(), 0);
        c.set({{10, row(0).matches()}, {9, row(0).average()}});
        base(12);
        c.set({{5, row(3).at}, {8, row(1).flags()}});
        c.put16(c.r(12) + row(0).total(), 0);
        c.set({{26, row(1).points()}, {25, row(1).total()}});
        base(11);
        c.set({{6, row(4).at}, {24, row(1).matches()}});
        c.put16(c.r(11) + row(0).matches(), 0);
        c.set({{23, row(1).average()}, {22, row(2).flags()}});
        base(10);
        c.set({{21, row(2).points()}, {20, row(2).total()}});
        c.put_f32(c.r(10) + row(0).average(), float(c.f(0)));

        c.set({{19, row(2).matches()}, {18, row(2).average()}, {12, row(3).flags()}});
        base(4);
        c.set({{11, row(3).points()}, {10, row(3).total()}, {9, row(3).matches()}});
        c.put8(c.r(4) + row(1).flags(), 0);
        c.set({{8, row(3).average()}, {5, row(4).flags()}, {4, row(4).points()}});
        c.put16(base(27) + row(1).points(), 0);
        c.put16(base(26) + row(1).total(), 0);
        c.put16(base(25) + row(1).matches(), 0);
        c.put_f32(base(24) + row(1).average(), float(c.f(0)));
        clear(row(2), 23, 22, 21, 20, 19);
        clear(row(3), 18, 12, 11, 10, 9);

        c.put8(base(8) + row(4).flags(), 0);
        c.put16(base(5) + row(4).points(), 0);
        base(9);
        c.set({{8, row(4).total()}, {4, start + 6}, {5, start + 5}});
        c.put16(c.r(9) + row(4).total(), 0);
        c.set({{9, row(5).at}, {5, row(4).matches()}});
        base(8);
        c.set({{3, start + 7}, {22, row(6).at}, {6, row(4).average()}});
        c.put16(c.r(8) + row(4).matches(), 0);
        c.set({{5, row(5).flags()}, {4, row(5).points()}});
        base(8);
        c.set({{23, row(7).at}, {21, row(5).total()}});
        c.put_f32(c.r(8) + row(4).average(), float(c.f(0)));

        c.set({{20, row(5).matches()}, {19, row(5).average()}});
        base(3);
        c.set({{18, row(6).flags()}, {12, row(6).points()}});
        c.put8(c.r(3) + row(5).flags(), 0);
        c.set({{11, row(6).total()}, {10, row(6).matches()}, {9, row(6).average()}});
        base(3);
        c.set({{8, row(7).flags()}, {6, row(7).points()}, {5, row(7).total()}});
        c.put16(c.r(3) + row(5).points(), 0);
        c.set({{4, row(7).matches()}, {3, row(7).average()}, {7, index + 8}});
        c.put16(base(22) + row(5).total(), 0);
        c.put16(base(21) + row(5).matches(), 0);
        c.put_f32(base(20) + row(5).average(), float(c.f(0)));
        clear(row(6), 19, 18, 12, 11, 10);
        clear(row(7), 9, 8, 6, 5, 4);
    }
    void row(Word index) const {
        c.set(0, first + index);
        c.set(3, c.u32(manager.grades()));
        const Word offset = (first + index) * Record::bytes;
        c.set({{9, offset}, {7, index + 1}, {0, offset + 15}});
        c.put8(c.r(3) + c.r(0), 0);
        c.set({{5, offset + 8}, {4, offset + 10}, {3, offset + 12}});
        c.set(6, c.u32(manager.grades()));
        c.set(0, offset + 4);
        c.put16(c.r(6) + c.r(5), 0);
        c.set(5, c.u32(manager.grades()));
        c.put16(c.r(5) + c.r(4), 0);
        c.set(4, c.u32(manager.grades()));
        c.put16(c.r(4) + c.r(3), 0);
        c.set(3, c.u32(manager.grades()));
        c.put_f32(c.r(3) + c.r(0), float(c.f(0)));
    }
    void run() const {
        c.compare(0, Signed(count), 0);
        c.set(7, 0);
        if (Signed(count) <= 0) return;
        c.compare(0, Signed(count), 8);
        c.set(3, count - 8);
        Word i = 0;
        if (count > 8) {
            c.set(0, count - 1);
            c.set_f(0, c.f32(c.r(28)));
            const Word blocks = (count - 1) / 8;
            c.set(0, blocks);
            call.counter(blocks);
            c.compare(0, Signed(count - 8), 0);
            for (; i < blocks * 8; i += 8) {
                batch(i);
                call.counter(blocks - i / 8 - 1);
            }
        }
        c.set(0, count - i);
        c.set_f(0, c.f32(c.r(28)));
        c.set(8, 0);
        call.counter(count - i);
        c.compare(0, Signed(i), Signed(count));
        for (; i < count; ++i) {
            row(i);
            call.counter(count - i - 1);
        }
    }
};
} // namespace season

inline void advance_season(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::advance_season, dispatch);
    auto& c = call.cpu;
    const Manager manager{c.r(3)};
    const Word competition = c.r(4);
    call.save<18>();
    c.set(18, competition);
    call.record(competition);
    c.set(22, c.toc(slot::today));
    c.set(23, c.toc(-0x7b90));
    c.set(29, manager.at);
    c.set(24, c.toc(-0x7b8c));
    c.set(19, 0);
    c.set(25, c.toc(-0x7b88));
    c.set(26, c.toc(-0x7b84));
    c.set(27, c.toc(slot::officials));
    c.set(28, c.toc(slot::defaults));
    call.push(0x90);
    if (!call.active(competition, 0x102d4744)) return call.finish<18>(0x90, 0);

    season::select(call, competition, manager);
    const Word first = c.r(30), count = c.r(31);
    c.set(19, 0);
    for (Word i = 0;; c.set(19, ++i)) {
        c.compare(0, Signed(i), Signed(count));
        if (Signed(i) >= Signed(count)) break;
        season::review(call, first + i);
    }
    season::Clearance{call, c, manager, first, count}.run();
    call.finish<18>(0x90, 1);
}
} // namespace cm::aot::officials_manager
