void archives() {
    for (bool writing : {false, true}) for (Word count : {0u, 1u, 5u, 12u, 13u, 255u}) {
        for (unsigned failure : {0u, 1u, 2u}) {
            auto s = input(writing ? 0x10442c40 : 0x10442ae0);
            Cpu(*s).put8(award + 0xb0, writing ? count : 0xaa);
            const Reply member = [=](State& state, Word target, unsigned n) -> Word {
                Cpu c(state);
                if (target == (writing ? 0x10747cc0u : 0x10747a80u)) {
                    require(c.r(6) == stream && n <= 2, "Monthly file");
                    if (n == 1) {
                        require(c.r(3) == award + 0x20 && c.r(4) == 12 && c.r(5) == 12, "Fixed twelve rows");
                        if (!writing) c.put32(award + 0x20, 77);
                        return failure == 1 ? 11 : 12;
                    }
                    require(c.r(3) == award + 0xb0 && c.r(4) == 1 && c.r(5) == 1, "Active count byte");
                    if (failure == 2) return 0;
                    if (!writing) c.put8(award + 0xb0, count);
                    return 1;
                }
                require(failure, "Unexpected calendar error");
                if (target == 0x10739890) {
                    require(c.r(3) == pool && !c.r(4) && !c.r(5), "Monthly source file");
                    c.put32(c.r(6), 0x41424300);
                    c.put32(c.r(7), 0x44450000);
                } else if (target == 0x1077b720) {
                    require(c.r(3) == message && c.r(4) == pool + (writing ? 0x148 : 0x10) &&
                                c.r(8) == (writing ? 135u : 110u) + (failure - 1) * 7, "Calendar diagnostic");
                    if (!writing) require(c.r(9) == pool + (failure == 1 ? 0x22 : 0x110), "Read failure cause");
                    c.put8(message, 42);
                } else if (target == 0x10727890) {
                    require(!writing && (c.r(3) == title || c.r(3) == description), "Translated read error");
                    c.put32(c.r(3), c.r(4));
                } else if (target == 0x10769b60) {
                    require(c.r(3) == (writing ? pool + 0x155 : title) && c.r(4) == (writing ? message : description) &&
                            !c.r(5), "Monthly file alert");
                    c.put32(toc - 0x7bac, running + 1);
                } else require(target == 0x10768810, "Unexpected award archive dependency");
                return 0xab123456;
            };
            const auto body = writing ? owner::save : owner::load;
            auto result = suite.compare(*s, body, {.reply = member, .repeat_unobserved = true});
            Cpu c(*result);
            require(c.r(3) == (!failure ? 1u : writing ? 0xab123456u : 0u) &&
                        c.u8(running) == (!writing || !failure), "Return and captured running flag");
            require(c.u32(award + 0x20) == (writing ? 3u : 77u) &&
                        c.u8(award + 0xb0) == (!writing && failure ? 0xaa : count), "Partial rows and unvalidated count");
            if (count == 5 && failure == 2)
                for (unsigned stop = 1; stop <= (writing ? 6u : 8u); ++stop)
                    suite.compare(*s, body, {.reply = member, .stop_at = stop});
        }
    }
}
