namespace daily {
using namespace owner;
using namespace gathering;
constexpr Word highlights = fixture + 0x6400, factors = fixture + 0x6300, slots = fixture + 0x6100;
constexpr Word news = cells + 152, teamRead = cells + 156, stories = cells + 160, finalCount = cells + 164;

void setup(Cpu& c, Word count, Word stage, Word end = 512) {
    recommendations::prepareReport(c, 1, end);
    c.put32(toc - 0x7ba0, cells + 176);
    c.put32(toc - 0x7b3c, cells + 180);
    c.put32(toc - 0x7984, cells + 184);
    c.put32(toc - 0x508c, factors);
    c.put32(toc - 0x5090, 0x108b8de4);
    c.put32(cells + 176, manager);
    c.put32(cells + 180, manager);
    c.put32(cells + 184, slots);
    c.put32(object + 420, -1);
    c.put32(object + 432, 0x009207d1);
    c.put8(object + 440, stage);
    c.put32(object + 508, count);
    c.put_f32(factors, 1.5f);
    c.put_f32(factors + 4, 1.0f);
    c.put_f64(constants + 112, 3.0);
    c.put_f64(constants + 120, 0.2);
    c.put_f64(constants + 128, 0.8);
    c.put_f64(constants + 136, 0.5);
    c.put_f64(constants + 144, 0.0);
    c.put_f64(constants + 152, 100.0);
    c.put_f64(constants + 160, 0.2);
    c.put_f64(manager + 16, 2.5);
    c.put_f64(manager + 24, 5.0);
    c.put16(player + 4, 123);
    c.put8(contract + 68, 25);
    c.put32(cells + 4, count + 1);
    c.put32(stack - 0x5d0 + 0x554, 0x1badc0de);
    for (Word i = 0; i < count; ++i) {
        const Word row = results::table + i * 48;
        c.put32(row, 1000 + i);
        const Word person = who + i * 112;
        c.put32(row + 12, 1 + i);
        c.put32(person, 1 + i);
        c.put32(person + 12, foreign);
        c.put32(person + 20, player);
        c.put32(person + 36, roster::peer);
        c.put16(person + 92, 19);
        c.put8(row + 32, 0x81);
        c.put32(row + 36, 15000);
        c.put32(row + 40, 17000);
        c.put8(row + 44, 4);
        c.put8(row + 45, 4);
    }
}

struct ReplySet {
    Scout service;
    Word fog = 0, status = 0, allowed = 1, first = 0, second = 0;
    Word allocation = highlights, days = 65, injury = 0, value = 50;
    double games = 3.0, goals = 1.5;
    Word expiredAt = 0;
    bool separateClubs = false;
    Word operator()(State& s, Word target, unsigned index) const {
        Cpu c(s);
        switch (target) {
        case 0x10082f20:
            if (c.lr() == expiredAt) return 0;
            if (separateClubs && c.r(4) != who) return contract + 80;
            return service.job;
        case 0x106fdb00: return fog;
        case 0x103ecef0:
            if (c.lr() == 0x102f4214 || c.lr() == 0x102f4334) {
                c.put32(teamRead, c.r(5));
                return c.lr() == 0x102f4214 ? first : second;
            }
            return status;
        case 0x103ed520: return allowed;
        case 0x10775130: return allocation;
        case 0x10768300:
            if (c.lr() == 0x102f4934) c.put32(cells + 168, c.r(4));
            return 0;
        case 0x10303560: c.set_f(1, c.r(6) == 1 ? games : goals); return 1;
        case 0x10303090: return value;
        case 0x10718130: return days;
        case 0x10187680: return injury;
        case 0x102bdf90:
            c.put32(news, c.r(4));
            if (c.r(4) == 0x138b) c.put32(stories, c.u32(stories) + 1);
            return 0;
        case 0x102cb4b0:
            if (c.lr() == 0x102f4958) c.put32(finalCount, c.r(5));
            if (c.lr() == 0x102f498c) c.put32(cells + 172, c.r(5));
            return 0;
        default: return service(s, target, index);
        }
    }
};

void gates() {
    for (unsigned i = 0; i < 19; ++i) {
        auto s = input(0x102f2ea0);
        Cpu c(*s);
        setup(c, i == 11 ? 32 : i == 12 ? 0 : 1, 1, i == 13 ? 0 : 512);
        ReplySet reply;
        if (i >= 4 && i <= 8) c.put32(object + 400, -1);
        switch (i) {
        case 0: c.put8(object + 13, 1); break;
        case 1: c.put32(object + 388, -1); break;
        case 2: reply.service.present = 0; break;
        case 3: c.put16(object + 432, 147); break;
        case 4: break;
        case 5: c.put8(object + 408, 2); break;
        case 6: c.put32(object + 412, 1); break;
        case 7: c.put8(object + 416, 1); break;
        case 8: c.put8(object + 417, 1); break;
        case 9: c.put16(object + 434, 2002); break;
        case 10: c.put8(object + 440, 0); break;
        case 11: case 12: case 13: break;
        case 14: c.put8(object + 440, 4); break;
        case 15: c.put8(object + 440, 8); break;
        case 16: c.put8(object + 417, 1); c.put32(object + 420, 1); break;
        case 17: c.put32(staff + 36, 0); c.put8(object + 440, 8); c.put32(object + 420, 1); break;
        case 18: c.put32(who + 20, 0); break;
        }
        auto out = runCase(*s, updateSearch, reply);
        Cpu after(*out);
        require(after.r(3) == (i != 0 && i != 1 && i != 2 && i != 4), "Assignment activation");
        if (i == 3 || i == 9) require(after.u8(object + 440) == 1, "Premature update");
        if (i == 10) require(after.u32(news) == 0x1389, "Initial announcement");
        if (i == 14 || i == 15) require(after.u32(news) == 0x138a, "Progress report");
    }
}

void selection() {
    for (unsigned i = 0; i < 23; ++i) {
        auto s = input(0x102f2ea0);
        Cpu c(*s);
        setup(c, i == 22 ? 2 : 1, 1);
        ReplySet reply;
        if (i >= 8 && i <= 14) {
            c.put8(object + 416, 1);
            c.put32(who + 36, 0);
        }
        if (i >= 15 && i <= 16) {
            c.put32(roster::peer + 44, home);
            c.put32(object + 400, 2);
        }
        switch (i) {
        case 0: case 1: c.put8(cells + 116, 1); reply.fog = i ? manager : 0; break;
        case 2: c.put32(roster::peer + 44, 0); break;
        case 3: c.put32(who + 36, 0); c.put32(who + 12, 0); reply.status = 1; break;
        case 4: c.put32(object + 400, 2); break;
        case 5: c.put8(object + 408, 1); break;
        case 6: c.put8(object + 408, 2); c.put32(who + 36, 0); c.put32(who + 12, 0); reply.status = 1; break;
        case 7: c.put32(staff + 36, 0); break;
        case 8: c.put16(who + 92, 20); break;
        case 9: c.put32(who + 12, 0); break;
        case 10: c.put8(home + 280, 2); break;
        case 11: c.put32(results::table + 40, 40000); break;
        case 12: c.put32(results::table + 40, 40001); break;
        case 13: c.put32(who + 36, roster::peer); c.put32(results::table + 40, 40001); break;
        case 14: c.put16(who + 92, 256); c.put8(home + 280, 2); break;
        case 15: case 16: reply.service.known = 3999 + i - 15; break;
        case 17: reply.service.job = 0; break;
        case 18: c.put32(contract + 4, 0); break;
        case 19: reply.service.regen = 1; break;
        case 20: c.put8(results::table + 32, 0x80); break;
        case 21: c.put32(object + 508, -1); break;
        case 22: c.put32(who + 20, 0); break;
        }
        auto out = runCase(*s, updateSearch, reply);
        if (i == 22) require(Cpu(*out).u32(results::table + 12) == 2 &&
                             Cpu(*out).u32(object + 508) == 1, "Recheck last row after swap");
    }
}

void visits() {
    for (unsigned i = 0; i < 16; ++i) {
        auto s = input(0x102f2ea0);
        Cpu c(*s);
        setup(c, 3, 1);
        ReplySet reply;
        if (i == 1 || i == 2) {
            reply.separateClubs = true;
            c.put32(contract + 84, 2);
            for (Word j = 1; j < 3; ++j) c.put32(who + 112 * j + 36, clubs + 1168);
            c.put32(clubs + 1168 + 44, foreign);
        }
        if (i == 2 || i == 3) c.put8(results::table + 32, 0x80);
        c.put16(draw::base + 6, 1);
        for (Word j = 0; j < 3; ++j) {
            const Word person = who + 112 * j;
            const Word row = results::table + 48 * j;
            switch (i) {
            case 4: reply.status = 1; break;
            case 5: case 6:
                reply.status = 1;
                reply.allowed = 0;
                c.put8(row + 44, i == 5 ? 5 : 2);
                break;
            case 7: c.put8(row + 44, 3); c.put8(row + 45, 3); break;
            case 8: c.put8(row + 45, 5); break;
            case 9: c.put8(row + 44, 3); break;
            case 10: c.put8(foreign + 285, 2); break;
            case 11:
                c.put32(person + 16, recommendations::other);
                c.put8(recommendations::other + 285, 2);
                c.put8(home + 280, 14);
                break;
            case 12: reply.expiredAt = 0x102f3be8; break;
            case 13: case 14:
                c.put32(person + 16, recommendations::other);
                c.put8(recommendations::other + 285, i == 13 ? 0 : 2);
                break;
            case 15: c.put8(object + 417, 1); break;
            }
        }
        auto out = runCase(*s, updateSearch, reply);
        Cpu after(*out);
        const Word expected = i == 1 ? 1 : i == 2 || i == 3 ? 2 : i == 7 || i == 15 ? 0 : 3;
        require(after.u32(stories) == expected, "Visit grouping and publication " + std::to_string(i));
        require(after.u32(draw::cursor) == draw::base + (i == 2 || i == 3 ? 8 : i == 15 ? 4 : 6), "Retry a visited row");
    }
    auto s = input(0x102f2ea0);
    Cpu c(*s);
    setup(c, 2, 1);
    runCase(*s, updateSearch, ReplySet{.expiredAt = 0x102f3b9c});
    runCase(*s, updateSearch, ReplySet{.status = 1, .allowed = 0});
}

void draws() {
    // A service may change the list size between the pending count and
    // selection. Only the selected row must be backed for this fixture.
    for (int count : {0, -3, 65536, -65536, 65537}) {
        auto s = input(0x102f2ea0);
        Cpu c(*s);
        setup(c, 1, 1);
        const Word pos = count < -65535 || count == 65537 ? count - 1 : 0;
        const Word row = results::table + pos * 48;
        if (pos) {
            s->memory.map(row, 48);
            c.put32(row + 12, 1);
            c.put8(row + 32, 0x81);
            c.put8(row + 44, 4);
        }
        const Reply resize = [count](State& s, Word target, unsigned index) -> Word {
            Cpu c(s);
            if (target == 0x10768300 && c.lr() == 0x102f342c) c.put32(object + 508, count);
            if (target == 0x102ec510) {
                require(c.i32(object + 508) == count, "Late change before large draw");
                c.put32(object + 508, 1);
                return count == 65537 ? 700000 : 3;
            }
            return ReplySet{.service = {.job = 0}}(s, target, index);
        };
        auto out = runCase(*s, updateSearch, resize);
        require(Cpu(*out).u8(row + 32) == 0x80, "Selected result");
    }
    auto s = input(0x102f2ea0);
    Cpu c(*s);
    setup(c, 1, 1);
    suite.compare(*s, updateSearch, {.reply = ReplySet{}, .change = replace(draw::end, stack - 0x78, 0),
                                     .zero_divisor = true});
}

void opposition() {
    for (unsigned i = 0; i < 15; ++i) {
        auto s = input(0x102f2ea0);
        Cpu c(*s);
        setup(c, i == 1 || i == 2 ? 2 : 1, 8);
        c.put32(object + 420, 1);
        ReplySet reply;
        switch (i) {
        case 0: c.put8(results::table + 32, 0x80); break;
        case 1: c.put8(results::table + 44, 2); break;
        case 2: c.put8(results::table + 92, 2); break;
        case 3: c.put8(results::table + 44, 3); break;
        case 4: c.put16(player + 10, 6750); c.put8(results::table + 44, 3); break;
        case 5: c.put16(player + 10, 6751); c.put8(results::table + 44, 3); break;
        case 6: reply.first = 1; break;
        case 7: reply.second = 1; c.put32(highlights, 0xabcd1234); break;
        case 8: reply.allocation = 0; break;
        case 9: c.put8(contract + 68, 24); break;
        case 10: reply.expiredAt = 0x102f4360; break;
        case 11: c.put16(player + 10, 5750); break;
        case 12: c.put16(player + 10, 5749); break;
        case 13: c.put32(object + 420, 0); break;
        case 14: c.put32(object + 420, 0); reply.service.job = 0; break;
        }
        auto out = runCase(*s, updateSearch, reply);
        Cpu after(*out);
        if (i == 0) require(after.u32(teamRead) == 0x1badc0de, "Stack residue without a visit");
        if (i == 3 || i == 5) require(after.u32(finalCount) == 1, "Three-star exception");
        if (i == 4 || i == 6) require(!after.u32(finalCount), "Omitted opponent");
        if (i == 7) require(!after.u8(assignment::running) && after.u32(cells + 168) == 1 &&
                            after.u32(cells + 172) == 0xabcd1234, "Original sort uses the first count");
        if (i == 8) require(!after.r(3) && !after.u8(assignment::running), "No highlight storage");
        if (i == 9) require(!after.u32(highlights), "Reduced ranking");
        if (i >= 13) require(after.u32(teamRead) == (i == 13 ? roster::peer : 0), "Last visited team");
    }
}

void lateChanges() {
    auto s = input(0x102f2ea0);
    Cpu c(*s);
    setup(c, 1, 8);
    c.put32(object + 420, 1);
    c.put8(results::table + 32, 0x80);

    // No draw has initialized the team. Use the production transfer
    // check to exercise the dereference in both runs.
    const Reply approval = [](State& s, Word target, unsigned index) -> Word {
        Cpu c(s);
        if (target != 0x103ecef0) return ReplySet{}(s, target, index);
        require(c.lr() == 0x102f4214 && c.r(5) == 0x1badc0de, "Uninitialized approval argument");
        return cm::aot::transfer_manager::requires_regional_transfer_approval(c, c.r(3), c.r(4), c.r(5), c.r(6));
    };
    auto fault = suite.compare(*s, updateSearch, {.reply = approval, .fault = true});
    require(Cpu(*fault).r(31) == who, "Reached transfer check");
    for (bool person : {false, true}) for (bool writing : {false, true}) {
        const Reply remove = [=](State& s, Word target, unsigned index) {
            Cpu c(s);
            if (c.lr() == (writing ? 0x102f4244 : 0x102f342c)) {
                if (person) c.put32(cells, -112);
                else c.put32(who + 20, 0);
            }
            return ReplySet{}(s, target, index);
        };
        auto out = runCase(*s, updateSearch, remove);
        require(Cpu(*out).u32(finalCount) == writing, "Count after a late change");
    }
    suite.compare(*s, updateSearch, {.reply = ReplySet{}, .change = replace(player + 4, who + 20, 0)});
}

void features() {
    for (unsigned i = 0; i < 9; ++i) {
        auto s = input(0x102f2ea0);
        Cpu c(*s);
        setup(c, 1, 8);
        c.put32(object + 420, 1);
        ReplySet reply;
        if (i != 8) c.put8(player + 21, 20);
        auto set = [&](std::initializer_list<Word> fields) {
            for (Word field : fields) c.put8(player + field, 20);
        };
        switch (i) {
        case 0:
            set({25, 15, 46, 43, 61, 68, 28, 62, 54, 33, 47, 67});
            c.put16(who + 92, 35);
            reply.days = 64;
            reply.injury = 2;
            reply.value = 80;
            reply.games = 5;
            reply.goals = 5;
            break;
        case 1:
            set({20, 24, 17, 46, 43, 68});
            c.put8(player + 61, 15);
            c.put16(who + 92, 22);
            c.put_f64(manager + 24, 0);
            reply.value = 0;
            reply.goals = 0;
            break;
        case 2: set({19, 23, 46, 68, 28}); reply.games = 1; break;
        case 3: set({17}); c.put8(player + 54, 5); c.put8(player + 61, 14); break;
        case 4: set({18}); break;
        case 5: c.put8(player + 46, 6); c.put8(player + 33, 10); break;
        case 6: reply.games = 2; reply.goals = 0.6; break;
        case 7: reply.games = 10.3; reply.goals = 8.24; break;
        case 8: set({18, 17, 23}); break;
        }
        auto out = runCase(*s, updateSearch, reply);
        if (i == 0) {
            const Word bits = Cpu(*out).u32(highlights + 20);
            require((bits & 0x97090f) == 0x970907, "Roles, form, fitness and experience");
        }
    }
}

void check() {
    features();
    lateChanges();
    opposition();
    draws();
    visits();
    selection();
    gates();
    auto s = input(0x102f2ea0);
    Cpu c(*s);
    setup(c, 3, 1);
    auto out = runCase(*s, updateSearch, ReplySet{});
    require(Cpu(*out).u32(stories) == 3, "Single visit observes all teammates");
    c.put8(object + 440, 8);
    c.put32(object + 420, 1);
    runCase(*s, updateSearch, ReplySet{});
    suite.compare(*s, updateSearch, {.reply = ReplySet{}, .change = replace(object + 13, object + 388, -1)});
    c.set(3, missing);
    suite.compare(*s, updateSearch, {.reply = ReplySet{}, .fault = true});
}
} // namespace daily
