namespace player_text {
using namespace news_text;
constexpr Word base = stack - 0x1200, other = nations + 888;
void prepare(Cpu& c, Word full, Word current, Word future, Word club, Word match = 0) {
    setup(c, full);
    c.put32(toc - 0x7b4c, cells + 144);
    c.put32(cells + 144, message);
    c.put32(staff + 224 + 16, other);
    c.put32(other + 104, 25);
    c.put8(clubs + 578, 0xff);
    c.put8(clubs + 584 + 578, 0x81);
    c.put16(clubs + 584 + 492, 3500);
    int at = 160;
    for (int cell : {-0x7a10, -0x757c, -0x7a1c, -0x7578}) {
        c.put32(toc + cell, cells + at);
        c.put32(cells + at, at);
        at += 4;
    }
    put(c, 5, {0xff, 0x8101});
    put(c, 11, {club, current, future, 1, ~0u, ~0u, 0, match, 0, 0, 0, 0, 7, 8});
    put(c, match ? 30 : 25, {0x420e9, 52000});
}

struct Replies {
    ReplySet common;
    Word subject = 2, playerValid = 1, role = 0x80, details = 1;
    Word home = 3, away = 1, stage = 1, round = 3, equal = 1, replay = 1;
    Word operator()(State& s, Word target, unsigned index) const {
        Cpu c(s);
        switch (target) {
        case 0x1030e2a0:
            if (c.r(5) == base + 140) return ReplySet{.record = subject}(s, target, index);
            break;
        case 0x100cbde0: if (c.r(7) == base + 156) return playerValid; break;
        case 0x1030dee0: {
            c.put8(c.r(4), c.u8(c.r(4)) + 5);
            const Word game = c.r(5);
            c.put32(game, 0xff0107d1);
            c.put32(game + 8, 2);
            c.put16(game + 12, stage);
            c.put16(game + 14, round);
            c.put32(game + 20, 0);
            c.put32(game + 24, 1);
            c.put8(game + 28, home);
            c.put8(game + 29, away);
            c.put32(game + 32, 123);
            return 3;
        }
        case 0x100d6300: return role;
        case 0x100d6af0: return 0x81;
        case 0x102ff590: c.put8(c.r(7), details); return 1;
        case 0x104769d0: c.put8(c.r(7), 1); return 1;
        case 0x1077dc90: return equal ? 0 : 1;
        case 0x10476ec0: return 0x82;
        case 0x1029eb20: return replay;
        case 0x1077b720: c.put32(c.r(3), c.r(4)); return 1;
        }
        return common(s, target, index);
    }
};

void headings() {
    for (Word arg : {3, 5}) {
        auto s = input(0x102f9580);
        Cpu c(*s);
        prepare(c, 1, 1, 2, 0);
        c.set(arg, 0);
        auto out = runCase(*s, formatPlayer, Replies{});
        require(!Cpu(*out).r(3) && !Cpu(*out).u8(assignment::running), "Missing report argument");
    }
    for (Word where = 0; where < 6; ++where) for (Word i = 0; i < 6; ++i) {
        auto s = input(0x102f9580);
        Cpu c(*s);
        prepare(c, 0, 3, 4, 1);
        put(c, 14, {where ? ~0u : 1, where == 1 ? 3u : 255u, where == 2 ? 2u : ~0u, where == 3,
                    0, 0, where == 4});
        Replies services;
        switch (i) {
        case 1: services.common.record = -1; break;
        case 2: services.common.author = 0; break;
        case 3: c.put32(object + 388, -1); break;
        case 4: services.common.stored = 0; break;
        case 5: c.put32(object + 388, 3); break;
        }
        auto out = runCase(*s, formatPlayer, services);
        require(Cpu(*out).u32(links) == (where < 3 && !i), "Headline assignment link");
    }
}

void assessments() {
    for (Word score = 0; score <= 5; ++score) for (Word potential = 0; potential <= 5; ++potential) {
        for (Word club : {1u, ~0u}) {
            auto s = input(0x102f9580);
            Cpu c(*s);
            prepare(c, 1, score, potential, club);
            put(c, 21, {1, 0, score, potential});
            Replies service;
            service.details = potential & 1;
            auto out = runCase(*s, formatPlayer, service);
            require(Cpu(*out).u32(links) == (club == 1 ? 5 : 4), "Report links");
        }
    }
}

void status() {
    for (Word i = 0; i < 12; ++i) {
        auto s = input(0x102f9580);
        Cpu c(*s);
        prepare(c, 1, 5, 4, 0);
        Replies reply;
        if (i <= 4) {
            put(c, 21, {2});
            c.put32(other + 104, 160 + i * 4);
        }
        switch (i) {
        case 5: put(c, 21, {1, 1}); break;
        case 6: put(c, 21, {255}); break;
        case 7: reply.common.record = -1; break;
        case 8: reply.common.author = 0; break;
        case 9: reply.subject = -1; break;
        case 10: reply.playerValid = 0; break;
        case 11: put(c, 25, {0x420e8}); break;
        }
        runCase(*s, formatPlayer, reply);
    }
}

void matches() {
    // Each assessment has win, draw and loss text, with and without
    // competition detail. Exercise both shortcuts to the top grades.
    constexpr std::pair<Word, Word> grades[] = {
        {5, 0}, {4, 5}, {4, 0}, {3, 5}, {0, 5}, {0, 4}, {3, 0},
        {2, 0}, {1, 3}, {0, 2}, {1, 2}, {0, 0}
    };
    for (auto [now, future] : grades) {
        for (Word result = 0; result < 3; ++result) for (Word type = 0; type < 5; ++type) {
            auto s = input(0x102f9580);
            Cpu c(*s);
            prepare(c, 1, now, future, 1, 1);
            Replies reply;
            reply.home = result;
            reply.away = 1;
            reply.stage = type == 1 || type == 2;
            reply.round = type == 3;
            reply.equal = type != 2;
            reply.replay = type % 2;
            put(c, 19, {type == 4});
            auto out = runCase(*s, formatPlayer, reply);
            const Word expected = 6 + (type != 0) + reply.replay;
            require(Cpu(*out).u32(links) == expected, "Player, scout, clubs, competition and match");
        }
    }
}

void check() {
    matches();
    headings();
    assessments();
    status();
    auto s = input(0x102f9580);
    Cpu c(*s);
    prepare(c, 1, 4, 5, 1);
    runCase(*s, formatPlayer, Replies{});
    prepare(c, 1, 5, 5, 1, 1);
    runCase(*s, formatPlayer, Replies{});
    runCase(*s, formatPlayer, Replies{.stage = 0, .round = 0});
    prepare(c, 0, 4, 5, 1);
    runCase(*s, formatPlayer, Replies{});
    suite.compare(*s, formatPlayer, {.reply = Replies{}, .change = replace(cells + 24, object + 388, 0)});
    c.put32(cells + 88, missing);
    suite.compare(*s, formatPlayer, {.reply = Replies{}, .fault = true});
}
} // namespace player_text
