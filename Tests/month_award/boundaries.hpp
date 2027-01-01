Change replace(Word when, Word field, Word value) {
    return [=](State& state, Effects& effects, Word at, unsigned) {
        if (at != when || effects.mutated) return;
        effects.mutated = true;
        Cpu(state).put32(field, value);
    };
}

void boundaries() {
    const Reply service = [](State& state, Word target, unsigned) -> Word {
        if (target == 0x10747a80 || target == 0x10747cc0) return Cpu(state).r(5);
        if (target == 0x10444180) return winner;
        return 0;
    };
    constexpr Word missing = 0xf0000000;
    for (auto [entry, fn] : std::array<std::pair<Word, Rewrite>, 9>{{
             {0x10442920, owner::construct}, {0x10442a80, owner::destroy}, {0x10442ae0, owner::load},
             {0x10442c40, owner::save}, {0x10442d60, owner::selectWinner}, {0x10442e10, owner::registerWinner},
             {0x10442f70, owner::advanceYear}, {0x10442fd0, owner::publish}, {0x10443290, owner::describe}}}) {
        auto s = contest(entry);
        Cpu c(*s);
        if (entry == 0x10442ae0 || entry == 0x10442c40) c.set(2, missing);
        else c.set(3, missing);
        suite.compare(*s, fn, {.reply = service, .fault = true, .repeat_unobserved = true});
    }
    {
        auto s = season({5, 2001, 7, 2001, 3}, 0);
        suite.compare(*s, owner::construct, {.reply = service, .on_write = replace(award + 4, stack + 0x18, second)});
    }
    {
        auto s = input(0x10442a80);
        suite.compare(*s, owner::destroy, {.reply = service, .change = replace(toc - 0x61d4, toc - 0x61d4, second)});
    }
    for (bool save : {false, true}) {
        auto s = input(save ? 0x10442c40 : 0x10442ae0);
        suite.compare(*s, save ? owner::save : owner::load,
                      {.reply = service, .change = replace(toc - 0x7ba8, toc - 0x4a38, second)});
    }
    {
        auto s = contest(0x10442d60);
        Cpu(*s).set(4, table);
        suite.compare(*s, owner::selectWinner, {.reply = service, .change = replace(winner, person + 0x24, 0)});
    }
    {
        auto s = contest(0x10442e10);
        Cpu(*s).set({{4, 3}, {5, 4}, {6, 0}, {7, 2001}});
        suite.compare(*s, owner::registerWinner, {.reply = service, .on_write = replace(award + 0x24, award + 0x24, Word(-1))});
    }
    {
        auto s = input(0x10442f70);
        Cpu(*s).set(4, 2002);
        auto after = suite.compare(*s, owner::advanceYear, {.on_write = replace(award + 0x24, award + 0xb0, 0)});
        require(Cpu(*after).u16(award + 0x36) == 2001, "Rollover observes the count after each slot");
    }
    {
        auto s = story(false, 1, true, true, 2, 8);
        suite.compare(*s, owner::publish, {.reply = service, .change = replace(person + 0x62, person + 0x14, 0)});
    }
    {
        auto s = Article{3, 1, 4, true, false, false, false, true}.state();
        suite.compare(*s, owner::describe, {.reply = service, .change = replace(toc - 0x7be0, award + 8, second)});
    }
}
