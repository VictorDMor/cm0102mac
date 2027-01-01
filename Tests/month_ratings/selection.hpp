constexpr Word bias = fixture + 0x200, other = rows + 12;

auto comparison(int left, int right, int first, int second) {
    auto s = input(0x104442b0);
    Cpu c(*s);
    c.set({{3, rows}, {4, other}});
    c.put32(toc - 0x4a34, bias);
    c.put64(bias, 0x4330000080000000ull);
    c.put8(rows + 10, left);
    c.put8(other + 10, right);
    c.put16(rows + 8, first);
    c.put16(other + 8, second);
    for (unsigned i = 0; i < 8; ++i) c.set_cr(i, random());
    for (unsigned i = 0; i < 32; ++i) s->wr<1>(1280 + i, random() & 1);
    s->wr<1>(guest::reg::xer_ca, random() & 1);
    s->wr<1>(guest::reg::xer_so, random() & 1);
    return s;
}

void order() {
    for (int left : {-128, -1, 0, 1, 2, 3, 4, 127})
        for (int right : {-128, -1, 0, 1, 2, 3, 4, 127})
            for (int first : {-32768, -1, 0, 21, 32767}) {
                const int second = 7 * right;
                auto s = comparison(left, right, first, second);
                const auto result = suite.compare(*s, owner::comparePlayers, {.repeat_unobserved = true});
                const int expected = left < 3 || right < 3 ? int(right >= 3) - int(left >= 3)
                                                           : (first < 7 * left) - (first > 7 * left);
                require(Cpu(*result).r(3) == Word(expected), "Appearance threshold and descending rating");
            }
}

constexpr Word staff = fixture + 0x6000, clubs = fixture + 0x7000, divisions = fixture + 0xa000,
               staffSlot = fixture + 0x30, countSlot = staffSlot + 4, vector = fixture + 0x300;

auto populated(Word root) {
    auto s = input(root);
    Cpu c(*s);
    c.put32(toc - 0x7be0, staffSlot);
    c.put32(toc - 0x7be4, countSlot);
    c.put32(toc - 0x61d0, vector);
    c.put32(staffSlot, staff);
    c.put32(countSlot, 16);
    for (Word i = 0; i < 16; ++i) {
        const Word person = staff + i * 0x70, club = clubs + i * 0x248, division = divisions + i * 16;
        c.put32(person, i);
        c.put32(person + 0x24, club);
        c.put16(person + 0x5c, 21);
        c.put32(club + 0x30, division);
        c.put32(division, 11);
        const Word row = rows + i * 12;
        c.put32(row, i);
        c.put32(row + 4, 11);
        c.put16(row + 8, 30 - i);
        c.put8(row + 10, 3);
        c.put8(row + 11, 21);
    }
    return s;
}

const Reply sorted = [](State& s, Word target, unsigned n) -> Word {
    Cpu c(s);
    require(n == 1 && target == 0x10768300 && c.r(3) == rows && c.r(4) == c.u32(table + 4) &&
                c.r(5) == 12 && c.r(6) == vector, "Sort monthly rows");
    return 0x7c00;
};

void selection() {
    for (Word count : {0u, 1u, 2u, 4u, 8u}) for (Word division : {11u, 12u, Word(-1)})
        for (int limit : {-1, 20, 21, 22, 0x115}) {
            auto s = populated(0x10444180);
            Cpu c(*s);
            c.set({{4, division}, {5, Word(limit)}});
            c.put32(table + 4, count);
            c.put8(rows + 11, 25);
            auto after = suite.compare(*s, owner::select, {.reply = sorted, .repeat_unobserved = true});
            const auto chosen = !count || division == 12 || limit == 20 ? 0u :
                                limit == -1 ? rows : count >= 2 ? other : 0u;
            require(Cpu(*after).r(3) == chosen, "Age filter counts the first older player again on each pass");
        }
    for (int reason = 0; reason < 7; ++reason) {
        auto s = populated(0x10444180);
        Cpu c(*s);
        c.set({{4, 11}, {5, Word(-1)}});
        c.put32(table + 4, 2);
        switch (reason) {
        case 0: c.put32(rows + 4, 12); break;
        case 1: c.put32(staff + 0x24, 0); break;
        case 2: c.put32(clubs + 0x30, 0); break;
        case 3: c.put32(divisions, 12); break;
        default: c.put8(rows + 10, reason - 4); break;
        }
        auto after = suite.compare(*s, owner::select, {.reply = sorted, .repeat_unobserved = true});
        require(Cpu(*after).r(3) == other, "Skip first candidate");
        if (!reason) suite.compare(*s, owner::select, {.reply = sorted, .stop_at = 1});
    }
    for (int played : {-1, 0, 1, 2, 3}) {
        auto s = populated(0x10444180);
        Cpu c(*s);
        c.set({{4, 11}, {5, Word(-1)}});
        c.put32(table + 4, 1);
        c.put8(rows + 10, played);
        auto after = suite.compare(*s, owner::select, {.reply = sorted, .repeat_unobserved = true});
        require(Cpu(*after).r(3) == (played < 0 ? 0 : rows), "Minimum drops through zero");
    }
}
