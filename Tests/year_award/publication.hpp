constexpr Word media = fixture + 0x6400, market = fixture + 0x6500, samples = fixture + 0x6600,
               winner = people + 112, skills = fixture + 0x6800, country = fixture + 0x6900,
               continent = fixture + 0x6a00, local = teams + 584, remote = local + 584;

enum class Audience { division, nation, continent, global, missing };

auto story(Audience audience, bool player, bool interested, bool wrap) {
    auto s = podium(0x1044d250, 7, 7, 5001, 1501, 1);
    Cpu c(*s);
    auto cell = [&](Word delta, Word index, Word value) {
        c.put32(toc - delta, cells + 4 * index);
        c.put32(cells + 4 * index, value);
    };
    cell(0x7bf0, 4, media);
    cell(0x7b90, 5, 8);
    cell(0x7b84, 6, samples + (wrap ? 2 : 0));
    cell(0x7b88, 7, samples + 2);
    cell(0x7b40, 8, interested ? market : 0);
    c.put32(toc - 0x7b8c, samples);
    c.put16(samples, 11);
    c.put16(samples + 2, 14);
    c.put32(winner + 20, player ? skills : 0);
    c.put32(winner + 28, 196);
    if (audience != Audience::division) c.put32(award + 12, 0);
    if (audience == Audience::nation) c.put32(prize + 8, country);
    if (audience == Audience::continent) c.put32(prize + 4, continent);
    if (audience == Audience::missing) c.put32(award + 8, 0);
    c.put32(local + 48, league);
    c.put32(local + 44, country);
    c.put32(country + 116, continent);
    c.put32(remote + 48, league + 64);
    c.put32(remote + 44, country + 128);
    c.put32(country + 128 + 116, 9);
    return s;
}

void publication() {
    using enum Audience;
    constexpr Word item = stack - 0x1b0 + 0xb0;
    for (auto scope : {division, nation, continent, global, missing}) for (bool player : {false, true})
        for (bool interested : {false, true}) for (bool wrap : {false, true}) for (bool change : {false, true}) {
            const bool group = scope != global && scope != missing;
            const bool extra = player && interested && group;
            auto s = story(scope, player, interested, wrap);
            const std::array<Word, 23> payload{51, 71, 2002, 1, 2, 3, 1, 4, 11, 12, 13, 2, 5, 0x420e9,
                                               21, 22, 23, 3, 6, wrap ? 2u : 1u, 196, Word(-42), 0x804};
            const Reply service = [=](State& state, Word target, unsigned n) -> Word {
                Cpu c(state);
                switch (target) {
                case 0x102bdf90:
                    require(n == 1 && c.r(3) == item && c.r(4) == 27 && !c.r(5), "Annual item");
                    break;
                case 0x102cb4b0:
                    require(c.r(3) == item && c.r(5) == payload.at(c.r(4)), "Annual news slot " + std::to_string(c.r(4)));
                    c.put32(item + 4 * c.r(4), c.r(5));
                    c.put32(item + 100, c.u32(item + 100) | (1u << c.r(4)));
                    break;
                case 0x1077b770:
                    require(wrap && c.u32(cells + 24) == samples, "Reset winner variation cursor");
                    return 0xffee000f;
                case 0x10117490:
                    require(player && c.r(3) == skills, "Winner details");
                    return 0x1234ffd6;
                case 0x100d71a0:
                    require(player && c.r(3) == winner && c.r(4) == teams + 4 * 584, "Winner traits");
                    return 0x804;
                case 0x103fc710:
                    require(interested && player && c.r(3) == market && c.r(4) == winner && c.r(5) == 0xda &&
                                c.r(6) == item - 120 && c.r(7) == 30, "Interested clubs");
                    c.put32(c.r(6), local);
                    c.put32(c.r(6) + 4, remote);
                    c.put32(c.r(6) + 8, teams);
                    return 0x103;
                case 0x102cc140:
                    require(extra && c.r(3) == media && c.r(4) == item && (change || c.r(5) != local),
                            "Additional club delivery");
                    c.put32(item + 104, c.u32(item + 104) + 1);
                    break;
                default: {
                    const auto expected = scope == division ? 0x102cc280u : scope == nation ? 0x102cc400u :
                                          scope == continent ? 0x102cc730u : 0x102cc8e0u;
                    require(target == expected && c.r(3) == media && c.r(4) == item, "Main annual audience");
                    c.put32(item + 108, c.u32(item + 108) + 1);
                    if (change) {
                        c.put32(award + 8, 0);
                        c.put32(award + 12, 0x82828282);
                    }
                    break;
                }
                }
                return 0;
            };
            auto after = suite.compare(*s, owner::publish, {.reply = service, .repeat_unobserved = true});
            Cpu c(*after);
            require(c.u32(item + 100) == (player ? 0x7fffffu : 0x1fffffu) && c.u32(item + 108) == 1 &&
                        c.u32(item + 104) == (extra ? (change ? 3u : 2u) : 0u), "Delivery count and payload");
            if (scope == continent && extra && change && wrap)
                for (unsigned i = 1; i <= 32; ++i) suite.compare(*s, owner::publish, {.reply = service, .stop_at = i});
        }
}
