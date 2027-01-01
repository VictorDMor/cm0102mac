namespace recommendations {
using namespace owner;
using namespace gathering;
constexpr Word report = fixture + 0x2400, cash = report + 160, teams = cash + 64, other = role + 600;

void prepareReport(Cpu& c, Word mode = 1, Word limit = 512) {
    prepare(c, limit);
    c.set_f(31, -18.75);
    c.set({{4, who}, {5, report}, {6, 0}, {7, mode}, {8, 0}, {9, teams}, {10, 0}});
    c.put32(toc - 0x797c, cells + 116);
    c.put32(toc - 0x7978, cells + 120);
    c.put32(toc - 0x7aa8, cells + 124);
    c.put32(toc - 0x7ab8, cells + 128);
    c.put32(toc - 0x7b94, cells + 132);
    c.put32(toc - 0x7bf0, cells + 136);
    c.put32(cells + 120, manager);
    c.put32(cells + 124, 15);
    c.put32(cells + 128, manager);
    c.put32(cells + 132, manager);
    c.put32(cells + 136, manager);
    c.put8(object + 684, 1);
    c.put16(player + 10, 9000);
    c.put32(game, 15);
    c.put32(teams, 0);
    c.put32(teams + 4, 1);
    c.put32(clubs, 9);
    c.put32(who + 16, 0);
    c.put64(cash, 12000);
    c.put8(stack - 0x2b0 + 330, 0xa6);
}
struct Report {
    Scout ratings;
    Word fog = 0, seen = game, duplicate = 0, budget = 0, ruledOut = 0, qualified = 1, type = 1;
    Word status = 0, permission = 1, free = 0, fee = 1000;
    double interest = 1, funds = 600, reserve = 0;
    bool lostClub = false;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x106fdb00: return fog;
        case 0x1048ad10: return seen;
        case 0x10775600: return duplicate;
        case 0x10103510: return budget;
        case 0x100c7d00: return ruledOut;
        case 0x1014c2e0: return qualified;
        case 0x10369080:
            c.set_f(1, c.lr() == 0x102f620c ? ratings.interested : interest);
            return 0;
        case 0x100f5770: return type;
        case 0x1036fbf0: return free;
        case 0x10089a40: case 0x10085860: return fee;
        case 0x10773c80: c.set_f(1, c.lr() == 0x102f6cb0 ? funds : reserve); return 0;
        case 0x103ecef0:
            if (lostClub) c.put32(staff + 36, 0);
            return status;
        case 0x103ed520: return permission;
        case 0x10117490: return 0xffff9e78;
        case 0x102fede0: c.put16(c.r(5), -123); c.put16(c.r(6), 789); return 0;
        case 0x102cb4b0: c.put32(report + 256 + c.r(4) * 4, c.r(5)); return 0;
        case 0x1030e110: case 0x1030dcd0: c.put8(c.r(5), c.u8(c.r(5)) + 3); return 0;
        case 0x102cbc10: c.put32(cells + 140, c.r(5)); return 0;
        case 0x10698bb0: c.put32(cells + 144, c.r(6) + 1); return 0;
        default: return ratings(s, target, i);
        }
    }
};

void missingIdentity() {
    for (bool stale : {true, false}) {
        auto s = input(0x102f5890);
        Cpu c(*s);
        prepareReport(c);
        Report reply;
        if (stale) reply.ratings.present = 0;
        else c.put32(object + 388, -1);
        auto fault = suite.compare(*s, recommend, {.reply = reply, .fault = true});
        require(!Cpu(*fault).r(28) && Cpu(*fault).u8(assignment::running), "Missing scout before club check");
        // Only the controlled fixture maps the null page. It lets us
        // compare the following no-club diagnostic as a normal return.
        s->memory.map(0, 40);
        auto returned = runCase(*s, recommend, reply);
        require(!Cpu(*returned).u8(assignment::running), "Null club diagnostic");
    }
}

void ratings() {
    for (Word five : {24, 29, 34, 42, 50, 51, 66, 76}) for (Word two : {14, 16, 21, 24, 25, 31}) {
        auto s = input(0x102f5890);
        Cpu c(*s);
        prepareReport(c, 1, two == 25 ? 0 : 512);
        qualities(c, five, two);
        c.set(6, -200);
        runCase(*s, recommend, Report{});
    }
    for (Word age : {19, 20, 24, 25, 35}) for (Word value : {5249, 5250, 6999, 7000}) {
        auto s = input(0x102f5890);
        Cpu c(*s);
        prepareReport(c, 2);
        c.put16(who + 92, age);
        runCase(*s, recommend, Report{.ratings = {.current = value}});
    }
    for (Word value : {0, 2500, 2501, 5000, 5001, 7500, 7501, 10000, 10001, 12501, 12751, 14750, 14751}) {
        auto s = input(0x102f5890);
        Cpu c(*s);
        prepareReport(c);
        auto out = runCase(*s, recommend, Report{.ratings = {.current = value, .potential = value}});
        require(Cpu(*out).u8(report + 102) == 1, "Explicit request bypass");
        if (value > 7000) {
            const Word expected = value > 14750 ? 5 : value > 12750 ? 4 : value > 7500 ? 3 : 2;
            require(Cpu(*out).u8(report + 98) == expected, "Individual star cutoff");
        }
    }
}

void media() {
    for (unsigned i = 0; i < 19; ++i) {
        auto s = input(0x102f5890);
        Cpu c(*s);
        prepareReport(c, 1, i == 1 ? 0 : 512);
        Report reply{.budget = cash};
        switch (i) {
        case 0: reply.ruledOut = 1; break;
        case 1: break;
        case 2: c.put16(player + 10, 11100); break;
        case 3: c.put16(player + 10, 12000); c.put16(draw::base + 10, 1); break;
        case 4: c.put16(player + 10, 4999); c.put32(who + 36, 0); break;
        case 5: c.put16(player + 10, 5000); reply.qualified = 0; break;
        case 6: c.put16(player + 10, 5000); reply.interest = 0.39; break;
        case 7: reply.ratings.job = 0; break;
        case 8: c.put8(contract + 56, 20); break;
        case 9: reply.type = -1; break;
        case 10: c.put64(cash, 0); break;
        case 11: reply.free = 1; break;
        case 12: reply.qualified = 0; break;
        case 13: reply.funds = 599; reply.reserve = 600; break;
        case 14: reply.funds = 599; reply.reserve = 599; break;
        case 15: reply.type = 0; c.put64(cash, 1); break;
        case 16: c.put16(draw::base + 14, 60000); c.put16(draw::base + 16, 39999); break;
        case 17: c.put8(contract + 56, 0xfe); break;
        case 18: c.put16(player + 10, -300); break;
        }
        auto out = runCase(*s, recommend, reply);
        Cpu result(*out);
        const bool expected = i != 0 && (i <= 2 || i >= 7) && i != 14;
        require(bool(result.u32(cells + 144)) == expected, "Media eligibility " + std::to_string(i));
        if (i == 16) require(result.i32(stack - 0x2b0 + 208) == -25537, "Signed price noise");
    }
}

void selection() {
    for (unsigned i = 0; i < 23; ++i) {
        auto s = input(0x102f5890);
        Cpu c(*s);
        prepareReport(c);
        Report reply;
        if (i >= 7 && i <= 11) c.put32(object + 400, -1);
        if (i >= 12 && i <= 15) {
            c.put32(object + 508, 1);
            c.put8(results::table + 44, i == 12 ? 5 : 0);
            c.put8(results::table + 45, i == 13 ? 5 : 0);
            c.put8(results::table + 46, 0x5f);
            c.put8(results::table + 32, 2);
            if (i != 15) reply.duplicate = results::table;
        }
        switch (i) {
        case 0: c.put32(staff + 36, 0); break;
        case 1: c.put32(who + 20, 0); break;
        case 2: reply.ratings.benchmark = 1; c.put8(cells + 116, 1); break;
        case 3: reply.ratings.benchmark = 90000; c.put8(cells + 116, 1); reply.fog = manager; break;
        case 4: reply.ratings.current = 2000; reply.ratings.note = roster::note; break;
        case 5: reply.ratings.interested = 0.39; break;
        case 6: c.set(7, 2); reply.ratings.interested = 0.39; break;
        case 7: c.put32(object + 412, 0); break;
        case 8: c.put8(object + 416, 1); break;
        case 9: c.put8(object + 408, 0); break;
        case 10: c.put32(object + 504, 0); c.put32(object + 412, 0); break;
        case 11: break;
        case 16: c.put32(object + 504, 0); reply.ratings.allocation = 0; break;
        case 17: c.set(7, 2); reply.ratings.current = 2500; reply.ratings.potential = 2500; break;
        case 18: c.set(7, 2); break;
        case 19: reply.lostClub = true; break;
        case 20: c.set(7, 2); reply.ratings.current = 7500; break;
        case 21: c.set(7, 2); reply.ratings.current = 7500; reply.ratings.potential = 7500; break;
        case 22: c.set(7, 0x101); break;
        }
        auto out = runCase(*s, recommend, reply);
        Cpu result(*out);
        if (i >= 12 && i <= 14) {
            require(result.u32(object + 508) == 1 && result.u8(results::table + 46) == 0x5f &&
                    result.u8(results::table + 32) == 2 && result.u8(results::table + 44) == 5, "Updated result");
        }
        if (i == 11) require(!result.u32(object + 508), "No stored destination");
        const bool early = i <= 1 || i == 6 || i == 17 || i == 19 || i == 21;
        require(result.u8(object + 684) == early && result.f(31) == -18.75, "Report completion " + std::to_string(i));
    }
}

void delivery() {
    for (bool news : {true, false}) for (unsigned i = 0; i < 17; ++i) {
        auto s = input(0x102f5890);
        Cpu c(*s);
        prepareReport(c, news ? 0 : 1);
        Report reply;
        if (i <= 4) {
            c.set(8, game);
            c.set(10, i & 1);
            if (i == 1) c.put8(game + 64, 1);
            if (i == 2) c.put32(game, 16);
            if (i == 3) reply.seen = 0;
        }
        if (i == 4 || i == 5) {
            reply.status = 1;
            reply.permission = i - 4;
        }
        if (i >= 6 && i <= 9) {
            c.put32(who + 16, other);
            c.put8(foreign + 285, i == 6 ? 2 : 0);
            c.put8(other + 285, i == 7 ? 1 : 2);
            c.put8(home + 280, i == 8 ? 2 : 14);
        }
        if (i == 10) reply.ratings.job = 0;
        if (i == 11 && news) c.set({{5, 0}, {7, 1}});
        if (i == 12) c.put8(object + 417, 1);
        if (i == 13) {
            c.put32(object + 508, 1);
            c.put8(results::table + 44, 5);
            reply.duplicate = results::table;
        }
        if (i == 14 || i == 15) reply.ratings.current = 8000;
        if (i == 15 || i == 16) reply.ratings.potential = 8000;
        auto out = runCase(*s, recommend, reply);
        Cpu result(*out);
        if (news) {
            const bool sent = i != 12 && i != 13 && i != 15;
            require((result.u32(cells + 140) == staff) == sent, "Scouting news " + std::to_string(i));
        } else {
            const Word status = i == 4 || i == 5 ? 1 : i == 9 ? 2 : 0;
            require(result.u8(report + 93) == status && result.u8(report + 92) == (i == 5) &&
                    result.u8(report + 100) == (i <= 4), "Report flags " + std::to_string(i));
        }
    }
}

void check() {
    auto s = input(0x102f5890);
    Cpu c(*s);
    prepareReport(c);
    auto out = runCase(*s, recommend, Report{});
    require(Cpu(*out).u8(report + 102) == 1, "Requested scouting report");
    suite.compare(*s, recommend, {.reply = Report{}, .change = replace(player + 60, player + 46, 15, 1)});
    missingIdentity();
    media();
    ratings();
    selection();
    delivery();
}
} // namespace recommendations
