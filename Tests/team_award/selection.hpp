constexpr Word staff = fixture + 0x3000, club = fixture + 0x7000, manager = fixture + 0x7800,
               profile = fixture + 0x8000, names = fixture + 0x8800, slot = fixture + 0x9000;
constexpr Word candidate = staff + 112, rows = award + 84;
constexpr Word place(Word i) { return rows + i * 28; }

struct Vote {
    Word role = 0, number = 11, naming = 7, bench = 3, count = 0, incumbent = 0x204;

    auto state() const {
        auto s = input(0x1044aca0);
        Cpu c(*s);
        c.put32(toc - 0x7be0, slot);
        c.put32(toc - 0x7a98, slot + 4);
        c.put32(slot, staff);
        c.put32(slot + 4, manager);
        c.put32(club, 314);
        c.put8(award + 0x298, bench);
        c.put8(award + 0x294, count);
        c.set({{4, candidate}, {5, club}, {7, role}});
        c.set_f(1, 8.5);
        c.set_f(31, -1234.5);
        for (Word i = 0; i < 20; ++i) {
            const Word player = staff + (i + 1) * 112;
            c.put32(player, i + 1);
            c.put32(player + 20, profile + 64 * (i + 1));
            c.put32(place(i), Word(-1));
            c.put16(award + 42 + i * 2, i ? 0x204 : 1);
            c.put32(place(i) + 20, 0xc0dabbaa + i);
        }
        for (Word i = 0; i < 3; ++i) {
            const auto at = names + 64 * i;
            c.put32(candidate + 40 + 4 * i, (naming & (1u << i)) ? at : 0);
            c.put32(at + 32, 300 + i);
        }
        return s;
    }

    Word reply(State& s, Word target, unsigned) const {
        Cpu c(s);
        switch (target) {
        case 0x10117490:
            require(c.r(3) >= profile && c.r(3) < names, "Current player attributes");
            return c.r(3) == profile + 64 ? 1 : incumbent;
        case 0x1044b0e0:
            require(c.r(3) == award, "Expand role");
            if (c.u16(c.r(4)) == 0x202) c.put16(c.r(4), 0x206);
            return 0;
        case 0x104ae570:
            require(c.r(3) == manager && c.r(4) == club && !c.r(5), "Squad number policy");
            return number != 0;
        case 0x104add10:
            require(c.r(3) == manager && c.r(4) == candidate && c.r(5) == club, "Find shirt number");
            return 0xabcdef00 | (number & 255);
        default:
            require(target == 0x10775540 && c.r(3) == Word(std::int8_t(number)), "Signed shirt number");
            return std::abs(std::int32_t(c.r(3)));
        }
    }

    auto run(auto seed, unsigned stops = 0) const {
        auto s = state();
        Cpu c(*s);
        seed(c);
        const Reply service = [&](State& s, Word target, unsigned n) { return reply(s, target, n); };
        auto result = suite.compare(*s, owner::nominate, {.reply = service, .repeat_unobserved = true});
        for (unsigned stop = 1; stop <= stops; ++stop)
            suite.compare(*s, owner::nominate, {.reply = service, .stop_at = stop});
        return result;
    }
};

void nominations() {
    constexpr auto unchanged = [](Cpu&) {};
    for (Word missing : {0, 1, 2}) {
        auto skip = Vote{.count = 14}.run([&](Cpu& c) {
            if (missing == 0) c.set(4, 0);
            if (missing == 1) c.put32(candidate + 20, 0);
            if (missing == 2) c.set(5, 0);
        });
        require(Cpu(*skip).r(3) == 1, "Invalid candidate returns existing completion");
    }
    for (double score : {1., 8.5, 9., std::numeric_limits<double>::quiet_NaN()}) {
        auto duplicate = Vote{.count = 1}.run([&](Cpu& c) {
            c.set_f(1, score);
            c.put32(place(1), 1);
            c.put32(place(1) + 16, 201);
            c.put8(place(1) + 20, 47);
            c.put_f32(place(1) + 24, 8.5);
        });
        Cpu c(*duplicate);
        require(c.u8(award + 0x294) == 1 && c.u32(place(1) + 16) == 201 && c.u8(place(1) + 20) == 47 &&
                    c.f32(place(1) + 24) == (score > 8.5 ? 9 : 8.5), "Repeated player keeps first club and shirt");
    }
    for (Word bits : {0, 2, 5, 7}) {
        auto selected = Vote{.naming = bits, .count = 13}.run(unchanged, bits ? 0 : 5);
        Cpu c(*selected);
        require(c.r(3) == 1 && c.u32(rows) == 1 && c.u32(rows + 16) == 314 && c.u8(rows + 20) == 11 &&
                    c.f32(rows + 24) == 8.5, "Direct vacancy");
        for (Word j = 0; j < 3; ++j)
            require(c.u32(rows + 4 + j * 4) == ((bits & (1u << j)) ? 300 + j : Word(-1)), "Name key");
    }
    auto sweep = Vote{.role = 0x202, .number = 0}.run(unchanged);
    require(Cpu(*sweep).u32(place(1)) == 1 && !Cpu(*sweep).u8(place(1) + 20), "Vacant defender");
    auto reject = Vote{.role = 0x210}.run(unchanged);
    require(!Cpu(*reject).u8(award + 0x294), "No compatible place");
    const auto goalkeeper = [](Cpu& c) {
        c.put32(rows, 2);
        for (Word j : {4, 8, 12, 16}) c.put32(rows + j, 1001 + j);
        c.put8(rows + 20, 99);
        c.put_f32(rows + 24, 7.75);
        c.put16(award + 44, 0x210);
    };
    for (Word bits : {0, 7}) {
        auto moved = Vote{.role = 1, .number = 249, .naming = bits, .count = 1}.run(goalkeeper, bits ? 0 : 6);
        Cpu c(*moved);
        require(!c.r(3) && c.u8(award + 0x294) == 2 && c.u32(rows) == 1 && c.u8(rows + 20) == 7 &&
                    c.u32(place(2)) == 2 && c.u32(place(2) + 20) == 0x63dabbac && c.f32(place(2) + 24) == 7.75,
                "Move one incumbent without copying padding");
    }
    auto full = Vote{.role = 1, .count = 2, .incumbent = 1}.run([&](Cpu& c) {
        goalkeeper(c);
        c.put32(place(1), 3);
    });
    require(Cpu(*full).u32(rows) == 2 && Cpu(*full).u8(award + 0x294) == 2, "No relocation available");
    auto shortList = Vote{.bench = 245}.run(unchanged);
    require(Cpu(*shortList).r(3) == 1, "Zero signed capacity");
}
