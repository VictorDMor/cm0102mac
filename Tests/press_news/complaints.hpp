struct Complaints {
    Word enabled = 1, role = 1, links = 3;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x102cdbf0:
            require(c.r(3) == receiver && c.r(4) == club, "Club subscription");
            return enabled;
        case 0x100d3040:
            require(c.r(3) == person && !c.r(4), "Primary contract status");
            return role;
        case 0x100cbde0: return (links >> (c.r(3) == person ? 0 : 1)) & 1;
        case 0x1077b770: return RandomPool::refill(s, target, 1);
        default: return News{}(s, target, n);
        }
    }
};

void complaintChecks() {
    using Pool = RandomPool;
    for (Word root : {0x100eaf30, 0x100eb270, 0x100eb5e0}) {
        const bool training = root == 0x100eb270, settled = root == 0x100eb5e0;
        auto fn = training ? owner::training : settled ? owner::settled : owner::role;
        auto s = input(root);
        Cpu c(*s);
        c.set(4, settled ? manager : club);
        c.put32(manager + 20, profile);
        Pool::reset(c);
        for (Word flag : {0, 1, 2, 256, 255}) {
            for (Word team : {Word(0), club}) {
                c.put32(person + 36, team);
                auto sent = suite.compare(*s, fn, {.reply = Complaints{flag, flag}, .repeat_unobserved = true});
                Cpu out(*sent);
                const bool ok = team ? (flag & 255) != 0 : !training;
                require(out.u32(fields) == (ok ? (training ? 3021 : settled ? 3018 : 3016) : 0),
                        "Subscription and free agents");
                if (ok) {
                    require(out.u32(fields + 192) == team && out.u32(item(0)) == 1, "Current employer");
                    if (settled) require(out.u32(item(4)) == 2 && out.u32(item(7)) == 202, "Other player");
                    else if (!training) require(out.u32(item(5)) == bool(flag & 255), "Contract status byte");
                } else if (training) require(out.u32(Pool::cursor) == Pool::base, "No story, no draw");
            }
        }
        if (training) {
            for (Word value : {0u, 1u, 2u, 3u, 0x80000000u, ~0u}) {
                Pool::reset(c, value, 2);
                c.put16(Pool::base + 2, 0);
                auto sent = suite.compare(*s, fn, {.reply = Complaints{}});
                require(Cpu(*sent).u32(item(5)) == Word(std::int32_t(value) % 3), "One draw for wording");
            }
            Pool::reset(c, 1, 0);
            suite.compare(*s, fn, {.reply = Complaints{}});
        }
        interrupted(*s, fn, training ? 10 : settled ? 11 : 10, Complaints{});
        if (!training && !settled) suite.compare(*s, fn, {.reply = Complaints{1, 0}, .stop_at = 9});
        for (Word at : {person + 20, manager + 20}) {
            c.put32(at, 0);
            suite.compare(*s, fn, {.reply = Complaints{}});
            c.put32(at, profile);
        }
        for (unsigned reg : {3, 4}) {
            auto saved = c.r(reg);
            c.set(reg, 0);
            suite.compare(*s, fn, {.reply = Complaints{}});
            c.set(reg, saved);
        }
        suite.compare(*s, fn, {.reply = Complaints{}, .change = replace(person + 20, person + 36, 0)});
        c.put32(person + 44, missing);
        suite.compare(*s, fn, {.reply = Complaints{}, .fault = true, .repeat_unobserved = true});
    }
}

void complaintTextChecks() {
    for (Word root : {0x100eb060, 0x100eb3d0, 0x100eb720}) {
        const bool training = root == 0x100eb3d0, settled = root == 0x100eb720;
        auto fn = training ? owner::trainingText : settled ? owner::settledText : owner::roleText;
        auto s = input(root);
        Cpu c(*s);
        constexpr Word words[] = {1, 100, 101, 102, 2, 200, 201, 202};
        for (Word i = 0; i < std::size(words); ++i) c.put32(item(i), words[i]);
        for (Word full : {0u, 1u, 256u, 0x80u}) {
            c.set({{3, fields}, {4, full}, {5, document}});
            const bool body = full & 255;
            for (Word choice : {0, 1, 2, 256}) {
                if (!settled) c.put32(item(5), choice);
                for (Word active : {0, 1, 2, 3}) {
                    auto text = suite.compare(*s, fn, {.reply = Complaints{1, 1, active}, .repeat_unobserved = true});
                    Cpu o(*text);
                    Word pattern;
                    if (settled) pattern = body ? 0x121e : 0x12d3;
                    else if (training) pattern = body ? (choice ? 0x118a : 0x111d) : 0x11e3;
                    else pattern = body ? ((choice & 255) ? 0xfcb : 0x1069) : 0x10e6;
                    require(o.u32(document) == pattern, "Complaint reason and heading");
                    require(o.u32(linked) == (active & 1) + (settled && (active & 2)), "Independent links");
                    if (active & 1) require(o.u32(linked + 12) == person, "First player link");
                    if (settled && (active & 2)) require(o.u32(linked + 12 * o.u32(linked)) == manager, "Second player link");
                }
                if (full <= 1 && !choice) interrupted(*s, fn, settled ? 16 : body ? 11 : 9, Complaints{});
                if (!settled && full == 1 && choice == 1)
                    suite.compare(*s, fn, {.reply = Complaints{}, .stop_at = 8});
                if (settled) break;
            }
        }
        suite.compare(*s, fn, {.reply = Complaints{}, .change = replace(toc - 0x7be0, item(0), 2)});
        c.put32(toc - 0x7be0, missing);
        suite.compare(*s, fn, {.reply = Complaints{}, .fault = true, .repeat_unobserved = true});
    }
}
