#pragma once
#include "draw.hpp"

namespace cm::aot::officials_manager::appointments {
struct Selection {
    Call& call;
    guest::Cpu& c;
    Manager manager;
    Fixture fixture;
    Word destination;

    void draw(Signed limit, unsigned result, Word refill, DrawFrame frame = {0x38, 0x40, 0x48},
              bool final_pick = false) const {
        if (!final_pick) c.compare(0, limit, 0);
        if (!limit) return c.set(result, 0);
        // Assignment interleaves the factor and nation pointers with
        // the random stream, unlike the four-register pool layout.
        c.set(3, c.u32(c.r(30)));
        c.set(0, c.u32(c.r(25)));
        const auto next = c.r(3) + 2;
        c.set(3, next);
        c.compare_logical(0, next, c.r(0));
        c.put32(c.r(30), next);
        if (next > c.r(0)) {
            c.put32(c.r(30), c.r(26));
            call.refill(refill, c.r(29));
        }
        SelectionDraw(call, c.r(30), c.r(29)).select(limit, result, refill + 0xc8, c.r(28), frame, final_pick);
    }
    bool team_nation(Word team) const {
        c.set(3, c.u32(team));
        c.set(3, c.u32(Club{c.r(3)}.nation()));
        return call.present(c.r(3));
    }
    void full_group() const {
        c.set(0, c.r(19) * Group::bytes);
        c.set(3, c.u32(manager.groups()));
        c.set(3, c.r(3) + c.r(0));
        const Group group{c.r(3)};
        c.set(21, c.u32(group.first()));
        c.set(20, c.u32(group.size()));
    }
    void home_group(Word refill) const {
        if (team_nation(fixture.home())) c.set(19, c.u32(Nation{c.r(3)}.id()));
        else {
            c.set(18, c.u32(c.r(22)));
            draw(Signed(c.r(18)), 19, refill);
        }
        full_group();
    }
    void friendly_group() const {
        c.set(3, c.u32(fixture.home()));
        c.set(4, c.u32(manager.groups()));
        c.set(3, c.u32(Club{c.r(3)}.nation()));
        c.set(0, c.u32(Nation{c.r(3)}.id()));
        c.set(0, c.r(0) * Group::bytes);
        c.set(3, c.r(4) + c.r(0));
        const Group group{c.r(3)};
        c.set(21, c.u32(group.first()));
        c.set(20, c.u32(group.size()));
    }

    // A competition can have several rows. The appointment loop keeps
    // the last match, unlike the first match used for displaying grades.
    void domestic(Word competition) const {
        c.set(3, c.u32(competition + 8));
        if (call.present(c.r(3)) || team_nation(fixture.home()) || team_nation(fixture.away()))
            c.set(22, c.u32(Nation{c.r(3)}.id()));
        else {
            c.set(18, c.u32(c.r(22)));
            draw(Signed(c.r(18)), 22, 0x102d2eb0);
        }

        const Word offset = c.r(22) * Group::bytes;
        c.set({{6, offset}, {7, 0}, {4, 0}});
        for (Word i = 0;; ++i) {
            c.set(0, c.u32(manager.groups()));
            const Group group{c.r(0) + offset};
            c.set(5, group.at);
            const Signed count = c.i16(group.length());
            c.set(0, count);
            c.compare(0, Signed(i), count);
            if (Signed(i) >= count) break;
            c.set(3, c.u32(fixture.competition()));
            const Word row = group.at + i * Group::stride;
            c.set(5, row);
            c.set(0, c.u32(row + 32));
            c.set(3, c.u32(c.r(3)));
            c.compare(0, Signed(c.r(3)), Signed(c.r(0)));
            if (c.r(3) == c.r(0)) {
                c.set(21, c.u32(row + 20));
                c.set(19, 1);
                c.set(20, c.u32(row + 24));
            }
            c.set({{4, (i + 1) * Group::stride}, {7, i + 1}});
        }
        c.set(0, std::int8_t(c.r(19)));
        call.record(c.r(0));
        if (!c.r(0)) {
            const Group group{c.r(5)};
            c.set(21, c.u32(group.first()));
            c.set(20, c.u32(group.size()));
        }
    }

    bool team_continent(Word club) const {
        if (!team_nation(club)) return false;
        c.set(3, c.u32(Nation{c.r(3)}.continent()));
        return call.present(c.r(3));
    }
    void choose_continent(Word competition) const {
        c.set(3, c.u32(competition + 4));
        if (call.present(c.r(3)) || team_continent(fixture.home()) || team_continent(fixture.away())) {
            c.set(21, c.u32(c.r(3) + 8));
        } else {
            c.set(3, c.toc(-0x7524));
            c.set(19, c.u32(c.r(3)));
            draw(Signed(c.r(19)), 20, 0x102d2aa8, {0x50, 0x48, 0x40});
            c.set(21, c.r(20));
        }
    }
    bool participant(Word team, Nation candidate) const {
        if (!team_nation(team)) return false;
        c.set(4, c.u32(Nation{c.r(3)}.id()));
        c.set(3, c.u32(candidate.id()));
        c.compare(0, Signed(c.r(4)), Signed(c.r(3)));
        return c.r(4) == c.r(3);
    }
    bool neutral(Nation nation) const {
        c.set(3, c.u32(nation.continent()));
        if (!call.present(c.r(3))) return false;
        c.set(3, c.u32(c.r(3) + 8));
        c.compare(0, Signed(c.r(21)), Signed(c.r(3)));
        return c.r(21) == c.r(3) && !participant(fixture.home(), nation) && !participant(fixture.away(), nation);
    }
    // With a corrupt count the circular scans can wrap to a value
    // other than the one drawn. Keep the runtime's budget effective.
    void checkpoint(Word& attempts, Word at) const {
        if (++attempts % 65536 == 0) [[unlikely]] {
            c.s.charge(65535);
            c.s.step(at);
        }
    }
    void choose_nation() const {
        c.set(19, c.u32(c.r(22)));
        draw(Signed(c.r(19)), 20, 0x102d2c08, {0x40, 0x48, 0x50});
        const Word count = c.u32(c.r(22));
        c.set({{0, count}, {7, c.r(20)}});
        c.set(5, c.u32(c.r(18)));
        c.set(8, c.r(20));
        const rules::Range range{0, count};
        Word attempts = 0;
        do {
            checkpoint(attempts, 0x102d2d44);
            c.set(3, c.r(7) * Nation::bytes);
            const Nation nation{c.r(5) + c.r(3)};
            c.set(6, nation.at);
            if (neutral(nation)) return c.set(0, c.r(7));
            c.compare(0, Signed(c.r(7) + 1), Signed(count));
            c.set(7, range.next(c.r(7)));
            c.compare(0, Signed(c.r(7)), Signed(c.r(8)));
        } while (c.r(7) != c.r(8));
        c.set(0, c.r(8));
    }

    // International matches use the last quarter of the selected group.
    // Both products are truncated separately. The original factor words
    // and both scratch operands remain visible to observers.
    void international(Word competition) const {
        choose_continent(competition);
        choose_nation();
        guest::Fpu fp(c);
        const Word local = c.sp();
        c.set(3, c.r(0) * Group::bytes);
        c.set(0, 0x43300000);
        c.set(4, c.u32(manager.groups()));
        c.put32(local + 0x40, c.r(0));
        c.set(3, c.r(4) + c.r(3));
        const Group group{c.r(3)};
        c.set_f(3, c.f64(c.r(28) + 8));
        c.set(4, c.u32(group.size()));
        c.put32(local + 0x50, c.r(0));
        c.set(0, c.r(4) ^ 0x80000000);
        c.set_f(4, c.f64(c.r(28) + 16));
        c.put32(local + 0x44, c.r(0));
        c.set_f(1, c.f64(c.r(28) + 24));
        c.put32(local + 0x54, c.r(0));
        c.set_f(2, c.f64(local + 0x40));
        c.set_f(0, c.f64(local + 0x50));
        c.set_f(2, fp.fsubs(c.f(2), c.f(3)));
        c.set(3, c.u32(group.first()));
        c.set_f(0, fp.fsubs(c.f(0), c.f(3)));
        c.set_f(2, fp.fmul(c.f(4), c.f(2)));
        c.set_f(0, fp.fmul(c.f(1), c.f(0)));
        const auto skip = fp.fctiwz(1, c.f(2));
        const auto take = fp.fctiwz(0, c.f(0));
        c.put64(local + 0x48, skip);
        c.put64(local + 0x38, take);
        c.set(0, c.u32(local + 0x4c));
        c.set(20, c.u32(local + 0x3c));
        c.set(21, c.r(3) + c.r(0));
    }

    void choose_group() const {
        c.set(4, c.u32(fixture.competition()));
        if (!call.present(c.r(4))) return home_group(0x102d338c);
        c.set(3, c.toc(-0x7b54));
        c.set(3, c.u32(c.r(3)));
        if (call.friendly(0x102d299c)) return friendly_group();

        const Word competition = c.u32(fixture.competition());
        c.set(4, competition);
        c.set(3, c.toc(slot::leagues));
        c.set(0, c.u32(competition));
        c.set(3, c.u32(c.r(3)));
        c.set(0, c.r(0) * 4);
        c.set(3, c.u32(c.r(3) + c.r(0)));
        if (!call.present(c.r(3))) return home_group(0x102d3200);

        const auto kind = c.i8(c.r(3) + 66);
        c.set(0, kind);
        c.compare(0, kind, kind == 3 ? 3 : kind < 3 ? 1 : 5);
        if (rules::requires_neutral(kind)) international(competition);
        else domestic(competition);
    }

    // Keep the initially selected official if the entire range is busy.
    void choose_official() const {
        const rules::Range range{c.r(21), c.r(20)};
        c.compare(0, Signed(range.count), 1);
        if (range.count == 1) {
            c.set({{22, range.first}, {19, range.first}});
        } else {
            c.set(18, range.draw_limit());
            c.s.wr<1>(guest::reg::xer_ca, range.count != 0);
            call.record(c.r(18));
            draw(Signed(c.r(18)), 19, 0x102d350c, {0x38, 0x40, 0x48}, true);
            const Word index = range.first + c.r(19);
            c.set({{22, index}, {19, index}});
        }
        Word attempts = 0;
        for (;;) {
            checkpoint(attempts, 0x102d3678);
            c.set(0, c.r(22) * Official::bytes);
            c.set(3, c.u32(c.r(27)));
            c.set({{18, range.end()}, {4, c.r(3) + c.r(0)}, {3, manager.at}});
            call.invoke(entry::duty, 0x102d368c);
            c.set(0, std::int8_t(c.r(3)));
            call.record(c.r(0));
            if (!c.r(0)) break;
            c.compare(0, Signed(c.r(22) + 1), Signed(range.end()));
            c.set(22, range.next(c.r(22)));
            c.compare(0, Signed(c.r(22)), Signed(c.r(19)));
            if (c.r(22) == c.r(19)) break;
        }
        c.put16(destination, c.r(22));
    }
};
} // namespace cm::aot::officials_manager::appointments

namespace cm::aot::officials_manager {
inline void appoint(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::appoint, dispatch);
    auto& c = call.cpu;
    call.save<18>();
    c.set(28, c.toc(slot::constants));
    c.set(23, c.r(4));
    c.set(29, c.toc(-0x7b90));
    c.set(31, c.r(3));
    c.set(26, c.toc(-0x7b8c));
    c.set(24, c.r(5));
    c.set(25, c.toc(-0x7b88));
    c.set(19, 0);
    c.set(30, c.toc(-0x7b84));
    c.set(18, c.toc(slot::nation_base));
    c.set(22, c.toc(slot::nations));
    c.set(27, c.toc(slot::officials));
    call.push(0x90);
    const appointments::Selection selection{call, c, {c.r(31)}, {c.r(23)}, c.r(24)};
    const Signed id = c.i32(selection.fixture.id());
    c.set(0, id);
    c.compare(0, id, -2);
    if (id == -2) return call.finish<18>(0x90, 0);
    selection.choose_group();
    selection.choose_official();
    call.finish<18>(0x90, 1);
}
} // namespace cm::aot::officials_manager
