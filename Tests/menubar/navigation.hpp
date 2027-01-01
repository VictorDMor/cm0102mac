namespace navigation {
using namespace actions;
struct Route {
    ReplySet reply = {};
    Word back = 0, member = 0, first = 1, second = 1, enabled = 0;
    Word operator()(State& s, Word target, unsigned n) const {
        switch (target) {
        case 0x1029a680: return 0;
        case 0x1073eb00:
        case 0x1073ea20: return back;
        case 0x1073fd60: return member;
        case 0x103101b0: return Cpu(s).r(4) == 1 ? first : second;
        case 0x101481d0:
        case 0x101484b0: return enabled;
        }
        return reply(s, target, n);
    }
};
auto menu(Word code, Word event = 0) {
    auto s = setup(event, code);
    Cpu c(*s);
    c.put32(staff + 36, object);
    c.put32(staff + 32, object + 1024);
    c.put32(item, staff);
    c.put32(toc - 0x79f0, config + 4);
    c.put32(toc - 0x7b1c, config + 4);
    c.put32(config + 12, live);
    c.put32(live + 56, next);
    c.put32(next + 100, object + 2024);
    return s;
}
void commands() {
    for (int code : {-2, -3, 0x3e8, 0x418, 0x42e, 0x41e, 0x425, 0x433, 0x41d, 0x3f2, 0x41c, 0x420,
                     0x41f, 0x434, 0x3e9, 0x3eb, 0x415, 0x3ec, 0x3ef, 0x3f0, 0x42d, 0x414, 0x3f3, 0x40c,
                     0x3f4, 0x3f5, 0x3f6, 0x3f7, 0x3f8, 0x3f9, 0x3fa, 0x429, 0x3fd, 0x3fe, 0x3fb, 0x3fc,
                     0x421, 0x431, 0x42a, 0x42b, 0x42c, 0x42f, 0x402, 0}) {
        for (Word event : {0u, ~0u}) {
            auto s = menu(code, event);
            auto out = runCase(*s, action, Route{});
            if (code == 0x3e8) require(Cpu(*out).r(3) == Word(-5), "Continue");
            if (code == -2 || code == -3) {
                require(Cpu(*out).r(3) == Word(code), "History command");
                runCase(*s, action, Route{.back = 1});
            }
        }
    }
}
void continueGame() {
    auto s = menu(0x3e8);
    Cpu c(*s);
    for (Route r : {Route{.reply = {.space = 24}}, Route{.reply = {.slots = 1}},
                    Route{.reply = {.news = 1}}})
        require(Cpu(*runCase(*s, action, r)).r(3) == Word(-4), "Pending before continue");
    c.put16(active + 20, 1);
    c.put16(active, 1);
    require(Cpu(*runCase(*s, action, Route{.reply = {.news = 1, .space = 0, .slots = 0}})).r(3) ==
                Word(-5), "Remote continue");
}
void manager() {
    for (Word code : {0x425, 0x433}) runCase(*menu(code), action, Route{.enabled = 1});
    runCase(*menu(0x434), action, Route{.first = 0});
    runCase(*menu(0x434), action, Route{.second = 0});
    for (Word code : {0x3f0, 0x3fd}) {
        auto s = menu(code);
        Cpu c(*s);
        const Route choose{.reply = {.holiday = 1}, .member = 1};
        runCase(*s, action, choose);
        c.put32(staff + 36, 0);
        runCase(*s, action, choose);
        c.put32(staff + 32, 0);
        runCase(*s, action, choose);
        runCase(*s, action, Route{.reply = {.single = 1}});
    }
    // An absent screen is reported as flagged. With no control the
    // manager pointer is zero even though a fallback command was found.
    suite.compare(*menu(0x3fd, -1), action, {.reply = Route{.member = 1}, .fault = true});
    suite.compare(*menu(0x3fd), action, {.reply = Route{.reply = {.owner = 0}}, .fault = true});
    auto s = menu(0x3fb);
    Cpu(*s).put32(active + 4, 0);
    runCase(*s, action, Route{});
}
void saving() {
    for (Word code : {0x3fe, 0x402, 0x42b}) {
        auto s = menu(code);
        Cpu c(*s);
        c.put16(fallback, 0);
        runCase(*s, action, Route{});
        if (code == 0x42b) continue;
        runCase(*s, action, Route{.reply = {.modal = 1}});
        runCase(*s, action, Route{.reply = {.lock = 1}});
        c.put16(active, 1);
        runCase(*s, action, Route{});
    }
}
void check() {
    commands();
    continueGame();
    manager();
    saving();
}
} // namespace navigation
