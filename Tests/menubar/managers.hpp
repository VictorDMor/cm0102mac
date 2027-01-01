namespace managers {
using namespace owner;
Reply list(Word n, bool locked = false, bool skip = false) {
    return [=](State& s, Word target, unsigned i) -> Word {
        Cpu c(s);
        if (target == 0x1073fd00) {
            c.put16(c.r(5), n);
            for (Word at = 0; at < 3; ++at) c.put32(c.r(4) + at * 4, staff + 400 * at);
            c.put32(c.r(4) + 12, 0);
        }
        if (target == 0x103557e0) return skip;
        if (target == 0x1073fdf0) return locked;
        return 0xa000 + i;
    };
}
void check() {
    auto s = lists::base(0x102a50e0);
    Cpu c(*s);
    c.set(4, cells + 112);
    c.put32(cells + 112, 7);
    c.put32(staff + 36, object);
    c.put32(staff + 400 + 32, object + 4);
    runCase(*s, managerMenu, list(1));
    runCase(*s, managerMenu, list(3, true, true));
    for (Word flags : {0u, 1u}) for (bool single : {false, true}) {
        c.set(5, flags);
        auto out = runCase(*s, managerMenu, list(4, single));
        require(Cpu(*out).u32(cells + 112) == 8 && Cpu(*out).r(3) == 1, "Manager menu position");
    }
    suite.compare(*s, managerMenu, {.reply = list(3), .change = replace(staff + 36, directory + 708, staff + 400)});
    c.set(4, missing);
    suite.compare(*s, managerMenu, {.reply = list(4), .fault = true});
}
} // namespace managers
