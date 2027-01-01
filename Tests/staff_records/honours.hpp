constexpr Word transferOffice = fixture + 0x13000, shortlist = fixture + 0x13b00;
constexpr Word reviewed = active + 40, notified = active + 44;

auto honourInput(bool annual) {
    auto s = eventInput(annual ? 0x10384950 : 0x103854f0);
    Cpu c(*s);
    c.set({{7, annual ? 0x120007d1u : 0x1000cu}, {8, annual ? 0xffffu : 0x20007d1u}, {9, 0x1101}});
    c.put32(toc - 0x7b40, active + 16);
    c.put32(active + 16, transferOffice);
    c.put32(transferOffice + 0x988, shortlist);
    c.put32(shortlist + 16, 3);
    c.put32(person + 20, profile);
    c.put8(person + 101, 16);
    c.put8(person + 103, 11);
    c.put16(season(1) + 164, 8);
    dates(c, contract + 40, 71, 1999);
    c.put32(contract + 64, 301);
    c.put_f64(RandomPool::factors + 16, 2.5);
    c.put16(RandomPool::base + 2, 6);
    return s;
}

struct Prize {
    unsigned noContract = 0, otherKind = 0;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x103883d0:
            require(c.r(3) == object && c.r(4) == person && c.r(5) == 1, "Manager prize");
            return c.u8(person + 107) == 5 ? 0 : season(1);
        case 0x10082f20:
            require(c.r(3) == contract && c.r(4) == person, "Primary contract");
            if (i == noContract) return 0;
            c.put8(contract + 56, i == otherKind ? 20 : 0x86);
            return contract;
        case 0x10082f90:
            require(c.r(3) == contract && c.r(4) == person &&
                        c.r(5) == (noContract == 4 || otherKind == 4 ? 0 : team(1)), "Current employer");
            return i == noContract ? 0 : contract;
        case 0x10718130:
            require(c.r(3) == today && c.r(4) == c.u32(contract + 40) && c.r(5) == c.u32(contract + 44),
                    "Age of player contract");
            return c.u32(contract + 64);
        case 0x1036d240:
            require(c.r(3) == shortlist && c.r(4) == (noContract == 7 || otherKind == 7 ? 0 : team(1)) &&
                        c.r(5) == person && !c.r(6) && !c.r(7), "Club link");
            return c.u8(shortlist) == 1 ? 0u : shortlist;
        case 0x10080d30:
            require(c.r(3) == contract && c.r(4) == person && !c.r(5) && !c.r(6) && c.r(7) == Word(-1) &&
                        c.r(10) == 1 && c.f(1) == 2.5, "Prepare new offer");
            c.put32(reviewed, 1);
            return 0;
        case 0x1077b770:
            require(c.u32(RandomPool::cursor) == RandomPool::base, "Post-award refill");
            return 0x120006;
        case 0x100ed220:
            require(c.r(3) == person && c.r(4) == team(0) && c.r(5) == team(1), "Post-award news");
            c.put32(notified, 1);
            return 1;
        default: return eventService(s, target, i);
        }
    }
};

void honourChecks() {
    for (bool annual : {false, true}) {
        auto fn = annual ? owner::annualHonour : owner::monthlyHonour;
        auto run = [&](auto& s, Prize p = {}) {
            return suite.compare(*s, fn, {.reply = p, .repeat_unobserved = true});
        };
        auto stops = [&](auto& s, unsigned count) {
            for (unsigned n = 1; n <= count; ++n) suite.compare(*s, fn, {.reply = Prize{}, .stop_at = n});
        };
        auto s = honourInput(annual);
        Cpu c(*s);
        auto award = run(s);
        Cpu o(*award);
        Word data = logged(o, 0, person, annual ? 52 : 51, 0);
        require(o.u32(data) == 1 && o.u32(data + 4) == (annual ? 2001 : 12) &&
                o.i32(data + 8) == (annual ? -1 : 2001) && (!annual || o.u32(data + 12) == 1) &&
                o.u32(reviewed) && o.u32(notified), "History, offer and news");
        for (unsigned i : {3, 4, 7}) {
            run(s, {.noContract = i});
            run(s, {.otherKind = i});
        }
        run(s, {.noContract = 5});
        c.put32(contract + 64, 300);
        require(!Cpu(*run(s)).u32(reviewed), "Contract age must exceed 300 days");
        c.put32(contract + 64, 301);
        c.put32(shortlist + 16, 4);
        require(!Cpu(*run(s)).u32(reviewed), "Wrong staff link");
        c.put8(shortlist, 1);
        run(s);
        c.put8(shortlist, 0);
        c.put32(shortlist + 16, 3);
        c.put32(active + 16, 0);
        run(s);
        c.put32(active + 16, transferOffice);
        c.put16(RandomPool::base + 2, 5);
        require(!Cpu(*run(s)).u32(notified), "News draw must exceed five");
        c.put32(RandomPool::end, RandomPool::base);
        c.put16(RandomPool::base, 0);
        run(s);
        stops(s, 11);
        suite.compare(*s, fn, {.reply = Prize{}, .change = replace(person + 103, RandomPool::end, RandomPool::base + 4)});
        if (annual) {
            c.set(9, 3);
            auto third = run(s);
            require(Cpu(*third).u32(reviewed) && !Cpu(*third).u32(notified), "Third place still reviews the contract");
            c.set(9, 1);
        }
        c.put8(person + 103, 10);
        run(s);
        c.put8(person + 101, 15);
        run(s);
        c.put32(contract + 80, 1);
        run(s);
        c.put32(person + 20, 0);
        c.set(5, 0);
        run(s);
        for (Word at : {96, 98}) for (Word job : {5, 12}) {
            c.put8(person + at, job);
            require(Cpu(*run(s)).u16(season(1) + 164) == 9, "Both manager jobs count");
            c.put8(person + at, 0);
        }
        c.put8(person + 98, 5);
        c.put8(person + 107, 5);
        run(s);
        stops(s, 3);
        c.set(4, 0);
        require(!Cpu(*run(s)).u8(running), "No recipient");
        stops(s, 4);
        c.set({{4, person}, {6, 0}});
        require(!Cpu(*run(s)).u8(running), "No award");
        c.set(6, missing);
        suite.compare(*s, fn, {.reply = Prize{}, .fault = true, .repeat_unobserved = true});
    }
}
