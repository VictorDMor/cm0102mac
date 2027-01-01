namespace watching {
using namespace owner;
using observations::match;
using observations::stats;
using observations::player;
constexpr Word queue = fixture + 0x6000, game = queue + 128, ground = game + 128, town = ground + 128;
constexpr Word visits = cells + 164, reports = cells + 168, saved = cells + 172;
void prepare(Cpu& c) {
    recommendations::prepareReport(c);
    c.set({{4, match}, {5, stats}, {6, queue}});
    c.put32(match, 15);
    c.put32(match + 12, 0);
    c.put32(match + 16, 1);
    c.put32(match + 24, ground);
    c.put32(match + 28, clubs);
    c.put32(match + 32, roster::peer);
    c.put32(ground + 16, town);
    c.put32(town + 24, gathering::foreign);
    c.put32(game + 32, clubs);
    c.put32(game + 36, roster::peer);
    c.put32(object + 412, 15);
    c.put32(object + 424, 0x009207d1);
    c.put32(object + 432, 0x009207d1);
    c.put16(stats + 78, 90);
    c.put32(gathering::who, 1);
    for (bool away : {true, false}) for (Word index = 0; index < 20; ++index) {
        const Word at = player(index, away);
        c.put32(at, -1);
        for (Word event : {48, 50, 52}) c.put8(at + event, -1);
        c.put8(at + 53, 8);
    }
    c.put32(player(0), 1);
}

struct Match {
    Word identity = 1, region = 1, n = 1, item = game, wanted = 1, watch = 1;
    Word contract = gathering::contract, visibility = gathering::manager, known = 0, status = 0;
    bool mark = false, withdraw = false, nested = false, clearStaff = false;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x10717890:
            if (clearStaff) c.put32(cells, 0);
            return gathering::Scout{}(s, target, i);
        case 0x100cbde0: return identity;
        case 0x102fe530: c.put32(saved, c.r(3)); return 0;
        case 0x102f7330: return region;
        case 0x103124d0: c.put16(c.r(5), n); c.put32(c.r(5) + 4, item); return 0;
        case 0x10738e00: {
            const Word next = c.u32(c.r(3) + 12);
            c.put32(c.r(3) + 12, 0);
            return next;
        }
        case 0x10082f20: return contract;
        case 0x106fdb00: return visibility;
        case 0x10311a10:
            if (c.r(6)) return wanted;
            if (mark) c.put8(stats + 76, 1);
            if (withdraw) c.put8(player(11) + 50, -1);
            return watch;
        case 0x100cdef0: return known;
        case 0x102f5890: {
            c.put32(visits, c.u32(visits) + 1);
            c.put32(visits + 12, c.r(6));
            c.put32(visits + 16, c.r(7));
            if (nested) {
                auto sub = clone(s);
                sub->pc = target;
                Cpu(*sub).set_lr(return_sentinel);
                auto out = suite.compare(*sub, recommend, {.reply = recommendations::Report{}});
                const Word record = c.r(5);
                s.memory.copy_in(record, out->memory.copy_out(record, 104));
                require(c.u8(record + 102) == 1 && c.u8(record + 100), "Requested match report");
            } else c.put8(c.r(5) + 102, status);
            return 0;
        }
        case 0x10738d10:
            require(c.r(3) == queue && c.r(5) == 104, "Match report size");
            c.put32(reports, c.u32(reports) + 1);
            return 1;
        default: return gathering::Scout{}(s, target, i);
        }
    }
};

void gates() {
    for (unsigned i = 0; i < 29; ++i) {
        auto s = input(0x102f5080);
        Cpu c(*s);
        prepare(c);
        Match reply;
        if (i >= 7 && i <= 10) {
            c.put32(object + 404, i - 7);
            c.put32(object + 372, i == 10 ? 0 : gathering::role);
        }
        if (i >= 16 && i <= 27) c.put32(object + 412, -1);
        switch (i) {
        case 0: c.set(4, 0); break;
        case 1: c.set(5, 0); break;
        case 2: c.put8(object + 13, 3); break;
        case 3: c.put32(object + 388, -1); break;
        case 4: reply.identity = 0; break;
        case 5: c.put8(stats + 76, 1); break;
        case 6: c.put32(match + 24, 0); break;
        case 7: c.put32(ground + 16, 0); break;
        case 8: c.put32(town + 24, 0); break;
        case 11: c.put32(object + 424, 0x000107d2); break;
        case 12: c.put32(object + 424, 0x009307d1); break;
        case 13: c.put32(object + 424, 0x00ff07d0); break;
        case 14: c.put32(object + 432, 0x00ff07d0); break;
        case 15: c.put32(object + 432, 0x000107d2); break;
        case 16: c.put32(object + 432, 0x00ff07d1); break;
        case 17: reply.region = 0; break;
        case 18: reply.n = 0; break;
        case 19: reply.item = 0; break;
        case 20: c.put32(game + 36, clubs); break;
        case 21: c.put32(game + 36, 0); break;
        case 22: c.put32(game + 36, 0); c.put32(game + 32, roster::peer); break;
        case 23: c.put32(game + 36, 0); c.put32(game + 32, 0); break;
        case 24: reply.wanted = 0; break;
        case 25: c.put32(player(0), -1); c.put32(player(19, true), 1); break;
        case 26: reply.nested = true; break;
        case 27: reply.watch = 0; reply.known = 4000; break;
        case 28: c.put32(object + 412, 16); reply.watch = 0; reply.known = 3999; break;
        }
        auto out = runCase(*s, watchMatch, reply);
        Cpu result(*out);
        const bool ok = (i >= 6 && i <= 10) || (i >= 13 && i <= 15) ||
                        (i >= 20 && i <= 22) || i >= 25;
        require(result.r(3) == ok && result.u8(assignment::running) == (i > 1), "Watch gate " + std::to_string(i));
        require(result.u32(saved) == (i == 7 || i == 8 ? gathering::role : 0), "Update club history");
    }
}
void appearances() {
    for (unsigned i = 0; i < 11; ++i) {
        auto s = input(0x102f5080);
        Cpu c(*s);
        prepare(c);
        Match reply;
        switch (i) {
        case 0: c.put32(gathering::who, 2); break;
        case 1: reply.contract = 0; break;
        case 2: c.put32(gathering::contract + 4, 0); break;
        case 3: c.put32(gathering::who + 20, 0); break;
        case 4: c.put8(cells + 116, 1); break;
        case 5: c.put8(cells + 116, 1); reply.visibility = 0; break;
        case 6: reply.watch = 0; break;
        case 7: reply.mark = true; break;
        case 8: c.put8(player(0) + 48, 77); break;
        case 9: c.put32(player(0), 0); s->memory.map(0, 64); reply.clearStaff = true; break;
        case 10: c.put32(player(0), -1); c.put32(player(11), 1); c.put8(player(11) + 50, 47);
                 reply.withdraw = true; break;
        }
        auto out = runCase(*s, watchMatch, reply);
        const bool watched = i == 1 || (i >= 4 && i <= 8);
        require(Cpu(*out).u32(visits) == watched, "Appearance eligibility " + std::to_string(i));
    }
    for (Word mode : {0, 1, 2}) for (bool sub : {true, false}) for (Word minutes : {14, 15, 30})
        for (Word rating : {7, 8}) for (bool accepted : {false, true}) {
            auto s = input(0x102f5080);
            Cpu c(*s);
            prepare(c);
            Match reply{.watch = mode == 1, .status = accepted ? 1u : Word(-1)};
            c.put32(player(0), -1);
            const Word row = player(sub ? 11 : 10, sub);
            c.put32(row, 1);
            c.put8(row + 53, rating);
            const Word start = sub ? 60 : 0;
            if (sub) c.put8(row + 50, start);
            if (minutes != 30 || !sub) c.put8(row + (rating == 7 ? 48 : 52), start + minutes);
            if (mode) c.put32(object + 412, -1);
            if (mode == 1 && sub && minutes == 30) reply.mark = true;
            auto out = runCase(*s, watchMatch, reply);
            Cpu result(*out);
            const bool visited = minutes >= 15 && (mode != 2 || rating >= 8);
            require(result.u32(visits) == visited && result.u32(reports) == (visited && accepted),
                    "Report threshold and status");
            if (visited) require(result.u32(visits + 12) == minutes * (rating * 40 - 260) / 2 &&
                                 result.u32(visits + 16) == mode, "Minutes and rating adjustment");
        }
}

void check() {
    gates();
    appearances();
    auto s = input(0x102f5080);
    Cpu c(*s);
    prepare(c);
    suite.compare(*s, watchMatch, {.reply = Match{}, .change = replace(object + 13, object + 388, -1)});
    c.set(4, missing);
    suite.compare(*s, watchMatch, {.reply = Match{}, .fault = true});
}
} // namespace watching
