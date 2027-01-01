#pragma once
#include "publicity.hpp"

namespace cm::aot::player_search {
struct Recommendation : Publicity {
    using Publicity::Publicity;

    void registration() {
        const Word transfers = load(3, -0x7b40);
        c.set({{4, person()}, {5, club()}, {6, 1}});
        const Word status = keep(14, invoke<0x103ecef0>(0x102f6d50, {c.u32(transfers)}));
        c.set(13, 0);
        if (flag(status)) {
            const Word cell = load(3, -0x7b40);
            c.set(4, person());
            c.set(5, c.u32(club() + 44));
            c.set(6, 0);
            c.set(3, c.u32(cell));
            c.set({{7, 0}, {8, 1}});
            if (!flag(invoke<0x103ed520>(0x102f6d80))) return;
        }
        c.set(13, 1);
    }
    void fixtureRecord(bool article) {
        if (article) {
            const Word raw = keep(0, c.u8(at(743)));
            const Word clubs = load(3, -0x7be8);
            flag(raw);
            c.set(4, c.u32(clubs));
            c.set(3, fixture());
        } else {
            c.set(3, 1);
            const Word raw = keep(0, c.u8(at(743)));
            c.put8(output() + 100, 1);
            c.set(3, fixture());
            flag(raw);
            const Word clubs = load(4, -0x7be8);
            const Word status = keep(0, c.u8(fixture() + 64));
            c.put8(output() + 101, keep(0, status == 0));
            c.set(4, c.u32(clubs));
        }
        const Word side = keep(0, c.u32(c.r(20) + ((c.cr(0) & 2) ? 0 : 4)));
        const Word offset = keep(0, side * 584);
        invoke<0x1030d4a0>(article ? 0x102f6fcc : 0x102f6e84,
                           {fixture(), c.r(4) + offset, article ? at(248) : output()});
    }
    bool fill() {
        const Word report = output();
        const Int request = keep(0, std::int8_t(mode()));
        c.compare(0, request, 2);
        if (request == 2 && !rated(4)) return false;
        if (!present(keep(0, c.u32(scout() + 36)))) return false;
        c.put8(report + 102, mode());
        c.set(3, player());
        c.put8(report + 84, keep(0, c.u8(list().slot())));
        c.put8(report + 94, keep(0, c.i16(person() + 92)));
        c.put16(report + 96, invoke<0x10117490>(0x102f6df4));
        c.set({{3, person()}, {4, report + 36}});
        c.put8(report + 98, keep(0, c.u8(candidate().base + 44)));
        c.put8(report + 99, keep(0, c.u8(candidate().base + 45)));
        const Word team = keep(5, c.u32(scout() + 36));
        c.put32(report + 88, keep(0, c.u32(team)));
        invoke<0x1030d6e0>(0x102f6e20);
        invoke<0x1030d6e0>(0x102f6e2c, {scout(), report + 60});
        if (present(fixture())) fixtureRecord(false);
        else c.put8(report + 100, keep(0, 0));
        if (flag(c.r(14))) {
            c.put8(report + 93, keep(0, 1));
            c.put8(report + 92, c.r(22));
        } else {
            if (dual(person(), scout())) {
                c.set({{3, 2}, {0, 0}});
                c.put8(report + 93, 2);
            } else c.put8(report + 93, keep(0, 0));
            c.put8(report + 92, 0);
        }
        return true;
    }

    Word article() const { return at(332); }
    Word field() const { return at(88); }
    void next() {
        const Word index = keep(4, c.u8(field()));
        c.set(3, article());
        c.put8(field(), keep(0, index + 1));
    }
    void number(Word back, Word value) {
        next();
        c.set(5, value);
        invoke<0x102cb4b0>(back);
    }
    void code(Word back, Word source) {
        next();
        c.set(5, c.i8(source));
        invoke<0x102cb4b0>(back);
    }
    void rating(Word back, Word source, bool shortValue = false) {
        const Word index = keep(4, c.u8(field()));
        c.set(3, article());
        c.set(5, shortValue ? c.i16(source) : c.u8(source));
        c.put8(field(), keep(0, index + 1));
        if (!shortValue) c.set(5, std::int8_t(c.r(5)));
        invoke<0x102cb4b0>(back);
    }
    void flags() {
        Word index = keep(4, c.u8(field()));
        c.set({{0, (0u - fixture()) | fixture()}, {3, article()}, {5, index + 1}});
        c.put8(field(), index + 1);
        c.set(5, fixture() != 0);
        invoke<0x102cb4b0>(0x102f7110);
        index = keep(4, c.u8(field()));
        const bool played = present(fixture());
        c.set({{3, article()}, {5, 0}});
        c.put8(field(), keep(0, index + 1));
        const bool first = played && !flag(c.u8(fixture() + 64));
        c.set({{0, first ? Word(-1) : 0u}, {5, first}});
        invoke<0x102cb4b0>(0x102f714c);
        index = keep(4, c.u8(field()));
        const Word request = keep(5, std::int8_t(mode()));
        c.set({{0, (0u - request) | request}, {3, article()}, {6, index + 1}});
        c.put8(field(), index + 1);
        c.set(5, request != 0);
        invoke<0x102cb4b0>(0x102f7170);
        if (flag(c.r(14))) {
            number(0x102f7190, 1);
            number(0x102f71a8, c.r(22));
        } else if (dual(person(), scout())) {
            number(0x102f7200, 2);
            number(0x102f7218, 0);
        } else {
            number(0x102f7234, 0);
            number(0x102f724c, 0);
        }
    }
    void news() {
        if (flag(c.r(25)) || flag(c.u8(list().special())) || !rated(5)) return;
        invoke<0x102bdf90>(0x102f6f4c, {article(), 0x138b, 0});
        c.set({{0, 0}, {3, player()}});
        c.put8(field(), 0);
        const Word age = keep(0, c.i16(person() + 92));
        c.set(21, std::int8_t(age));
        c.set(13, invoke<0x10117490>(0x102f6f64));
        invoke<0x1030d6e0>(0x102f6f74, {person(), at(180)});
        const Word team = keep(0, c.u32(employer()));
        c.set(17, present(team) ? c.u32(keep(3, team)) : Word(-1));
        if (present(fixture())) fixtureRecord(true);

        const auto a = list();
        code(0x102f6fe8, a.slot());
        invoke<0x1030e110>(0x102f6ff8, {a.identity(), article(), field()});
        number(0x102f7010, c.r(21));
        number(0x102f7028, std::int16_t(c.r(13)));
        invoke<0x1030e110>(0x102f7038, {at(180), article(), field()});
        number(0x102f7050, c.r(17));
        rating(0x102f706c, candidate().base + 44);
        rating(0x102f7088, candidate().base + 45);
        next();
        c.set(5, c.u32(a.nation()));
        invoke<0x102cb4b0>(0x102f70a0);
        code(0x102f70bc, a.region());
        next();
        c.set(5, c.u32(a.competition()));
        invoke<0x102cb4b0>(0x102f70d4);
        code(0x102f70f0, a.regional());
        flags();

        invoke<0x102fede0>(0x102f7260, {person(), scout(), at(92), at(90)});
        rating(0x102f7278, at(92), true);
        rating(0x102f7290, at(90), true);
        if (present(fixture())) invoke<0x1030dcd0>(0x102f72a8, {at(248), article(), field()});
        number(0x102f72c4, 0x420e9);
        const Word employerId = keep(4, c.u32(employer()));
        number(0x102f72e8, invoke<0x100d71a0>(0x102f72d0, {person(), employerId}));
        const Word id = keep(0, c.u32(a.scout()));
        c.set(4, article());
        const Word staff = load(3, -0x7be0);
        c.set(6, 0);
        const Word manager = load(7, -0x7bf0);
        const Word offset = keep(0, id * 112);
        const Word base = keep(5, c.u32(staff));
        invoke<0x102cbc10>(0x102f7310, {c.u32(manager), article(), base + offset});
    }
    void run() {
        if (!prepare()) return;
        rate();
        if (!passes() && !required()) return;
        if (!interested(person(), 0x102f620c) && !required()) return;
        describe();
        remember();
        publicity();
        registration();
        const bool request = flag(mode());
        c.set(22, std::int8_t(c.r(13)));
        if (request && present(output())) {
            if (!fill()) return;
        } else news();
        c.put8(list().base + 684, keep(0, 0));
    }
};

inline void recommend(State& s, Port* port) {
    Recommendation f(s, 0x102f5890, port);
    f.enter();
    f.run();
    f.leave();
}
} // namespace cm::aot::player_search
