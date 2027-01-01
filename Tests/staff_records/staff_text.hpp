void staffTextChecks() {
    textChecks(false, owner::describe);
    for (Word code : {151, 52, 50, 51, 53, 3, 4, 7, 6, 10, 104, 103, 105, 106, 100, 101, 102}) {
        auto s = textInput(false, code);
        Cpu c(*s);
        auto run = [&](Word valid = 1) {
            return suite.compare(*s, owner::describe, {.reply = TextService{valid}, .repeat_unobserved = true});
        };
        const Word field = entryData + 16;
        if (code == 151) {
            for (Word mode : {0, 1, 2}) {
                c.put32(field, mode);
                require(Cpu(*run()).u32(links + 12) == coach(2) && !Cpu(*run(0)).u32(links),
                        "Recorded manager name");
            }
        } else if (code == 50 || code == 52 || code == 53) {
            for (Word split : {0, 1}) {
                c.put32(field + (code == 53 ? 0 : 4), code == 52 ? 2002 : 2000);
                c.put32(field + (code == 53 ? 4 : 8), split);
                for (Word rank = 1; rank <= (code == 52 ? 3u : 1u); ++rank) {
                    c.put32(field + 12, rank);
                    auto result = run();
                    Cpu o(*result);
                    require(o.u32(links + 8) == (code == 53 ? 2022 : 2004) &&
                            o.u32(links + 12) == (code == 53 ? team(1) : awardList + 104), "Prize link");
                    require(o.u32(currency) == (code == 52 ? 2002 - split : 2000) &&
                            (!split || o.u32(currency + 4) == (code == 52 ? 2 : 1)), "Season text");
                    if (code == 52)
                        require(o.u32(document) == (rank == 1 ? 0x2a8 : rank == 2 ? 0x307 : 0x370),
                                "Individual podium");
                }
            }
        } else if (code == 51) {
            auto result = run();
            Cpu o(*result);
            require(o.u32(links + 12) == awardList + 104 && o.u32(currency + 32) == 2, "Monthly prize");
        } else if (code == 3 || code == 4 || code == 7) {
            require(Cpu(*run()).u32(links + 12) == league + 108, "Round link");
            c.put32(field, -1);
            require(!Cpu(*run()).u32(links), "Missing round link");
        } else if (code >= 100 && code <= 102) {
            const bool moved = code == 102;
            const Word teamKey = field + (moved ? 0 : 24), amount = field + (moved ? 4 : 16);
            for (Word role : {11, 5}) for (Word swap : {0, 1}) for (Word fee : {0, 50}) {
                c.put32(teamKey, 1);
                c.put32(amount, fee);
                c.put32(amount + 4, swap);
                c.put32(field + (moved ? 12 : 28), role);
                auto result = run();
                Cpu o(*result);
                require(o.u32(links) == (moved ? 1 : 2) &&
                        o.u32(links + (moved ? 12 : 24)) == team(1), "Transfer club link");
                require(o.u32(currency + 8) == (moved && role != 11 ? 0 : fee), "Recorded fee");
                if (!moved) {
                    auto invalid = run(0);
                    Cpu stale(*invalid);
                    require(stale.u32(links) == 1 && stale.u32(links + 12) == team(1),
                            "Club link survives a changed name");
                }
                if (role == 11 && !swap && !fee) {
                    c.put32(teamKey, -1);
                    require(Cpu(*run()).u32(links) == (moved ? 0 : 1), "No previous club");
                }
            }
        } else {
            if (code == 105) c.put32(field + 16, 1);
            auto result = run();
            Cpu o(*result);
            require(o.u32(links) == (code == 103 ? 0 : code == 105 ? 2 : 1), "Other history links");
            if (code == 104 || code == 105) require(Cpu(*run(0)).u32(links) == (code == 105), "Changed name");
        }
    }
}
