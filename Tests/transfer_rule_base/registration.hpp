#pragma once
namespace quotas {
constexpr Word division = fixture + 0x5000, offer = division + 16, list = division + 32,
               rows = division + 64, error = marked + 4, domestic = staff + 112,
               exempt = staff + 224, foreign = staff + 336, invalid = staff + 448;

void prepare(Cpu& c) {
    for (const auto& [slot, value] : {std::pair{0x75b0, 1}, {0x6a74, 11}, {0x7a18, 2},
                                      {0x6808, 12}, {0x680c, 13}, {0x7a70, 5}, {0x7be4, 4}}) {
        const auto at = cells + 0x100 + value * 4;
        c.put32(toc - slot, at);
        c.put32(at, value);
    }
    for (Word i = 0; i <= 4; ++i) c.put32(staff + 112 * i, i);
    c.put32(continents + 8, 5);
    c.put32(clubs, 101);
    c.put32(clubs + 44, nations);
    c.put32(clubs + 48, 0);
    c.put32(object + 12, nations);
    c.put16(error, 0xbeef);
    c.put32(offer + 12, 0);
}

Word decision(State& s, Word target, unsigned) {
    Cpu c(s);
    const Word person = c.r(3);
    switch (target) {
    case 0x100cab10:
        require(c.r(4) == c.u32(clubs + 44) && c.r(5) == 1, "Squad nation");
        return person == domestic ? 0x100 : 0x1ff;
    case 0x100ca6a0:
        require(c.r(4) == (c.lr() == 0x105c4434 ? c.u32(clubs + 44) : 0), "Exemption nation");
        return person == exempt ? 1 : 0;
    case 0x105c4d10:
        require(person == object && c.r(4) == today && !c.r(5), "Approval window arguments");
        return c.u32(marked) ? 0x100 : 0x180;
    case 0x10738e00: {
        require(person == list, "Exchanges list");
        const Word cursor = c.u32(list + 12);
        require(cursor >= rows && cursor <= rows + 16, "Exchanges cursor");
        if (cursor == c.u32(list + 8)) return 0;
        c.put32(list + 12, cursor + 4);
        return cursor;
    }
    default: throw std::logic_error("Unexpected registration service");
    }
}

void verify(State& result, Word reason, bool store) {
    Cpu c(result);
    require(c.r(3) == (reason == 0) && c.u16(error) == (reason && store ? reason : 0xbeef),
            "Registration result " + std::to_string(reason) + " reported " + std::to_string(c.u16(error)));
}

void registration() {
    auto s = input(0x105c4230, random);
    Cpu c(*s);
    prepare(c);
    const auto check = [&](int limit, int second, Word reason, Word player = staff,
                           Word league = 0, Word country = 0, bool store = true) {
        c.set({{4, clubs}, {5, player}, {7, today}, {8, store ? error : 0}});
        c.put32(nations + 104, country);
        c.put32(clubs + 48, league ? division : 0);
        c.put32(division, league);
        c.put8(object + 21, limit);
        c.put8(object + 22, second);
        verify(*suite.runCase(*s, owner::registration, decision), reason, store);
    };
    check(-1, -1, 0);
    check(0, 0, 0, 0);
    check(0, 0, 0, domestic);
    check(1, 0, 0, exempt);
    check(1, 1, 20, staff, 0, 1);
    check(1, 1, 20, staff, 9, 1, false);
    check(1, 1, 0, staff, 11, 1);
    check(1, 1, 21, staff, 0, 2);
    check(1, 1, 21, staff, 11, 2, false);
    check(1, 0, 0, staff, 12, 2);
    check(1, 0, 0, staff, 13, 2);
    c.put32(marked, 1);
    check(2, 2, 9);
    check(-1, 2, 9, staff, 0, 0, false);
    c.put32(marked, 0);
    c.put32(object + 12, 0);
    check(50, 0, 0);
    c.put32(object + 12, nations + 296);
    check(50, 0, 0);
    c.put32(nations + 296 + 116, 0);
    check(50, 0, 0);
    c.put32(object + 12, nations);
    const Word squad = clubs + 152;
    c.put32(squad, invalid);
    c.put32(squad + 4, domestic);
    c.put32(squad + 8, exempt);
    c.put32(squad + 12, foreign);
    check(2, 2, 20);
    check(3, 1, 21);
    check(3, 2, 0);
    // Equality at zero is tested after each slot, even the first.
    c.put32(squad, foreign);
    check(0, 0, 0);
    check(-2, -2, 0);
    auto live = suite.compare(*s, owner::registration, {.reply = decision, .change = replace(squad, squad, exempt)});
    verify(*live, 0, true);
    c.put32(squad, missing);
    suite.compare(*s, owner::registration, {.reply = decision, .fault = true});
}

void proposals() {
    auto s = input(0x105c4550, random);
    Cpu c(*s);
    prepare(c);
    const auto check = [&](bool incoming, Word player, int limit, std::initializer_list<Word> other,
                           Word reason, bool store = true) {
        c.set({{4, offer}, {5, clubs}, {6, today}, {7, store ? error : 0}});
        c.put32(offer + 4, other.size() ? list : 0);
        c.put32(offer + 8, incoming ? 101 : 102);
        c.put32(offer + 12, player);
        c.put32(list + 4, rows);
        c.put32(list + 8, rows + 4 * other.size());
        c.put32(list + 12, missing);
        Word at = rows;
        for (auto id : other) {
            c.put32(at, id);
            at += 4;
        }
        c.put8(object + 21, limit);
        auto out = suite.runCase(*s, owner::offer, decision);
        verify(*out, reason, store);
        return Cpu(*out).u32(list + 12);
    };
    check(true, 1, 0, {}, 0);
    check(true, 0, 1, {}, 0);
    check(true, 0, 0, {1}, 20);
    require(check(true, 0, 0, {1, 3, 1}, 0) == rows + 8, "First counted exchange cancels the new place");
    check(false, 0, 0, {}, 0);
    check(false, 0, 0, {1}, 0);
    check(false, 0, 1, {2, 3, 1}, 0);
    check(false, 1, 1, {2, 3, 1}, 20, false);
    c.put32(marked, 1);
    check(true, 0, 50, {}, 9);
    check(true, 1, 1, {}, 9, false);
    check(false, 1, 1, {}, 0);
    c.put32(marked, 0);
    c.put32(nations + 104, 1);
    check(true, 0, 5, {}, 20);
    c.put32(clubs + 48, division);
    check(true, 0, 5, {}, 20);
    c.put32(division, 11);
    c.put32(clubs + 152, domestic);
    c.put32(clubs + 156, foreign);
    check(true, 0, 2, {}, 0);
    check(true, 0, 1, {}, 20);
    check(true, 0, 2, {1}, 0);
    suite.compare(*s, owner::offer, {.reply = decision, .change = replace(offer + 8, offer + 8, 102)});
    c.put32(offer + 4, missing);
    suite.compare(*s, owner::offer, {.reply = decision, .fault = true});
}
} // namespace quotas
