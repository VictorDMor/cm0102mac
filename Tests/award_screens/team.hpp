struct TeamPage : Cells {
    Word count = 3, page = 0;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x1076bb20: return 0x1234;
        case 0x10110c80: return 0;
        case 0x1073ef70: return c.r(4) ? page : award;
        case 0x1044b650:
            c.put16(records, count);
            c.put32(records + 8, count);
            return count ? records : 0;
        case 0x103cbb30:
            require(c.f(1) == 4.0 && c.r(3) == 480 && c.r(5) == 780, "Pitch layout");
            for (Word j = 0; j < 4; ++j) c.put32(c.r(7 + j), 20 * (j + 1));
            return 0;
        case 0x10738e30: {
            const Word cursor = c.u32(records + 12);
            const Word visits = c.u32(marked + 64);
            require(visits == c.r(21), "Team history visits");
            c.put32(marked + 64, visits + 1);
            if (cursor) c.put32(records + 12, cursor - 1);
            return cursor ? firstSeason : 0;
        }
        case 0x10738ff0:
            require(c.u32(records + 12), "Current team");
            return firstSeason;
        case 0x10738c20: return 0;
        case 0x10716eb0: case 0x10715e00: case 0x1044bce0: return 0;
        case 0x107198c0: return c.r(4) == 530 ? footer : grid;
        case 0x10744390: case 0x10744430: return 1;
        case 0x107444e0: case 0x107445a0: {
            const bool enabled = target == 0x107444e0;
            if (c.r(4) == footer) {
                require(c.r(5) <= 1, "Team page buttons");
                c.put32(marked + 4 * c.r(5), enabled ? c.u32(c.sp() + 0x40) : Word(-1));
            } else {
                require(c.r(6) < 18 && c.r(5) < 4, "Team list item");
                if (!c.r(5)) c.put32(marked + 32, c.u32(marked + 32) + 1);
            }
            return i;
        }
        case 0x100cb590: return 0;
        case 0x100cbde0: return c.r(3) == person + 112 ? 0 : 1;
        case 0x10111240: return 100 + c.r(4);
        case 0x10111630: return c.r(4) * 2;
        case 0x103ce330:
            c.put32(c.r(8), 600);
            c.put32(c.r(9), 300);
            return 0;
        case 0x100c7a50: c.put16(c.r(5), 40); c.put16(c.r(6), 101); return 0;
        case 0x10719740:
            require(c.r(3) == display && c.r(5) == 587 && c.r(6) == 282 && c.r(7) == 613 && c.r(8) == 308,
                    "Shirt position");
            c.put32(marked + 36, c.u32(marked + 36) + 1);
            return 0;
        default: return Cells::operator()(s, target, i);
        }
    }
};

void teams() {
    auto s = table(0x10001500);
    Cpu c(*s);
    c.put32(toc - 0x5a1c, pool + 40);
    c.put32(pool + 40, 0x40800000);
    c.put8(award + 0x298, 7);
    for (Word i = 0; i < 18; ++i) {
        const Word member = firstSeason + i * 28;
        c.put32(member, i == 5 ? Word(-1) : i % 7);
        c.put32(member + 4, 92 + i);
        c.put32(member + 8, 500 + i);
        c.put32(member + 12, Word(-1));
        c.put32(member + 16, i % 3 == 0 ? Word(-1) : i % 2);
        c.put8(member + 20, i % 2 ? i + 10 : 0);
    }
    const auto fn = owner::teamHistory;
    TeamPage reply;
    reply.count = 0;
    auto empty = check(*s, fn, reply);
    require(Cpu(*empty).u32(marked + 4) == 19, "Empty team message");
    reply.height = 0;
    suite.compare(*s, fn, {.reply = reply, .zero_divisor = true});
    reply.count = 1;
    suite.compare(*s, fn, {.reply = reply, .zero_divisor = true});
    reply.height = 18;
    for (bool annual : {true, false}) {
        for (Word n : {1, 3}) for (Word page : {0, 1, 2, 3}) {
            c.put8(award + 40, page % 2);
            c.put16(firstSeason + 560, annual ? Word(-1) : 7);
            c.put16(firstSeason + 562, 2002);
            c.put16(firstSeason + 568, page ? 14 : 7);
            c.put16(firstSeason + 570, page == 2 ? 2003 : 2002);
            reply.count = n;
            reply.page = page;
            auto result = check(*s, fn, reply);
            Cpu out(*result);
            Word current = page >= n ? 0 : page;
            require(out.u32(marked + 32) == 18 && out.u32(marked + 36) == 10 &&
                    out.u32(marked + 64) == current && out.u32(top) == 210, "Roster, pitch and cursor");
            require(out.u32(marked) == (n == 1 ? 0 : current + 1 < n ? 4 : Word(-1)) &&
                    out.u32(marked + 4) == (n == 1 ? 0 : current ? 5 : Word(-1)), "Team navigation");
        }
    }
    c.put8(toc - 0x3b06, 1);
    reply.count = 128;
    for (Word page : {127, 128}) {
        reply.page = page;
        auto out = check(*s, fn, reply);
        require(Cpu(*out).u32(marked + 64) == (page == 127 ? 127 : 0), "Last page or reset");
    }
    // At 129 records index 128 becomes legal. The signed byte test
    // never exits. Interrupt before visit 301, even with an empty cursor.
    reply.count = 129;
    auto stopped = suite.compare(*s, fn, {.reply = reply, .stop_at = 306});
    Cpu paused(*stopped);
    require(paused.r(21) == 300 && !paused.u32(records + 12) && paused.u32(marked + 64) == 300 &&
            stopped->pc == 0x10738e30, "Wrapped history page");
    reply.page = 0;
    suite.compare(*s, fn, {.reply = reply, .change = replace(firstSeason, firstSeason, 2)});
    c.set(3, missing);
    suite.compare(*s, fn, {.reply = reply, .fault = true});
}
