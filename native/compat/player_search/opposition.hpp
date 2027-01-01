#pragma once
#include "bulletin.hpp"

namespace cm::aot::player_search {
// The opposition summary first counts eligible players, then repeats
// the live checks while building a temporary array of 28-byte records.
struct Opposition : Visits {
    using Visits::Visits;
    Word subject() const { return c.r(21); }
    Word player() { return keep(3, c.u32(subject() + 20)); }
    Word features() const { return c.r(16) + 20; }
    void mark(Word bits) {
        c.put32(features(), keep(0, c.u32(features()) | bits));
    }
    Int attribute(Word p, Word index) { return keep(0, c.i8(p + index)); }
    bool position(Word p, Word index) {
        const Word value = keep(0, c.u8(p + index));
        c.compare(0, value, 20);
        return value == 20;
    }
    void positions(Word p) {
        if (position(p, 17)) mark(0x200);
        p = player();
        if (position(p, 21)) {
            if (position(p, 25)) mark(0x100);
            else if (position(p, 20) || position(p, 19)) mark(0x1000);
            else if (position(p, 17) || position(p, 18)) mark(0x2000);
            else mark(0x100);
        }
        p = player();
        if (position(p, 20) || position(p, 18) || position(p, 19)) {
            mark(position(p, 17) ? 0x2000 : 0x400);
            p = player();
            if (position(p, 24) || position(p, 23)) mark(0x1000);
        }
        if (position(player(), 15)) mark(0x800);
    }
    void attributes() {
        Word p = player();
        const Word raw = keep(4, c.u8(p + 46));
        if (above(keep(0, std::int8_t(raw)), 18) && above(attribute(p, 43), 14) && above(attribute(p, 61), 15))
            mark(0x20);
        else if (below(keep(0, std::int8_t(raw)), 6)) mark(0x10);
        p = player();
        if (above(attribute(p, 68), 14) && above(attribute(p, 28), 10) && above(attribute(p, 62), 14)) mark(2);
        const Int pace = attribute(player(), 54);
        if (above(pace, 18)) mark(4);
        else if (below(pace, 6)) mark(8);
        const Int form = attribute(player(), 33);
        if (above(form, 15)) mark(0x80000);
        else if (below(form, 5)) mark(0x400000);
        if (above(attribute(player(), 47), 14)) mark(0x80);
    }

    void stat(Word kind, Word back) {
        const Word manager = load(3, -0x7b3c);
        c.set(5, 6);
        const Word values = load(7, -0x508c);
        c.set(6, kind);
        c.set(3, c.u32(manager));
        c.set(4, c.u32(subject() + 20));
        c.set_f(1, c.f32(values));
        invoke<0x10303560>(back);
    }
    bool higher(unsigned a, unsigned b) {
        fp.fcmp(0, c.f(a), c.f(b));
        return c.cr(0) & 4;
    }
    bool lower(unsigned a, unsigned b) {
        fp.fcmp(0, c.f(a), c.f(b));
        return c.cr(0) & 8;
    }
    void statistics() {
        stat(1, 0x102f465c);
        const Word limits = load(3, -0x508c);
        c.set_f(31, c.f(1));
        c.set_f(0, c.f32(limits + 4));
        if (!higher(31, 0)) return;
        stat(2, 0x102f4690);
        c.set_f(0, c.f64(load(3, -0x507c) + 112));
        if (higher(31, 0)) c.set_f(0, c.f(31));
        c.set_f(0, fp.frsp(c.f(0)));
        const Word role = keep(0, c.u8(player() + 21));
        c.set_f(1, fp.fdivs(c.f(1), c.f(0)));
        if (above(keep(0, std::int8_t(role)), 15)) {
            const Word values = load(3, -0x507c);
            c.set_f(0, c.f64(values + 120));
            if (lower(1, 0)) mark(0x200000);
            else {
                c.set_f(0, c.f64(values + 128));
                if (higher(1, 0)) mark(0x100000);
            }
        }

        stat(17, 0x102f4718);
        const Word cell = load(3, -0x7b3c);
        const Word values = load(4, -0x507c);
        const Word manager = keep(3, c.u32(cell));
        c.set_f(0, c.f64(values + 144));
        c.set_f(1, c.f64(manager + 24));
        fp.fcmp(0, c.f(1), c.f(0));
        if (c.cr(0) & 2) c.set_f(31, c.f64(values + 136));
        else {
            c.set_f(0, c.f64(manager + 16));
            c.set_f(31, fp.fdiv(c.f(0), c.f(1)));
        }
        c.set_f(31, fp.frsp(c.f(31)));
        c.set(4, c.u32(subject() + 20));
        const Word value = invoke<0x10303090>(0x102f4750);
        const Word scaled = keep(3, std::int8_t(value));
        c.set({{0, exponent}, {4, biased(scaled)}});
        const Word constants = load(3, -0x507c);
        c.put32(at(0x538), c.r(4));
        c.set_f(0, c.f64(constants + 120));
        c.put32(at(0x534), exponent);
        c.set_f(3, c.f64(constants + 8));
        c.set_f(0, fp.fadd(c.f(0), c.f(31)));
        c.set_f(2, c.f64(at(0x534)));
        c.set_f(1, c.f64(constants + 152));
        c.set_f(2, fp.fsub(c.f(2), c.f(3)));
        c.set_f(0, fp.frsp(c.f(0)));
        c.set_f(1, fp.fdiv(c.f(2), c.f(1)));
        c.set_f(1, fp.frsp(c.f(1)));
        if (higher(1, 0)) mark(0x800000);
        else {
            c.set_f(0, c.f64(constants + 160));
            c.set_f(0, fp.fsub(c.f(31), c.f(0)));
            c.set_f(0, fp.frsp(c.f(0)));
            if (lower(1, 0)) mark(0x1000000);
        }
    }
    void experience() {
        if (above(attribute(player(), 67), 14)) mark(1);
        if (above(attribute(player(), 61), 14)) mark(0x4000);
        const auto age = [&] { return Int(keep(0, std::int8_t(c.i16(subject() + 92)))); };
        if (below(age(), 22) && below(keep(0, c.i16(player() + 10)), 5750)) mark(0x8000);
        if (above(age(), 34)) mark(0x10000);
        c.set(4, c.u32(subject() + 76));
        load(3, -0x7b80);
        c.set(5, c.u32(subject() + 80));
        if (below(invoke<0x10718130>(0x102f485c), 65)) mark(0x20000);
        const Word injuries = load(3, -0x7ba0);
        c.set(4, subject());
        const Int status = keep(0, std::int8_t(invoke<0x10187680>(0x102f4880, {c.u32(injuries)})));
        c.compare(0, status, 2);
        if (status == 2) mark(0x40000);
    }

    bool eligible(bool writing) {
        const Word base = keep(0, c.u32(list().results()));
        const Word cell = load(3, -0x7be0);
        const Result row{keep(writing ? 4 : 5, base + c.r(13))};
        const Word id = keep(0, c.u32(row.person()));
        const Word people = keep(3, c.u32(cell));
        const Word person = keep(writing ? 21 : 4, people + keep(0, id * 112));
        record(person);
        if (!person) return false;
        const Word p = keep(3, c.u32(person + 20));
        if (!present(p)) return false;
        bool exception = false;
        if (above(keep(0, c.i16(p + 10)), 6750)) {
            const Word stars = keep(0, c.u8(row.base + 44));
            c.compare(0, stars, 3);
            exception = stars == 3;
        }
        if (!exception && !above(keep(0, c.i8(row.base + 44)), 3)) return false;
        const Word manager = load(3, -0x7b40);
        if (writing) c.set(4, person);
        else c.set(6, 0);
        // The last drawn team stays on the stack. A completed search
        // with no pending draws can reach this read without setting it.
        c.set(5, c.u32(lastTeam()));
        if (writing) c.set(6, 0);
        const Word status = invoke<0x103ecef0>(writing ? 0x102f4334 : 0x102f4214, {c.u32(manager)});
        return !flag(status);
    }
    void buildRecord() {
        const auto a = list();
        const Word base = keep(0, c.u32(scratchRows()));
        const Word offset = c.r(13);
        c.set(3, offset + 36);
        const Word data = keep(5, c.u32(a.results()));
        c.set(4, subject());
        const Word record = keep(16, base + c.r(14));
        c.put32(record, keep(0, c.u32(data + offset + 36)));
        const Word contract = invoke<0x10082f20>(0x102f4360, {c.u32(c.r(27))});
        if (present(contract) && below(keep(0, c.i8(contract + 68)), 25)) c.put32(record, keep(0, 0));
        const auto rows = [&](unsigned reg) { return keep(reg, c.u32(a.results())); };
        const Word current = rows(5);
        c.set({{0, offset + 12}, {4, offset + 4}, {3, offset + 8}});
        c.set(5, c.u32(current + offset + 12));
        c.set(0, 0);
        c.put32(record + 4, c.r(5));
        c.put32(record + 8, keep(5, c.u32(rows(5) + offset)));
        c.put32(record + 12, keep(4, c.u32(rows(5) + offset + 4)));
        c.put32(record + 16, keep(3, c.u32(rows(4) + offset + 8)));
        c.put16(record + 24, keep(3, c.i16(player() + 4)));
        c.put32(features(), 0);
        const Word p = player();
        if (present(p)) {
            positions(p);
            attributes();
            statistics();
            experience();
        }
        c.set({{14, c.r(14) + 28}, {20, c.r(20) + 1}});
    }

    bool shortlist() {
        const auto a = list();
        c.set({{17, 0}, {14, 0}, {13, 0}});
        while (below(c.r(14), keep(0, c.i32(a.count())))) {
            if (eligible(false)) c.set(17, c.r(17) + 1);
            c.set({{13, c.r(13) + Result::size}, {14, c.r(14) + 1}});
        }
        const Word count = c.r(17);
        c.compare(0, Int(count), 0);
        if (!count) return true;
        const Word storage = keep(0, invoke<0x10775130>(0x102f4244, {count * 28}));
        record(storage);
        c.put32(scratchRows(), storage);
        if (!storage) return abortSearch(0xd48, 0x102f4268, 136, 96);

        c.set({{18, 0}, {20, 0}, {13, 0}, {14, 0}});
        while (below(c.r(18), keep(0, c.i32(a.count()))) && below(c.r(20), count)) {
            if (eligible(true)) buildRecord();
            c.set({{13, c.r(13) + Result::size}, {18, c.r(18) + 1}});
        }
        c.compare(0, Int(c.r(20)), Int(count));
        if (c.r(20) != count) {
            report(0xe0c, 0x102f48dc, 104, 88);
            const Word running = load(3, -0x7bac);
            c.put8(running, keep(0, 0));
        }
        // The diagnostic does not reduce the original sort count.
        load(6, -0x5090);
        c.set(4, count);
        c.set(3, c.u32(scratchRows()));
        c.set(5, 28);
        invoke<0x10768300>(0x102f4934);
        return true;
    }
    void highlights(Bulletin& article) {
        if (above(c.r(17), 2)) c.set(17, 2);
        article.number(0x102f4958, c.r(17));
        c.compare(0, Int(c.r(17)), 0);
        if (!c.r(17)) return;
        c.set({{16, 0}, {13, 0}});
        while (below(c.r(16), c.r(17)) && below(c.r(16), 2)) {
            const Word base = keep(0, c.u32(scratchRows()));
            c.set(3, article.item);
            const Word index = keep(4, c.u8(article.cursor()));
            const Word row = keep(14, base + c.r(13));
            c.put8(article.cursor(), keep(0, index + 1));
            c.set(5, c.u32(row));
            invoke<0x102cb4b0>(0x102f498c);
            for (Word i = 1; i < 6; ++i) article.word(0x102f498c + i * 24, row + i * 4);
            article.next();
            c.set(5, c.i16(row + 24));
            invoke<0x102cb4b0>(0x102f4a1c);
            c.set({{13, c.r(13) + 28}, {16, c.r(16) + 1}});
        }
        invoke<0x10775170>(0x102f4a3c, {c.u32(scratchRows())});
    }
    template<Word service> void profile(Bulletin& article, Word back) {
        const Word code = invoke<service>(back, {c.r(19)});
        const Word index = keep(4, c.u8(article.cursor()));
        c.set({{5, code}, {3, article.item}, {0, index + 1}, {5, Word(std::int8_t(code))}});
        c.put8(article.cursor(), index + 1);
        invoke<0x102cb4b0>(back + 28);
    }
    void compareClubs(Bulletin& article) {
        const Int opposition = keep(0, c.i32(opponent()));
        c.compare(0, opposition, -1);
        if (opposition == -1 || !present(keep(0, c.u32(managerClub())))) {
            for (Word i = 0; i < 14; ++i) article.number(0x102f4a6c + i * 24, 0);
            return;
        }
        profile<0x100dca00>(article, 0x102f4bb0);
        profile<0x100dcd90>(article, 0x102f4bd4);
        profile<0x100dcc30>(article, 0x102f4bf8);
        profile<0x100dd100>(article, 0x102f4c1c);
        profile<0x100dd380>(article, 0x102f4c40);
        profile<0x100dd200>(article, 0x102f4c64);
        profile<0x100dd500>(article, 0x102f4c88);
        profile<0x100dd680>(article, 0x102f4cac);
        profile<0x100dd9b0>(article, 0x102f4cd0);
        profile<0x100dd7f0>(article, 0x102f4cf4);
        profile<0x100dcfc0>(article, 0x102f4d18);
        Word index = keep(4, c.u8(article.cursor()));
        c.set(3, article.item);
        const Word club = keep(5, c.u32(managerClub()));
        c.put8(article.cursor(), keep(0, index + 1));
        c.set(5, c.u32(club));
        invoke<0x102cb4b0>(0x102f4d50);
        article.next();
        c.set(5, c.i16(c.r(19) + 492));
        invoke<0x102cb4b0>(0x102f4d68);
        c.set(4, c.u32(managerClub()));
        profile<0x100ddb70>(article, 0x102f4d74);

        index = keep(4, c.u8(article.cursor()));
        c.set(3, article.item);
        const Word data = load(5, -0x7984);
        c.put8(article.cursor(), keep(0, index + 1));
        const Word table = keep(5, c.u32(data));
        const Word offset = keep(0, c.u32(c.r(19)) * 8);
        c.set(5, c.i8(keep(5, table + offset) + 4));
        invoke<0x102cb4b0>(0x102f4dc0);
    }
    bool complete() {
        const auto a = list();
        Bulletin article{*this, at(420)};
        progress(article, true);
        const Word id = keep(0, c.u32(opponent()));
        c.set(19, 0);
        c.compare(0, Int(id), -1);
        if (id != Word(-1)) {
            const Word offset = keep(0, id * 584);
            c.set(3, c.u32(c.r(29)));
            c.set(19, c.r(3) + offset);
            if (!shortlist()) return false;
            highlights(article);
        }
        compareClubs(article);
        const bool usable = !flag(keep(8, c.u8(a.special()))) || present(c.r(19));
        bool send = false;
        if (usable) {
            const Int size = keep(0, c.i32(a.count()));
            c.compare(0, size, 0);
            send = size != 0;
        }
        if (send) article.send(0x102f4e08);
        else {
            c.set(4, c.u32(a.nation()));
            c.set(3, a.base);
            c.set(5, c.u8(a.region()));
            c.set(6, c.u32(a.competition()));
            c.set(7, c.u8(a.regional()));
            invoke<0x102ebe80>(0x102f4e24);
        }
        if (!flag(c.u8(a.special()))) invoke<0x102eca90>(0x102f4e38, {a.base});
        return true;
    }
    bool run() {
        if (!active()) return false;
        if (!due()) return true;
        if (!flag(c.u8(stage()))) introduction();
        else {
            filter();
            observe();
            const Int current = keep(4, std::int8_t(keep(4, c.u8(stage()))));
            const Int goal = keep(0, c.i32(stages()));
            c.compare(0, current, goal);
            if (current == goal) {
                if (!complete()) return false;
            } else {
                const Word sign = keep(3, Word(goal) >> 31);
                const Word adjusted = Word(goal) + sign;
                carry(adjusted, 1);
                const Int half = keep(0, Int(adjusted) >> 1);
                c.compare(0, current, half);
                if (current == half) {
                    Bulletin article{*this, at(192)};
                    progress(article, false);
                    article.send(0x102f4f88);
                }
            }
        }
        reschedule();
        return true;
    }
};

inline void updateSearch(State& s, Port* port) {
    Opposition f(s, 0x102f2ea0, port);
    f.enter();
    f.leave(f.run());
}
} // namespace cm::aot::player_search
