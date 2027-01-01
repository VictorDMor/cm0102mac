Change replace(Word when, Word field, Word value) {
    return [=](State& state, Effects& effects, Word at, unsigned) {
        if (at != when || effects.mutated) return;
        effects.mutated = true;
        Cpu(state).put32(field, value);
    };
}


void boundaries() {
    const Reply service = [](State&, Word target, unsigned) -> Word {
        return target == 0x10747a80 || target == 0x10747cc0;
    };
    // The ninth entry consists entirely of a return instruction.
    constexpr Word missing = 0xf0000000;
    for (auto [entry, fn] : std::array<std::pair<Word, Rewrite>, 8>{{
             {0x1044cad0, owner::construct}, {0x1044cbe0, owner::destroy}, {0x1044cc60, owner::load},
             {0x1044ce60, owner::save}, {0x1044cf90, owner::registerResults}, {0x1044d210, owner::readHistory},
             {0x1044d250, owner::publish}, {0x1044d690, owner::describe}}}) {
        auto s = story(Audience::division, true, true, false);
        s->pc = entry;
        Cpu c(*s);
        if (entry == 0x1044cc60 || entry == 0x1044ce60) c.set(2, missing);
        else if (entry == 0x1044d690) c.put32(toc - 0x49f0, missing);
        else if (entry == 0x1044cf90) c.set(4, missing);
        else c.set(3, missing);
        suite.compare(*s, fn, {.reply = service, .fault = true, .repeat_unobserved = true});
    }
    {
        auto s = create(0, 0);
        auto after = suite.compare(*s, owner::construct, {.reply = service, .on_write = replace(award, stack + 24, second)});
        require(Cpu(*after).u8(second + 4) == 1, "Re-read construction receiver");
    }
    {
        auto s = input(0x1044cbe0);
        suite.compare(*s, owner::destroy, {.reply = service, .change = replace(toc - 0x61a8, toc - 0x61a8, second)});
    }
    for (bool save : {false, true}) {
        auto s = input(save ? 0x1044ce60 : 0x1044cc60);
        suite.compare(*s, save ? owner::save : owner::load,
                      {.reply = service, .change = replace(toc - 0x7ba8, toc - 0x49e8, second)});
    }
    {
        auto s = podium(0x1044cf90, 7, 7, 7, 2, 1);
        suite.compare(*s, owner::registerResults, {.reply = service, .change = replace(results + 16, results + 40, Word(-1))});
    }
    {
        auto s = story(Audience::division, true, true, false);
        s->pc = 0x1044d210;
        suite.compare(*s, owner::readHistory, {.reply = service, .change = replace(award + 40, award + 44, 225)});
    }
    {
        auto s = story(Audience::division, true, false, false);
        suite.compare(*s, owner::publish, {.reply = service, .change = replace(winner + 28, winner + 20, 0)});
    }
    {
        Article article;
        auto s = article.state();
        suite.compare(*s, owner::describe, {
            .reply = [&](State& state, Word target, unsigned i) { return article.reply(state, target, i); },
            .change = replace(blank, blank + 4, 0x6142cb5a)});
    }
}
