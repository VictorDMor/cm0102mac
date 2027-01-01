namespace registration {
using namespace owner;
constexpr Word to = clubs, from = clubs + 584, tier = fixture + 0x5000, previous = tier + 64,
               manager = tier + 128, totals = fixture + 0x6000, member = staff + 112,
               invalid = member + 112, exemptPlayer = invalid + 112, unrestricted = exemptPlayer + 112,
               accepted = 0x3eb50035;

struct Scenario {
    std::unique_ptr<State> s;
    Cpu c;
    Rewrite fn;
    Word slot = 0, primary = contracts, player = staff, other = from, club = to;
    bool counts = true, exempt = false;

    explicit Scenario(Word pc, Rewrite fn) : s(input(pc, random)), c(*s), fn(fn) {
        c.put32(object + 4, windows);
        c.put32(object + 12, nations);
        c.put32(toc - 0x7b40, cells + 20);
        c.put32(cells + 20, manager);
        c.put32(manager + 0xa4c, totals);
        c.put32(toc - 0x7be4, cells + 24);
        c.put32(cells + 24, 10);
        c.put32(invalid, 10);
        c.put32(member, 1);
        c.put32(exemptPlayer, 2);
        c.put32(unrestricted, 3);
        c.put32(from + 44, nations);
        c.put32(to + 44, nations);
        c.put32(to + 48, tier);
        c.put32(from + 48, previous);
        c.put32(tier, 1);
        c.put32(previous, 2);
        c.put16(tier + 24, 5);
        c.put16(previous + 24, 5);
        c.put8(contracts + 84, 1);
        c.put16(marked, 0x9876);
        for (Word i = 0; i < 3; ++i) c.put8(windows + 12 * i + 1, i);
        for (Int value : {-0x6780, -0x6738, -0x6808, -0x67f0}) c.put32(toc + value, cells + 28);
        for (Int value : {-0x673c, -0x680c, -0x67f4}) c.put32(toc + value, cells + 32);
        c.put32(cells + 28, 1);
        c.put32(cells + 32, 2);
    }

    Word answer(State& state, Word target, unsigned) {
        Cpu in(state);
        switch (target) {
        case 0x105c4d10:
            require(in.r(3) == object && in.r(4) == today && !in.u32(in.r(5)), "Window search arguments");
            if (slot < 3) in.put32(in.r(5), windows + 12 * slot);
            return 0x100 + (slot != 3);
        case 0x105c4a70:
            require(in.r(3) == object && in.r(4) == today, "Window test");
            return 0x100 + (in.r(5) == windows + 12 * slot);
        case 0x105c4230:
            require(in.r(3) == object && in.r(4) == club && in.r(5) == player && in.r(6) == other &&
                    in.r(7) == today && (in.r(8) == marked || !in.r(8)), "Base registration");
            return accepted;
        case 0x10082f20:
            require(in.r(3) == contracts && in.r(4) == player, "Primary contract");
            return primary;
        case 0x100cab10:
            require(in.r(4) == nations && in.r(5) == 1, "Nationality test");
            return 0x100 + (in.r(3) == player ? counts : in.r(3) != unrestricted && in.u32(in.r(3) + 12) != nations);
        case 0x100ca6a0:
            require(!in.r(4), "Exemption argument");
            return 0x100 + (in.r(3) == player ? exempt : in.r(3) == exemptPlayer);
        default: throw std::runtime_error(hex_address(target));
        }
    }
    Reply reply() {
        return [this](State& s, Word target, unsigned i) { return answer(s, target, i); };
    }
    void setup(Word reason) {
        c.set({{4, club}, {5, player}, {6, other}, {7, today}, {8, reason}});
    }
    void check(Word reason = 0) {
        setup(marked);
        auto out = suite.runCase(*s, fn, reply());
        Cpu in(*out);
        require(in.r(3) == (reason ? 0 : accepted) && in.u16(marked) == (reason ? reason : 0x9876),
                "Registration " + hex_address(s->pc) + " expected " + std::to_string(reason));
        if (reason) {
            setup(0);
            suite.runCase(*s, fn, reply());
        }
    }
    void probes() {
        setup(marked);
        slot = 0;
        // Mutate a saved register while the frame is live.
        auto out = suite.compare(*s, fn, {.reply = reply(), .on_write = replace(stack + 8, stack - 4, 0x713)});
        require(Cpu(*out).r(31) == 0x713, "Restore live saved register");
        c.set(1, missing);
        suite.compare(*s, fn, {.reply = reply(), .fault = true});
    }

    void limited(bool french) {
        slot = 1;
        const int maximum = french ? 1 : 2;
        for (int n : {maximum - 1, maximum, 127, 128, 255}) {
            c.put8(totals, n);
            const bool denied = std::int8_t(n) >= maximum;
            check(denied ? (french ? 16 : 14) : 0);
            if (french) {
                other = 0;
                c.put8(totals + 1, n);
                check(denied ? 15 : 0);
                other = from;
            }
        }
        c.put8(totals, maximum);
        slot = 0;
        check();
    }
    void belgian() {
        slot = 1;
        other = 0;
        check();
        other = from;
        c.put32(previous, 1);
        check();
        c.put32(previous, 3);
        check(9);
        c.put16(previous + 24, 6);
        check();
        c.put32(from + 48, 0);
        check(9);
        c.put32(from + 44, nations + 296);
        check();
        c.put32(from + 44, nations);
        c.put32(to + 48, 0);
        check();
        slot = 2;
        check(9);
        c.put32(to + 48, tier);
        c.put32(tier, 2);
        check(9);
        c.put32(tier, 1);
        check(9);
        c.put32(from + 44, nations + 296);
        check();
        other = 0;
        check();
    }
    void german() {
        slot = 1;
        check();
        c.put16(previous + 24, 4);
        check(9);
        c.put32(from + 48, 0);
        check(9);
        c.put32(to + 48, 0);
        check();
        c.put32(to + 48, tier);
        c.put32(tier, 2);
        c.put32(from + 44, nations + 296);
        check();
        c.put32(tier, 3);
        check(9);
        c.put32(to + 44, nations + 296);
        other = 0;
        check();
        club = 0;
        check();
    }
    void italian() {
        slot = 1;
        check();
        slot = 2;
        check();
        c.put8(contracts + 84, 0);
        check(9);
        primary = 0;
        check(9);
        other = 0;
        check();
    }

    void foreignPlayers(bool japanese, bool spanish) {
        slot = 0;
        player = 0;
        check();
        player = staff;
        counts = false;
        check();
        counts = true;
        if (!japanese) {
            exempt = true;
            check();
            exempt = false;
        }
        if (spanish) {
            check(21);
            c.put32(tier, 2);
            check(21);
            c.put32(tier, 3);
            check();
            c.put32(to + 48, 0);
            check(21);
            return;
        }
        c.put32(to + 152, invalid);
        c.put32(to + 156, unrestricted);
        if (!japanese) c.put32(to + 160, exemptPlayer);
        for (unsigned i = 0; i < 5; ++i) c.put32(to + 164 + i * 4, member);
        check(japanese ? 17 : 0);
        c.put32(to + 152 + 49 * 4, member);
        check(japanese ? 17 : 21);
        c.put32(to + 152 + 49 * 4, 0);
        c.put32(to + 164, 0);
        check();
        if (!japanese) {
            c.put32(tier, 2);
            check();
            c.put32(tier, 3);
            check(21);
            c.put32(to + 48, 0);
            check(21);
        }
    }
};

void check() {
    for (const auto& [pc, fn] : std::initializer_list<std::pair<Word, Rewrite>>{
             {0x105bd880, owner::registration<argentina>}, {0x105bddf0, owner::registration<belgium>},
             {0x105bf8c0, owner::registration<france>}, {0x105c0490, owner::registration<germany>},
             {0x105c1290, owner::registration<italy>}, {0x105c1ea0, owner::registration<japan>},
             {0x105c2bd0, owner::registration<portugal>}, {0x105c3c90, owner::registration<spain>}}) {
        Scenario t(pc, fn);
        t.slot = 3;
        t.check(9);
        t.slot = 0;
        if (fn == owner::registration<argentina> || fn == owner::registration<france>) {
            t.limited(fn == owner::registration<france>);
        } else if (fn == owner::registration<belgium> || fn == owner::registration<germany> ||
                   fn == owner::registration<italy>) {
            t.check();
            // Change the answers between the initial search and the separate checks.
            t.slot = 4;
            t.check(9);
            if (fn == owner::registration<belgium>) t.belgian();
            else if (fn == owner::registration<germany>) t.german();
            else t.italian();
        } else t.foreignPlayers(fn == owner::registration<japan>, fn == owner::registration<spain>);
        t.probes();
    }
}
} // namespace registration
