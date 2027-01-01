Change replace(Word when, Word field, Word value) {
    return [=](State& s, Effects& effects, Word at, unsigned) {
        if (at != when || effects.mutated) return;
        effects.mutated = true;
        Cpu(s).put32(field, value);
    };
}

void boundaries() {
    const Reply service = [](State&, Word, unsigned) -> Word { return 1; };
    auto fault = [&](Word root, Rewrite rewrite, unsigned argument) {
        auto s = input(root);
        Cpu(*s).set(argument, 0xf0000000);
        suite.compare(*s, rewrite, {.reply = service, .fault = true, .repeat_unobserved = true});
    };
    fault(0x10443850, owner::construct, 3);
    fault(0x104438b0, owner::destroy, 3);
    fault(0x10443910, owner::load, 3);
    fault(0x10443c20, owner::save, 3);
    fault(0x10443e20, owner::recordMatch, 5);
    fault(0x10443f00, owner::startMonth, 3);
    fault(0x10443f70, owner::creditPlayer, 3);
    fault(0x10444180, owner::select, 3);
    fault(0x104442b0, owner::comparePlayers, 3);

    {
        auto s = input(0x10443850);
        Cpu(*s).set(4, 0);
        suite.compare(*s, owner::construct, {.on_write = replace(table + 12, table, 5)});
    }
    for (bool reset : {false, true}) {
        auto s = input(reset ? 0x10443f00 : 0x104438b0);
        Cpu(*s).set(4, 0);
        suite.compare(*s, reset ? owner::startMonth : owner::destroy,
                      {.reply = service, .change = replace(table, table, 0)});
    }
    for (bool save : {false, true}) {
        auto s = input(save ? 0x10443c20 : 0x10443910);
        const Reply transfer = [](State& state, Word target, unsigned) -> Word {
            if (target == 0x10775130) return replacement;
            return Cpu(state).r(5);
        };
        suite.compare(*s, save ? owner::save : owner::load,
                      {.reply = transfer, .change = replace(table + 4, table + 4, 1)});
    }
    {
        auto s = populated(0x10443e20);
        Cpu(*s).set(5, results);
        suite.compare(*s, owner::recordMatch, {.reply = service, .change = replace(line, countSlot, 0)});
    }
    {
        auto s = player(2);
        auto result = suite.compare(*s, owner::creditPlayer, {.change = replace(rows, table + 4, 1)});
        require(Cpu(*result).r(5) == other, "A changed count shortens the search");
    }
    {
        auto s = player(4);
        auto result = suite.compare(*s, owner::creditPlayer, {.on_write = replace(rows + 36, table, replacement)});
        require(Cpu(*result).r(5) == replacement + 36, "Append follows a relocated buffer");
    }
    {
        auto s = populated(0x10444180);
        Cpu(*s).set({{4, 11}, {5, Word(-1)}});
        auto result = suite.compare(*s, owner::select, {.reply = sorted, .change = replace(rows + 10, divisions, 12)});
        require(Cpu(*result).r(3) == other, "Selection rechecks the current division");
    }
    {
        auto s = comparison(3, 3, 21, 20);
        auto result = suite.compare(*s, owner::comparePlayers, {.change = replace(rows + 8, other + 8, 24u << 16)});
        require(Cpu(*result).r(3) == 1, "Right total can change during comparison");
    }
}
