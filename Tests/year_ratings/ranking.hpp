constexpr Word doubles = fixture + 0x2100, weights = fixture + 0x2200;
constexpr Word left = rows, right = rows + 24;

auto comparison(Word root, int a, int b) {
    auto s = input(root);
    Cpu c(*s);
    c.set({{3, left}, {4, right}});
    c.put32(toc - 0x49e0, doubles);
    c.put32(toc - 0x49e4, weights);
    c.put32(toc - 0x7be0, staffCell);
    c.put32(staffCell, staff);
    c.put_f64(doubles, 2.);
    c.put_f64(doubles + 8, 50.);
    c.put_f64(doubles + 16, 4503601774854144.);
    c.put_f64(doubles + 24, 4.);
    const float factors[]{1.2f, 1.05f, 160.f, 5000.f, 50.f, .5f};
    for (Word i = 0; i < std::size(factors); ++i) c.put_f32(weights + i * 4, factors[i]);
    c.put8(left + 14, a);
    c.put8(right + 14, b);
    c.put32(left, 1);
    c.put32(right, 2);
    return s;
}

void cardOrder() {
    for (int a : {-128, -1, 0, 1, 2, 3, 12, 127}) for (int b : {-1, 0, 2, 3, 12, 127}) {
        auto s = comparison(0x1044fba0, a, b);
        Cpu c(*s);
        c.put16(left + 20, 8);
        c.put16(right + 20, 8);
        const int order = a < 3 ? int(b >= 3) : b < 3 ? -1 : (a > b) - (a < b);
        auto after = suite.compare(*s, owner::rankByCards, {.repeat_unobserved = true});
        require(Cpu(*after).r(3) == Word(order), "Higher cards per appearance first");
    }
}

constexpr Word attributes = fixture + 0x8100;
void performanceOrder() {
    for (auto [entry, fn] : std::array<std::pair<Word, Rewrite>, 3>{{
             {0x1044f2b0, owner::rankFirst}, {0x1044f4d0, owner::rankSecond}, {0x1044f6f0, owner::rankThird}}}) {
        for (Word style = 0; style < 5; ++style) for (Word other = 0; other < 5; ++other) {
            auto s = comparison(entry, 25, 25);
            Cpu c(*s);
            for (Word n : {1, 2}) {
                const auto role = n == 1 ? style : other;
                const auto profile = attributes + n * 128;
                c.put32(staff + n * 112 + 20, role ? profile : 0);
                c.put8(profile + 21, role & 2 ? 15 : 14);
                c.put8(profile + 20, role >= 3 ? 15 : 14);
                for (Word at : {8, 10, 12}) c.put16((n == 1 ? left : right) + at, n == 1 ? 160 : 180);
                c.put16(profile + 4, 160);
            }
            const auto after = suite.compare(*s, fn, {.repeat_unobserved = true});
            const auto bonus = [](Word role) { return role & 2 ? 1.2 : role >= 3 ? 1.05 : 1.; };
            const bool ahead = (640. / 25 + 1.) * bonus(style) > (720. / 25 + 1.) * bonus(other);
            require(Cpu(*after).r(3) == (ahead ? Word(-1) : 1), "Role bonus and participation");
        }
    }
}

constexpr Word clubs = fixture + 0xa000;
void attackOrder() {
    for (auto [entry, fn] : std::array<std::pair<Word, Rewrite>, 2>{{
             {0x1044f970, owner::rankByClub}, {0x1044fc80, owner::rankByReputation}}}) {
        for (Word active = 0; active < 16; ++active) for (Word low = 0; low < 5; ++low) {
            auto s = comparison(entry, 15, 15);
            Cpu c(*s);
            for (Word n : {1, 2}) {
                const auto profile = attributes + n * 128, team = clubs + 584 * n;
                const Word row = n == 1 ? left : right, person = staff + n * 112;
                c.put32(person + 20, active & n ? profile : 0);
                c.put32(person + 36, active & (n << 2) ? team : 0);
                c.put16(profile + 4, n == 1 ? 160 : 100);
                c.put16(profile + 10, n == 1 ? 3000 : 9000);
                c.put16(team + 0x1ec, n == 1 ? 5000 : 7500);
                c.put8(person + 100, low == 1 || low == 4 ? 9 : 10);
                c.put8(person + 101, low == 2 || low == 4 ? 9 : 10);
                c.put8(person + 104, low == 3 || low == 4 ? 9 : 10);
                c.put16(row + 12, 12);
                c.put16(row + 16, 3 - n);
                c.put16(row + 18, n);
            }
            suite.compare(*s, fn, {.repeat_unobserved = true});
        }
    }
}

constexpr std::array<std::pair<Word, Rewrite>, 6> orders{{
    {0x1044f2b0, owner::rankFirst}, {0x1044f4d0, owner::rankSecond}, {0x1044f6f0, owner::rankThird},
    {0x1044f970, owner::rankByClub}, {0x1044fba0, owner::rankByCards}, {0x1044fc80, owner::rankByReputation}}};

void rankingEdges() {
    for (const auto& [entry, fn] : orders) {
        for (int a : {-128, 0, 2, 3, 127}) for (int b : {-1, 2, 3, 127}) {
            auto s = comparison(entry, a, b);
            auto after = suite.compare(*s, fn, {.repeat_unobserved = true});
            if (a < 3 || b < 3) {
                const int order = a < 3 ? int(b >= 3) : -1;
                require(Cpu(*after).r(3) == Word(order), "Less than three games sorts last");
            } else if (a == b) require(!Cpu(*after).r(3), "Matching records tie");
        }
        for (unsigned i = 0; i < 100; ++i) {
            const int a = 3 + random() % 125, b = 3 + random() % 125;
            auto s = comparison(entry, a, b);
            Cpu c(*s);
            for (Word n : {1, 2}) {
                const Word person = staff + n * 112, profile = attributes + n * 128, team = clubs + n * 584;
                c.put32(person + 20, random() % 4 ? profile : 0);
                c.put32(person + 36, random() % 4 ? team : 0);
                for (Word at : {100, 101, 104}) c.put8(person + at, random());
                c.put16(team + 0x1ec, random());
                c.put16(profile + 4, random());
                c.put16(profile + 10, random());
                c.put8(profile + 20, random());
                c.put8(profile + 21, random());
                for (Word at : {8, 10, 12, 16, 18, 20}) c.put16((n == 1 ? left : right) + at, random());
            }
            suite.compare(*s, fn, {.repeat_unobserved = true});
        }
        {
            auto s = comparison(entry, 4, 4);
            suite.compare(*s, fn, {.change = replace(left + 14, right + 12, 0x12340200)});
        }
        for (unsigned reg : {3, 4}) {
            auto s = comparison(entry, 3, 3);
            Cpu(*s).set(reg, 0xf0000000);
            suite.compare(*s, fn, {.fault = true, .repeat_unobserved = true});
        }
    }
}
