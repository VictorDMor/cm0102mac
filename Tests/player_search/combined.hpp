namespace combined {
using namespace owner;
constexpr Word directory = fixture + 0xb000, candidate = staff, observer = staff + 112,
               contract = cells + 120, home = clubs + 1600, other = home + 296,
               extra = object + 0xa00;

enum class Scenario {
    noScout, noCountry, otherClub, nationality, empty, ownClub, noPlayer, high, known, noNation,
    foreign, national, secondClub, fallback, listed, available, duplicate, hidden, coach, noCoach,
    allocate, failure, noTeam, mergeOnly, noStaffBase, teamCountry, count
};
using enum Scenario;

struct Prepare {
    Scenario mode;
    void setup(Cpu& c) const {
        roster::prepare(c, mode == duplicate || mode == hidden || mode == known, mode == allocate || mode == failure ? 0 : 8);
        c.put32(object, 1);
        c.put8(object + 13, mode == coach || mode == noCoach ? 3 : 1);
        c.put32(toc - 0x7b1c, cells + 80);
        c.put32(toc - 0x7b7c, cells + 84);
        c.put32(toc - 0x7b78, cells + 88);
        c.put32(toc - 0x7be8, cells + 92);
        c.put32(toc - 0x7a64, cells + 96);
        c.put32(cells + 80, directory);
        c.put32(cells + 84, contract);
        c.put32(cells + 92, clubs);
        c.put32(cells + 96, home);
        c.put32(cells + 4, mode == empty || mode == mergeOnly ? 0 : 1);
        c.put32(contract + 4, mode == ownClub ? 0 : 1);
        c.put32(clubs + 44, mode == otherClub ? 0 : home);
        c.put32(roster::peer + 44, mode == fallback ? 0 : other);
        c.put8(home + 280, 4);
        c.put8(other + 280, mode == foreign ? 5 : 4);
        c.put32(observer + 36, mode == noCountry || mode == nationality || mode == noTeam ? 0 : clubs);
        c.put32(observer + 32, mode == otherClub ? roster::peer : 0);
        c.put32(observer + 12, mode == noCountry ? 0 : home);
        c.put32(candidate + 12, mode == noNation ? 0 : other);
        c.put32(candidate + 20, mode == noPlayer ? 0 : contract);
        c.put32(candidate + 28, mode == coach ? contract : 0);
        c.put32(candidate + 32, mode == secondClub || mode == fallback ? roster::peer : 0);
        c.put8(candidate + 96, mode == fallback ? 11 : 1);
        c.put8(results::table + 32, mode == duplicate ? 0 : 1);
        for (Word i = 0; i < 10; ++i) {
            const Word list = directory + 4 + i * 688;
            c.put8(list + 13, i == 0 ? 2 : i == 1 ? 3 : 1);
            c.put32(list + 0x1f4, extra);
            c.put32(list + 0x1fc, (i == 9 && mode != empty) ? 1 : 0);
        }
        c.put32(extra + 12, 4);
        if (mode == noScout) c.put32(cells, Word(-112));
        if (mode == noStaffBase) {
            c.s.memory.map(0, 0x1000);
            c.put32(cells, 0);
            c.put32(112 + 36, clubs);
            c.put32(20, contract);
            c.put32(28, contract);
        }
    }
    Word operator()(State& state, Word target, unsigned n) const {
        Cpu c(state);
        switch (target) {
        case 0x10082f20:
            if (c.lr() == 0x102edd64) return mode == mergeOnly || mode == ownClub ? contract : 0;
            return mode == ownClub || mode == teamCountry || mode == fallback ? contract : 0;
        case 0x100cdef0: return mode == high || mode == hidden || mode == duplicate || mode == allocate ||
                               mode == failure || mode == noStaffBase ? 4000 : 3999;
        case 0x10311a10: return mode == known;
        case 0x100d3150: return mode == listed;
        case 0x100d3230: return mode == available;
        case 0x102aee30: return mode == national;
        case 0x10775600: return mode == duplicate || mode == hidden ? results::table : 0;
        case 0x10700840: return mode == coach ? roster::note : 0;
        case 0x107751b0: return mode == failure ? 0 : results::table;
        case 0x1030f150: return directory;
        case 0x102ed440:
            require(c.r(4) == extra, "Last assignment slot");
            return 1;
        default: return roster::Services{}(state, target, n);
        }
    }
};

void check() {
    for (unsigned i = 0; i < unsigned(Scenario::count); ++i) {
        const Prepare prepare{Scenario(i)};
        auto s = input(0x102ed730);
        Cpu c(*s);
        prepare.setup(c);
        auto out = runCase(*s, combineAssignments, prepare);
        Cpu result(*out);
        require(result.r(3) == (prepare.mode != noScout && prepare.mode != noCountry), "Combined search");
        if (prepare.mode == duplicate || prepare.mode == hidden)
            require(result.u32(object + 0x1fc) == (prepare.mode == duplicate ? 1 : 2), "Hidden duplicate");
    }
    auto s = input(0x102ed730);
    Cpu c(*s);
    Prepare prepare{high};
    prepare.setup(c);
    suite.compare(*s, combineAssignments, {.reply = prepare, .change = replace(cells + 4, cells + 4, 0)});
    c.put32(cells, missing);
    suite.compare(*s, combineAssignments, {.reply = prepare, .fault = true});
}
} // namespace combined
