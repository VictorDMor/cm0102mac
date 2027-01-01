void invalidInputs() {
    const Reply count = [](State&, Word, unsigned) -> Word { return 1; };
    auto fault = [&](Word root, Rewrite rewrite, unsigned argument) {
        auto s = input(root);
        Cpu(*s).set(argument, 0xf0000000);
        suite.compare(*s, rewrite, {.reply = count, .fault = true, .repeat_unobserved = true});
    };
    fault(0x1044e220, owner::construct, 3);
    fault(0x1044e270, owner::destroy, 3);
    fault(0x1044e2d0, owner::load, 3);
    fault(0x1044e480, owner::save, 3);
    fault(0x1044e5a0, owner::recordMatch, 4);
    fault(0x1044e6c0, owner::creditPlayer, 5);
    fault(0x1044ec10, owner::advanceDate, 4);
    fault(0x1044ec40, owner::clear, 3);
}

Change replace(Word when, Word field, Word value) {
    return [=](State& s, Effects& effects, Word at, unsigned) {
        if (at != when || effects.mutated) return;
        effects.mutated = true;
        Cpu(s).put32(field, value);
    };
}

void rowAtZero() {
    // Address zero can be mapped by a replay. A matching record there
    // follows the normal update path, even though allocation returns null on failure.
    auto s = game(0x1044e6c0);
    s->memory.map(0, 24);
    Cpu c(*s);
    c.put32(table, 0);
    c.put32(0, 2);
    auto result = suite.compare(*s, owner::creditPlayer, {.repeat_unobserved = true});
    require(Cpu(*result).u8(14) == 1, "A matched row is credited at its guest address");
}

void liveInputs() {
    const Reply service = [](State&, Word, unsigned) -> Word { return 1; };
    {
        auto s = input(0x1044e220);
        Cpu(*s).set(5, 0);
        suite.compare(*s, owner::construct, {.on_write = replace(table, table + 8, 250)});
    }
    for (bool clear : {false, true}) {
        auto s = input(clear ? 0x1044ec40 : 0x1044e270);
        Cpu(*s).set(4, 0);
        suite.compare(*s, clear ? owner::clear : owner::destroy, {.reply = service, .change = replace(table, table, 0)});
    }
    for (bool save : {false, true}) {
        auto s = input(save ? 0x1044e480 : 0x1044e2d0);
        const Reply transfer = [](State& state, Word target, unsigned) -> Word {
            if (target == 0x10775130) return replacement;
            return Cpu(state).r(5);
        };
        suite.compare(*s, save ? owner::save : owner::load,
                      {.reply = transfer, .change = replace(table + 4, table + 4, 1)});
    }
    {
        auto s = game(0x1044e5a0);
        Cpu c(*s);
        c.set({{4, fixtureRecord}, {5, result}, {6, predicate}});
        c.put32(countCell, 0);
        suite.compare(*s, owner::recordMatch, {.change = replace(line, line + 0x4c, Word(-1))});
    }
    {
        auto s = game(0x1044e6c0);
        auto result = suite.compare(*s, owner::creditPlayer, {.change = replace(rows, table + 4, 1)});
        require(Cpu(*result).r(3) == rows + 24, "Search observes the shortened count");
    }
    {
        auto s = game(0x1044e6c0, 4);
        auto result = suite.compare(*s, owner::creditPlayer, {.on_write = replace(rows + 72 + 8, table, replacement)});
        require(Cpu(*result).r(3) == replacement + 72, "Append follows a relocated buffer");
    }
    {
        auto s = input(0x1044ec10);
        Cpu(*s).set(4, day);
        suite.compare(*s, owner::advanceDate, {.reply = service, .change = replace(table + 12, day, 364u << 16)});
    }
}
