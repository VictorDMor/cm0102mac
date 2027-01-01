void clearRow(bool human, Word id, Word index) {
    const Word prior = totals + 4 * 220, row = totals + index * 220;
    auto s = input(human ? 0x10388df0 : 0x10388d90);
    auto fn = human ? owner::resetHuman : owner::resetNonPlayer;
    Cpu c(*s);
    c.put32(person, id);
    c.set(31, prior);
    for (Word i = 0; i < 220; i += 4) c.put32(row + i, 0x12345678);
    c.put32(row - 4, 0xba11);
    c.put32(row + 220, 0xc0de);
    auto clear = [&](State& state, Word target, unsigned) {
        Cpu cpu(state);
        require(target == 0x10778300 && cpu.r(3) == row && !cpu.r(4) && cpu.r(5) == 220, "Manager row to clear");
        for (Word i = 0; i < 220; i += 4) cpu.put32(row + i, 0);
        return row;
    };
    const auto result = suite.compare(*s, fn, {.reply = clear, .repeat_unobserved = true});
    Cpu out(*result);
    require(out.r(31) == prior && out.u32(row - 4) == 0xba11 && out.u32(row + 220) == 0xc0de, "Clear boundaries");
    for (Word offset = 0; offset < 220; offset += 4) {
        const bool empty = offset == 80 || offset == 100 || offset == 120 || offset == 140 || offset == 204 || offset == 208;
        require(out.u32(row + offset) == (empty ? Word(-1) : 0), "Six empty fields after reset");
    }
    suite.compare(*s, fn, {.stop_at = 1});
    suite.compare(*s, fn, {.reply = clear, .on_write = replace(row + 140, row + 144, 7)});
    c.set(4, missing);
    suite.compare(*s, fn, {.fault = true, .repeat_unobserved = true});
}

void resets() {
    clearRow(false, 2, 2);
    clearRow(true, 84, 20);
    clearRow(true, 99, 35);
    // Force invalid keys with r31 pointing to a separate mapped row.
    clearRow(true, 83, 4);
    clearRow(true, 100, 4);
    for (int records : {-17, -16, -15, -9, -8, -7, 0, 1, 7, 8, 20}) {
        auto s = input(0x103869a0);
        Cpu c(*s);
        c.put32(profiles, Word(records));
        for (Word i = 0; i < 37; ++i) {
            c.put32(totals + 220 * i + 208, 0x1234);
            c.put32(totals + 220 * i + 212, i + 1);
            c.put32(totals + 220 * i + 216, i + 2);
        }
        auto result = suite.compare(*s, owner::clearMonth, {.repeat_unobserved = true});
        Cpu out(*result);
        for (Word i = 0; i < 37; ++i) {
            const auto row = totals + i * 220;
            require(out.u32(row + 208) == 0x1234 && out.u32(row + 212) == (int(i) < records + 16 ? 0 : i + 1) &&
                        out.u32(row + 216) == (int(i) < records + 16 ? 0 : i + 2), "Monthly fields only");
        }
        if (!records) {
            suite.compare(*s, owner::clearMonth, {.change = replace(object + 8, profiles, 1)});
            c.put32(object + 8, missing);
            suite.compare(*s, owner::clearMonth, {.fault = true, .repeat_unobserved = true});
        }
    }
    for (Word count : {1, 8, 30000000}) {
        auto s = input(0x103869a0);
        Cpu c(*s);
        const auto last = fixture + 0x15000 - 4;
        c.put32(object + 8, last - 212);
        c.put32(profiles, count - 16);
        c.put32(last, 0x1234);
        auto partial = suite.compare(*s, owner::clearMonth, {.fault = true, .repeat_unobserved = true});
        require(!Cpu(*partial).u32(last), "First monthly store precedes second store fault");
    }
}
