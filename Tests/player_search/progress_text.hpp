namespace progress_text {
using namespace news_text;
struct Replies {
    ReplySet common;
    Word chosen = 2, player = 1;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        if (target == 0x102ffd00) {
            require(c.r(4) == clubs && c.r(5) == clubs + 584, "Opponent and employer");
            c.put8(c.u32(c.sp() + 56), chosen);
            c.put32(c.r(10), 4);
            c.put32(c.r(10) + 4, 5);
            return 1;
        }
        if (target == 0x100cbde0 && !c.r(7)) return player;
        return common(s, target, i);
    }
};

void prepare(Cpu& c, Word full, Word place, Word total = 2, Word done = 1, Word n = 2) {
    setup(c, full);
    c.put32(cells + 4, 5);
    put(c, 5, {total, done, place == 0 ? 1u : ~0u, place == 1 ? 3u : 255u, place == 2 ? 2u : ~0u,
               place == 3, place == 4, 1, n});
    if (place != 4) return;
    for (Word i = 0; i < n; ++i) put(c, 14 + 7 * i, {300, 4 + i, 10, 20, 30, 0x100, 175});
    put(c, 14 + n * 7, {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0, 4000, 5, ~0u});
}

void invalidated() {
    for (Word full : {0, 1}) for (Word place = 0; place < 5; ++place) {
        for (Word i = 0; i < 5; ++i) {
            auto s = input(0x102f80f0);
            Cpu c(*s);
            prepare(c, full, place, 0, 0, 0);
            Replies replies;
            switch (i) {
            case 0: replies.common.record = -1; break;
            case 1: replies.common.author = 0; break;
            case 2: c.put32(object + 388, -1); break;
            case 3: replies.common.stored = 0; break;
            case 4: c.put32(object + 388, 0); break;
            }
            auto out = runCase(*s, formatProgress, replies);
            require(Cpu(*out).u32(last) != 0x7e4, "No destination link after scout change");
        }
    }
}

void highlights() {
    for (Word i = 0; i < 6; ++i) {
        auto s = input(0x102f80f0);
        Cpu c(*s);
        prepare(c, 1, 4, 1, 1, 1);
        Replies replies;
        switch (i) {
        case 0: c.put32(parameters + 60, -1); break;
        case 1: c.put32(parameters + 60, 6); break;
        case 2: replies.player = 0; break;
        case 3: replies.chosen = 0; break;
        case 4: replies.chosen = 0xff; break;
        case 5: c.put32(parameters + 60, 5); break;
        }
        auto out = runCase(*s, formatProgress, replies);
        Cpu after(*out);
        require(after.u8(assignment::running) == (i > 1), "Reported player ID range");
        require(after.u32(links) == (i == 5 ? 3 : 2), "Reported player links");
    }
}

void check() {
    invalidated();
    highlights();
    auto s = input(0x102f80f0);
    Cpu c(*s);
    for (Word arg : {3, 5}) {
        prepare(c, 1, 1);
        c.set(arg, 0);
        runCase(*s, formatProgress, Replies{});
    }
    for (Word full : {0, 0xff}) for (Word place = 0; place <= 5; ++place) {
        for (Word total : {0, 1, 2}) for (Word done : {0, 1}) {
            prepare(c, full, place, total, done);
            auto out = runCase(*s, formatProgress, Replies{});
            Cpu after(*out);
            require(after.r(3) == (place != 5), "Progress news destination");
            if (full && place == 4) require(after.u32(links) == 4, "Two players, scout and assignment");
        }
    }
    prepare(c, 1, 1);
    suite.compare(*s, formatProgress, {.reply = Replies{}, .change = replace(cells + 24, object + 388, 0)});
    prepare(c, 1, 4);
    c.put32(cells + 20, missing);
    suite.compare(*s, formatProgress, {.reply = Replies{}, .fault = true});
}
} // namespace progress_text
