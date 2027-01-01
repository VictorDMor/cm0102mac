struct Prize {
    Word local = 5001, global = 1501, kind = 1;
    bool playerRecord = true, staffRecord = true, domestic = true, employer = true, recruitment = false;
    Word start = 0, standing = 1800;

    auto state() const {
        auto s = input(0x10435c50);
        Cpu c(*s);
        c.set({{3, record}, {4, employer ? club : 0}, {5, local}, {6, global}, {7, kind}});
        c.put32(record + 12, 1);
        c.put32(record + 20, playerRecord ? player : 0);
        c.put32(record + 28, staffRecord ? staff : 0);
        c.put32(club, 0);
        c.put32(club + 44, domestic ? 1 : 2);
        c.put32(toc - 0x79f0, board - 4);
        c.put32(board - 4, board);
        c.put32(board, clubs);
        c.put16(clubs + 6, standing);
        for (Word i : {0, 2, 4}) {
            c.put16(player + 8 + i, start);
            c.put16(staff + 40 + i, start);
        }
        c.put32(toc - 0x7b40, transfer - 4);
        c.put32(transfer - 4, transfer);
        c.put32(transfer + 0x988, recruitment ? shortlist : 0);
        c.put32(toc - 0x4a88, factors);
        c.put_f64(factors, 0.05);
        c.put_f64(factors + 8, 0.1);
        c.put_f64(factors + 16, 0.025);
        c.put_f64(factors + 24, 4503601774854144.);
        return s;
    }
};

void changes() {
    for (Word type : {0u, 1u, 0x100u, 0xffu})
        for (unsigned flags = 0; flags < 32; ++flags) {
            const Prize a{.kind = type, .playerRecord = bool(flags & 1), .staffRecord = bool(flags & 2),
                          .domestic = bool(flags & 4), .employer = bool(flags & 8), .recruitment = bool(flags & 16)};
            auto s = a.state();
            auto result = suite.compare(*s, owner::recognize, {.reply = service, .repeat_unobserved = true});
            Cpu c(*result);
            const Word active = std::uint8_t(type) ? (a.playerRecord ? player + 8 : 0) : (a.staffRecord ? staff + 40 : 0);
            if (active)
                require(c.i16(active) == (a.domestic && a.employer ? 5001 : 3250) &&
                            c.i16(active + 2) == 5001 && c.i16(active + 4) == 1501,
                        "Separate halves and first nationality");
            require(c.i16(clubs + 6) == (active == staff + 40 && a.employer ? 6500 : 1800),
                    "Only a staff prize with a club sets a board floor");
            if (a.recruitment && active == player + 8)
                suite.compare(*s, owner::recognize, {.reply = service, .stop_at = 1});
        }
    for (Word start : {0, 1800, 5499, 5500, 5501, 8000, 9000, 9001, 10000}) {
        auto s = Prize{.local = 0, .global = 0, .kind = 0, .start = 7000, .standing = start}.state();
        auto out = suite.compare(*s, owner::recognize, {.repeat_unobserved = true});
        require(Cpu(*out).u16(clubs + 6) == std::clamp(start + 1000, 6500u, 10000u) && Cpu(*out).i16(staff + 42) == 7000,
                "A board boost even with zero personal weights");
    }
    for (unsigned i = 0; i < 360; ++i) {
        Prize a;
        a.local = random();
        a.global = random();
        a.kind = i % 2;
        a.recruitment = i & 2;
        a.domestic = i & 4;
        a.start = random();
        a.standing = random();
        auto s = a.state();
        suite.compare(*s, owner::recognize, {.reply = service, .repeat_unobserved = true});
    }
    for (bool atHome : {false, true}) {
        auto s = Prize{.local = 4000, .global = 500, .domestic = atHome, .start = 7450}.state();
        auto out = suite.compare(*s, owner::recognize, {.repeat_unobserved = true});
        Cpu c(*out);
        require(c.i16(player + 8) == (atHome ? 7850 : 7562) && c.i16(player + 10) == 7850 &&
                    c.i16(player + 12) == 7475, "English team-of-the-week increment");
    }
}

void boundaries() {
    for (bool atHome : {false, true}) {
        auto s = Prize{.domestic = atHome, .recruitment = true, .start = 9900}.state();
        suite.compare(*s, owner::recognize, {.reply = service, .change = replace(record + 20, record + 20, staff)});
        for (Word field : {0, 8, 16}) {
            if (atHome && field == 16) continue;
            auto trap = Prize{.local = 5001, .global = field ? 2000u : 1001u, .domestic = atHome}.state();
            Cpu c(*trap);
            c.put_f64(factors, 0.0625);
            if (field) c.put_f64(factors, 0.05);
            trap->wr<1>(1308, 1);
            suite.compare(*trap, owner::recognize, {.trap = Trap::inexact});
            trap->wr<1>(1308, 0);
            trap->wr<1>(1304, 1);
            c.put_f64(factors + field, 1e12);
            suite.compare(*trap, owner::recognize, {.trap = Trap::invalid});
        }
        Cpu(*s).put32(transfer - 4, 0);
        suite.compare(*s, owner::recognize, {.fault = true, .repeat_unobserved = true});
    }
    auto s = Prize{.kind = 0, .start = 7000}.state();
    Cpu c(*s);
    c.put16(clubs + 76 + 6, 8000);
    auto result = suite.compare(*s, owner::recognize, {.on_write = replace(clubs + 6, club, 1)});
    require(Cpu(*result).i16(clubs + 6) == 2800 && Cpu(*result).i16(clubs + 76 + 6) == 8000, "Live club index");
    c.put32(board, missing);
    suite.compare(*s, owner::recognize, {.fault = true, .repeat_unobserved = true});
}
