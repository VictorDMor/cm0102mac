namespace domestic {
using namespace owner;
constexpr Word pool = fixture + 0x5800, output = fixture + 0x5400;
struct Scenario {
    std::unique_ptr<State> s;
    Cpu c;
    Rewrite fn;
    Word slot = 3, month = 4, startYear = 2001, endYear = 2001;
    int start = 10, end = 110;

    Scenario(Word pc, Rewrite fn, int source) : s(input(pc, random)), c(*s), fn(fn) {
        c.set({{4, clubs}, {5, staff}, {6, output}, {7, today}, {8, 0x100}});
        c.put32(toc + source, pool);
        c.put32(object + 4, windows);
        c.put32(object + 12, nations + 296);
        c.put32(staff + 36, clubs);
        c.put32(clubs + 44, nations + 296);
        c.put32(cells + 24, 1);
        for (int key : {-0x7a00, -0x7574, -0x7af4, -0x7a14}) c.put32(toc + key, cells + 24);
        c.put16(today, 60);
        c.put16(today + 2, 2001);
    }
    Word answer(State& state, Word target, unsigned i) {
        Cpu in(state);
        switch (target) {
        case 0x105c4d10:
            require(in.r(3) == object && in.r(4) == today && in.r(5) == 0, "Use supplied date or today");
            return 0x100 + (slot < 3);
        case 0x105c4a70:
            require(in.r(3) == object && in.r(4) == today, "Italian transfer period");
            return 0x100 + (in.r(5) == windows + 12 * slot);
        case 0x10718360:
            require(in.r(3) == today, "Italian month");
            return month;
        case 0x107156f0:
            require(in.r(4) == (i == 1 ? 18u : 15u) && in.r(5) == (i == 1 ? 7u : 10u) && in.r(6) == 2001 &&
                    in.r(7) == Word(-1), "Finnish boundaries");
            in.put16(in.r(3), i == 1 ? start : end);
            in.put16(in.r(3) + 2, i == 1 ? startYear : endYear);
            return in.r(3);
        case 0x10168a00:
            require(in.r(3) == nations + 296 && in.r(5) == 100, "Country reference");
            in.put32(in.r(4), 0x10203000 + in.r(6));
            return in.r(4);
        case 0x10727890:
            require(in.r(3) == output && in.r(4) >= pool && in.r(4) < pool + 1024, "Localized refusal");
            in.put32(output, in.r(4));
            return output;
        default: throw std::runtime_error(hex_address(target));
        }
    }
    Reply reply() {
        return [this](State& state, Word target, unsigned i) { return answer(state, target, i); };
    }
    Word check(bool allowed) {
        auto out = suite.runCase(*s, fn, reply());
        Cpu got(*out);
        require(got.r(3) == allowed && bool(got.u32(output)) == (!allowed && c.r(6)), "Domestic transfer " + hex_address(s->pc));
        return got.u32(output);
    }
    void exercise() {
        const bool finnish = fn == domesticTransfer<finland>;
        const Word current = check(false);
        c.set(4, clubs + 584);
        require(check(false) != current, "Different wording for another team");
        if (!finnish) c.set(7, 0);
        c.set(6, 0);
        check(false);
        c.set(6, output);
        if (finnish) {
            startYear = 2002;
            check(true);
            startYear = 2000;
            check(false);
            startYear = 2001;
            endYear = 2000;
            check(true);
            endYear = 2002;
            check(false);
            endYear = 2001;
            c.put16(today, start);
            check(true);
            c.put16(today, end);
            check(true);
            c.put16(today, 60);
        } else if (fn == domesticTransfer<germany>) {
            c.put32(staff + 36, 0);
            check(false);
            c.put32(staff + 36, clubs);
            c.put32(clubs + 44, 0);
            check(false);
            c.put32(clubs + 44, nations);
            check(true);
            c.put32(clubs + 44, nations + 296);
            c.set(8, 0x180);
            check(true);
            c.set(8, 0);
        } else {
            if (fn == domesticTransfer<italy>) {
                c.set(8, 0x101);
                check(false);
                month = 5;
                check(true);
                c.set(8, 0);
                slot = 1;
                check(true);
            }
            slot = 0;
            check(true);
            slot = 3;
        }
        auto edited = suite.compare(*s, fn, {.reply = reply(), .change = replace(staff + 36, staff + 36, clubs + 584)});
        require(Cpu(*edited).r(3) == 0, "Live employer");
        c.set(5, missing);
        suite.compare(*s, fn, {.reply = reply(), .fault = true});
    }
};
void check() {
    Scenario(0x106bd430, domesticTransfer<finland>, -0x4140).exercise();
    Scenario(0x105c0210, domesticTransfer<france>, -0x4358).exercise();
    Scenario(0x105c0850, domesticTransfer<germany>, -0x4354).exercise();
    Scenario(0x106bdec0, domesticTransfer<ireland>, -0x4138).exercise();
    Scenario(0x105c1800, domesticTransfer<italy>, -0x434c).exercise();
}
} // namespace domestic
