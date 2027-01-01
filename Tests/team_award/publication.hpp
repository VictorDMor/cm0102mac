constexpr Word league = fixture + 0xb000, records = fixture + 0xc000, queue = fixture + 0xd000,
               list = fixture + 0xe000, news = fixture + 0xf000;

auto publication(Word entry) {
    auto s = input(entry);
    Cpu c(*s);
    for (auto [offset, index, value] : std::array<std::array<Word, 3>, 5>{{
             {0x7bb4, 0, manager}, {0x7b48, 1, records}, {0x7be8, 2, club}, {0x7be0, 3, staff}, {0x7bf0, 4, queue}}}) {
        c.put32(toc - offset, slot + index * 4);
        c.put32(slot + index * 4, value);
    }
    c.put32(award + 8, league);
    c.put32(award + 16, 5);
    c.put32(award + 20, 7);
    c.put16(award + 24, -500);
    c.put16(award + 26, 300);
    c.put8(award + 28, 1);
    c.put8(award + 40, 2);
    c.put16(award + 0x286, 1999);
    c.put16(award + 0x28e, 2001);
    c.put32(award + 668, 584);
    c.put32(award + 672, 1752);
    for (Word i = 0; i < 20; ++i) {
        c.put32(place(i), Word(-1));
        c.put32(place(i) + 16, Word(-1));
        c.put32(place(i) + 20, 0xdfabcdefu);
    }
    return s;
}

void histories() {
    for (Word prior : {0u, list}) for (Word allocation : {0u, list}) for (Word count : {0, 13, 14, 15, 255}) {
        auto s = publication(0x1044b650);
        Cpu(*s).put8(award + 660, count);
        const Reply service = [=](State& state, Word target, unsigned n) -> Word {
            Cpu c(state);
            if (n == 1) {
                require(target == 0x104371a0 && c.r(3) == manager && c.r(4) == 584 && c.r(5) == 1752,
                        "Read persisted selection range");
                return prior;
            }
            if (target == 0x10773520) {
                require(!prior && c.r(3) == 16, "New list");
                return allocation;
            }
            if (target == 0x10738c00) {
                require(allocation && c.r(3) == allocation, "Initialize list");
                return allocation;
            }
            require(target == 0x10738d10 && c.r(3) == (prior ? prior : allocation) && c.r(4) == rows && c.r(5) == 580,
                    "Append full team, even if list allocation returned null");
            c.put32(news, 1);
            return 1;
        };
        auto result = suite.compare(*s, owner::readHistory, {.reply = service, .repeat_unobserved = true});
        Cpu c(*result);
        const bool complete = count == 14 || count == 15;
        require(c.r(3) == (prior || !complete ? prior : allocation) && c.u32(news) == complete,
                "Pending selection is visible only when complete");
        if (!prior && allocation && count == 14)
            for (unsigned stop = 1; stop <= 4; ++stop)
                suite.compare(*s, owner::readHistory, {.reply = service, .stop_at = stop});
    }
}

const Reply registerService = [](State& s, Word target, unsigned n) -> Word {
    Cpu c(s);
    if (n == 1) {
        require(target == 0x10437160 && c.r(3) == manager && c.r(4) == rows &&
                    c.r(5) == award + 668 && c.r(6) == award + 672, "Append before individual rewards");
    } else if (target == 0x10435c50) {
        require(c.r(3) && c.r(5) == Word(-500) && c.r(6) == 300 && c.r(7) == 1, "Apply adjustments");
    } else if (target == 0x103853d0) {
        require(c.r(3) == records && c.r(6) == league && c.r(7) == 1999 && c.r(8) == 2, "Record for starting year");
        const auto count = c.u32(news);
        c.put32(news + 4 + 4 * count, c.r(5));
        c.put32(news, count + 1);
    } else require(target == 0x1044b6f0 && c.r(3) == award, "Publish before clearing");
    return 0;
};

void registrations() {
    for (Word base : {0u, staff}) {
        auto s = publication(0x1044b4b0);
        Cpu c(*s);
        c.put32(slot + 12, base);
        for (Word index : {0, 3, 10, 11}) {
            c.put32(place(index), index);
            c.put32(place(index) + 16, index == 10 ? Word(-1) : index);
        }
        auto result = suite.compare(*s, owner::registerTeam, {.reply = registerService, .repeat_unobserved = true});
        Cpu live(*result);
        require(live.u32(news) == 3 && !live.u32(news + 4) && live.u32(news + 8) == club + 3 * 584 &&
                    !live.u32(news + 12), "Club zero lost in individual record, substitute excluded");
        for (Word i = 0; i < 20; ++i)
            require(live.u32(place(i)) == Word(-1) && live.u32(place(i) + 20) == 0xdfabcdef &&
                        live.f32(place(i) + 24) == -1.75, "Clear after publication");
        if (base)
            for (unsigned stop = 1; stop <= 8; ++stop)
                suite.compare(*s, owner::registerTeam, {.reply = registerService, .stop_at = stop});
    }
}

const Reply send = [](State& s, Word target, unsigned) -> Word {
    Cpu c(s);
    const auto item = c.sp() + 60;
    switch (target) {
    case 0x102bdf90:
        require(c.r(3) == item && c.r(4) == 27 && c.r(5) == 0, "Team story");
        break;
    case 0x1014c2e0:
        require(!c.r(4) && c.r(5) == 1 && !c.r(6) && !c.r(7), "Human club check");
        return c.r(3) == club + 2 * 584 ? 0x100 : 0x101;
    case 0x102cb4b0:
        require(c.r(3) == item && c.r(4) < 18, "Team news fields");
        c.put32(item + 8 + 4 * c.r(4), c.r(5));
        break;
    default: {
        require(target == 0x102cc140 && c.r(3) == queue && c.r(4) == item && c.r(5) == club + c.u32(item + 28) * 584,
                "Deliver team news");
        const auto at = news + 4 + 80 * c.u32(news);
        for (Word i = 0; i < 18; ++i) c.put32(at + i * 4, c.u32(item + 8 + i * 4));
        c.put32(news, c.u32(news) + 1);
    }
    }
    return 0;
};

void stories() {
    for (Word n : {0, 1, 2, 3, 4, 10}) {
        auto s = publication(0x1044b6f0);
        Cpu c(*s);
        for (Word i = 0; i < n; ++i) {
            c.put32(place(i) + 16, 0);
            for (Word j : {0, 4, 8, 12}) c.put32(place(i) + j, 10 + i * 4 + j / 4);
        }
        c.put32(place(10) + 16, 2);
        c.put32(place(11) + 16, 1);
        c.put32(place(11), 91);
        auto result = suite.compare(*s, owner::publish, {.reply = send, .repeat_unobserved = true});
        Cpu live(*result);
        require(live.u32(news) == (n ? 2u : 1u) && live.u32(place(10) + 16) == 2 &&
                    live.u32(place(11) + 16) == Word(-1), "One story per human club");
        if (n) {
            require(live.u32(news + 20) == n && !live.u32(news + 24), "Total representatives");
            if (n <= 3)
                for (Word i = 0; i < 4 * n; ++i) require(live.u32(news + 28 + 4 * i) == 10 + i, "Player fields");
            else require(live.u32(news + 28) == 0, "No names set for a club with four or more");
        }
        const auto reserve = news + 4 + (n ? 80 : 0);
        require(live.u32(reserve + 16) == 1 && live.u32(reserve + 20) == 1 && live.u32(reserve + 24) == 91,
                "A substitute alone gets a story");
        if (n == 3)
            for (unsigned stop = 1; stop <= 21; ++stop)
                suite.compare(*s, owner::publish, {.reply = send, .stop_at = stop});
    }
}
