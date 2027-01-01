void callbacks() {
    for (Word entry : {0x10000700, 0x10002390, 0x100023a0}) {
        auto s = input(entry);
        for (Word value : {0u, 0xffffffffu, person}) {
            Cpu(*s).set(3, value);
            auto out = check(*s, entry == 0x10000700 ? owner::unchanged : owner::unhandled);
            require(Cpu(*out).r(3) == (entry == 0x10000700 ? value : 0), "Default callback");
        }
    }
    for (Word entry : {0x10002070, 0x10002570}) {
        auto s = input(entry);
        const auto fn = entry == 0x10002070 ? owner::destroy<0x10002070> : owner::destroy<0x10002570>;
        Cpu c(*s);
        const auto release = [](State& s, Word target, unsigned) {
            Cpu c(s);
            require(target == 0x107735a0 && c.r(3) == person, "Release receiver");
            c.put32(marked, c.r(3));
            return 0;
        };
        for (Word receiver : {0u, person}) for (Word mode : {0u, 1u, 65535u, 65537u, 32768u}) {
            c.set({{3, receiver}, {4, mode}});
            auto out = check(*s, fn, release);
            Cpu result(*out);
            require(result.r(3) == receiver && result.u32(marked) == (std::int16_t(mode) > 0 ? receiver : 0),
                    "Deleting destructor flag");
        }
        suite.compare(*s, fn, {.reply = release, .change = replace(stack + 8, stack - 4, 7)});
        c.set(1, missing);
        suite.compare(*s, fn, {.fault = true});
    }
}

struct Services {
    Word eligible = Word(-1), show = 1, menu = 0, fallback = 0, handled = 0;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x10739890: case 0x10768810: case 0x1077b720: case 0x10769b60: return 0x82 + i;
        case 0x1073e4b0:
            require(c.r(3) == manager, "Show");
            c.put32(marked, c.r(6));
            return show;
        case 0x10437a00:
            require(c.r(3) == awards && c.r(4) == subject, "Resolve award");
            return award;
        case 0x10439c10:
            require(c.r(3) == shortlist && c.r(4) == voter, "Check voter");
            return eligible;
        case 0x1073f1e0:
            require(c.r(3) == manager && c.r(4) < 2, "History index");
            c.put32(marked + 4 + 4 * c.r(4), c.r(5));
            return 0x117;
        case 0x102bdf90: case 0x102ccdd0: return 0;
        case 0x102cb570: return c.r(4) ? 1 : 2;
        case 0x100025b0:
            require(c.r(3) == award, "Nominee link");
            return 0x23;
        case 0x1073ef70: return c.r(4) ? 4 : award;
        case 0x10002390: case 0x100023a0: case 0x100023b0: return handled;
        case 0x102a54b0: return menu;
        case 0x102a83a0: return fallback;
        case 0x10437850:
            require(c.r(3) == awards && c.r(4) == voter && c.r(6) == 2 && c.r(7) == 1, "Ballot context");
            c.put32(marked, 1);
            c.put32(marked + 4, c.r(5));
            return 0;
        case 0x10389660:
            require(c.r(3) == c.u32(marked + 4), "Profile receives selected player");
            c.put32(marked + 8, 1);
            return 0;
        default: throw std::runtime_error("Unknown navigation call " + hex_address(target));
        }
    }
};

void opening() {
    for (bool nominees : {false, true}) {
        auto s = input(nominees ? 0x100025b0 : 0x10000070);
        const auto fn = nominees ? owner::openNominees : owner::openHistory;
        Cpu c(*s);
        c.set(3, 0);
        auto failure = check(*s, fn, Services{});
        require(!Cpu(*failure).u8(stateFlag), "Missing award alert");
        c.set(3, nominees ? award : subject);
        for (Word enabled : {0x100u, 1u, 0x80u}) for (Word ballot : {Word(-1), Word(-2), 0u, 65535u, 1u}) {
            auto out = check(*s, fn, Services{ballot, enabled});
            Cpu result(*out);
            const bool allow = nominees && std::int16_t(ballot) == -1;
            require(result.u32(marked) == allow && result.u32(marked + 4) == (enabled & 255 ? award : 0)
                    && result.u32(marked + 8) == (allow && (enabled & 255)), "History selection");
        }
        c.put32(toc - 0x7bb0, missing);
        suite.compare(*s, fn, {.reply = Services{}, .change = replace(toc - 0x7bb0, toc - 0x7bb0, manager)});
        if (!nominees) c.put32(toc - 0x7bb0, manager);
        c.put32(toc - 0x7bb4, missing);
        suite.compare(*s, fn, {.reply = Services{}, .fault = true});
    }
    auto s = input(0x100024d0);
    Cpu c(*s);
    c.put32(toc - 0x7bf0, awards - 4);
    check(*s, owner::openFromNews, Services{});
    c.put32(list + 4, 0);
    suite.compare(*s, owner::openFromNews, {.reply = Services{}, .change = replace(list + 4, list + 4, award)});
    c.put32(awards + 8, missing);
    suite.compare(*s, owner::openFromNews, {.reply = Services{}, .fault = true});
}

void events() {
    for (auto [entry, fn] : {std::pair<Word, Rewrite>{0x100020b0, owner::historyAction},
                             {0x100023b0, owner::changeTeam}, {0x10002c70, owner::nomineeAction}}) {
        auto s = input(entry);
        Cpu c(*s);
        for (bool key : {false, true}) for (Word code : {0, 1, 2, 3, 4, 5, 6}) {
            c.set(3, key ? Word(-1) : 1);
            c.put16(pending, code);
            c.put32(button + 8, 0x88880000 | code);
            if (entry == 0x100020b0 && key && code == 1) {
                // Command one dereferences the linked award even when
                // invoked with no control. There is no word at 0 + 8.
                suite.compare(*s, fn, {.reply = Services{}, .fault = true});
                continue;
            }
            c.put32(button + 0x48, entry == 0x10002c70 ? person : award);
            auto result = check(*s, fn, Services{});
            Cpu out(*result);
            if (entry == 0x100023b0) {
                require(out.r(3) == (code == 4 || code == 5 ? owner::refresh : 0u) &&
                        out.u32(marked + 8) == (code == 4 ? 5u : code == 5 ? 3u : 0u), "Team page");
            } else if (entry == 0x10002c70) {
                require(out.u32(marked) == (code == 1 || code == 2) &&
                        out.r(3) == (code == 1 ? owner::handled : code == 2 ? owner::closeBallot : 0) &&
                        out.u32(marked + 4) == (code == 1 && !key ? person : 0) &&
                        out.u32(marked + 8) == (code == 1), "Nominee action");
            } else {
                require(out.r(3) == (code == 2 ? owner::refresh : code == 1 || code == 3 ? owner::handled : 0),
                        "History action");
                if (code == 2) require(out.u32(marked + 4) == (key ? 0 : award), "Selected award");
                if (code == 1) {
                    check(*s, fn, Services{.show = 0});
                    c.put32(award + 8, 0);
                    auto failed = check(*s, fn, Services{});
                    require(!Cpu(*failed).u8(stateFlag), "Missing history link");
                    c.put32(award + 8, subject);
                }
            }
        }
        c.set(3, 1);
        c.put32(button + 8, 0);
        c.put16(pending, 0);
        if (entry != 0x100023b0) {
            for (auto reply : {Services{.menu = 9}, Services{.fallback = 1}, Services{.fallback = 0x80000000}}) {
                auto result = check(*s, fn, reply);
                require(Cpu(*result).r(3) == (reply.menu ? reply.menu : reply.fallback), "Menu delegation");
            }
        }
        if (entry == 0x100020b0) {
            for (Word kind : {0, 1, 2, 255}) {
                c.put8(award + 4, kind);
                c.set(28, 15);
                auto result = check(*s, fn, Services{.handled = 7});
                require(Cpu(*result).r(3) == (kind == 255 ? 15 : 7), "Handler or incoming value");
            }
        }
        // A pending command can change between two reads.
        const auto next = entry == 0x100023b0 ? 5u : 2u;
        auto changed = suite.compare(*s, fn, {.reply = Services{}, .change = replace(button + 8, pending - 2, next)});
        require(Cpu(*changed).r(3) == (entry == 0x10002c70 ? owner::closeBallot : owner::refresh),
                "Live pending command");
        c.put32(active + 0x24, missing);
        suite.compare(*s, fn, {.reply = Services{}, .fault = true});
    }
}
