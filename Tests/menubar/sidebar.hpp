namespace sidebar {
using namespace actions;
constexpr Word font = config + 64, unlocked = flags + 17;
auto menu(Word mode) {
    auto s = setup();
    s->pc = 0x102a1070;
    Cpu c(*s);
    c.set({{3, mode}, {4, 0}});
    c.put32(toc - 0x740c, font);
    c.put32(toc - 0x79e4, unlocked);
    c.put32(toc - 0x63b4, object);
    c.put8(flags + 5, 1);
    c.put32(session + 236, live);
    c.put32(live + 32, object);
    c.put32(live + 36, object + 1024);
    c.put32(live + 96, next);
    c.put16(next + 78, -4);
    return s;
}
struct Responses {
    ReplySet reply = {};
    Word allowed = 1, back = 0, forward = 0;
    Word special = 0, eligible = 1, enabled = 1, hidden = 0, related = 0, players = 1, extra = 0;
    bool inspect = false;
    Word operator()(State& s, Word target, unsigned index) const {
        Cpu c(s);
        switch (target) {
        case 0x100ce250: return special;
        case 0x100d12d0: return eligible;
        case 0x100ce320: return related;
        case 0x101484b0:
            if (c.r(5)) c.put8(c.r(5), hidden);
            return enabled;
        case 0x101481d0: return enabled;
        case 0x1073e9b0: return players;
        case 0x10746340: return extra;
        case 0x10719740:
            if (inspect && c.lr() == 0x102a3000)
                require(c.u32(c.sp() + 92) == staff + 15 * 112, "Only the other manager is listed");
            break;
        case 0x103554f0: return allowed;
        case 0x1073eb00: return back;
        case 0x1073ea20: return forward;
        }
        return reply(s, target, index);
    }
};
void home() {
    auto s = menu(1);
    Cpu c(*s);
    c.put32(font, -1);
    runCase(*s, buildSidebar, Responses{.reply = {.modal = 1}});
    c.put8(flags + 5, 0);
    runCase(*s, buildSidebar, Responses{});
    c.put8(flags + 5, 1);
    runCase(*s, buildSidebar, Responses{.reply = {.owner = 0}});
    c.put8(unlocked, 1);
    runCase(*s, buildSidebar, Responses{.allowed = 0});
    runCase(*s, buildSidebar, Responses{.reply = {.lock = 1}});
    c.put32(config + 108, 1);
    runCase(*s, buildSidebar, Responses{});
    c.put32(config + 108, 0);
    c.put32(directory + 0x2c64, 1);
    c.put8(object + 40, 1);
    runCase(*s, buildSidebar, Responses{});
    c.put8(object + 40, 0);
    for (Word value : {0, 1}) {
        c.put8(object + 50, value);
        runCase(*s, buildSidebar, Responses{});
    }
    c.put32(active + 4, 0);
    runCase(*s, buildSidebar, Responses{});
}
void alerts() {
    auto s = menu(1);
    Cpu c(*s);
    c.put32(session + 12, 0);
    for (Word option : {0, 0x20000}) {
        c.put32(game + 4, option);
        const auto want = [&](Word state, ReplySet reply) {
            auto result = runCase(*s, buildSidebar, Responses{reply});
            Cpu out(*result);
            require(out.u8(session + 224) == state && out.u32(session + 12) == 1001, "Alert priority and timer");
        };
        c.put8(dirty, 1);
        want(1, {.messages = 1, .count = 1});
        want(2, {.count = 1});
        c.put8(dirty, 0);
        want(3, {.count = 2, .which = 2});
        want(3, {.count = 2, .which = 3});
        want(0, {.holiday = 1});
    }
    c.put32(config + 8, 0);
    runCase(*s, buildSidebar, Responses{});
    c.put16(active + 20, 1);
    runCase(*s, buildSidebar, Responses{.reply = {.messages = 1, .count = 1}});
    auto gameView = menu(3);
    Cpu(*gameView).put32(font, -1);
    Cpu(*gameView).put8(dirty, 1);
    auto result = runCase(*gameView, buildSidebar, Responses{.reply = {.messages = 1, .count = 2}});
    require(!Cpu(*result).u8(session + 224), "Match hides alerts");
}
void career() {
    auto s = menu(2);
    Cpu c(*s);
    auto test = [&](Responses r = {}) { runCase(*s, buildSidebar, r); };
    test();
    c.put32(font, -1);
    c.put32(game + 4, 0x10000);
    test({.reply = {.single = 1}});
    test({.reply = {.lock = 1}});
    test({.reply = {.remote = 1}});
    test({.reply = {.remote = 1, .other = 1}});
    c.set(4, 1);
    test();
    c.set(4, 0);
    c.put8(session + 8, 1);
    test();
    c.put32(config + 12, live + 2000);
    c.put8(flags + 3, 1);
    test();
    c.put32(live + 2036, 4);
    for (Word done : {3, 4}) {
        c.put32(live + 2040, done);
        test();
    }
    c.put32(live + 2040, 3);
    c.put8(flags + 3, 0);
    test();
    c.put32(live + 2056, next);
    test();
    c.put32(directory + 0x2c64, 1);
    test();
    c.put32(session + 236, 0);
    test();
    for (Word state : {2, 8}) {
        c.put8(next + 104, state);
        test();
    }
    test({.reply = {.holiday = 1}});
    c.put32(active + 40, -1);
    test();
    c.put32(active + 40, 6);
    test();
    c.put8(session + 220, 3);
    test();
    c.set(3, 4);
    test();
    c.put8(session, 2);
    test();
    test({.back = 1});
    test({.back = 1, .forward = 1});
}
void personal() {
    auto s = menu(2);
    Cpu c(*s);
    constexpr Word association = next + 256, table = next + 512;
    c.put32(config + 16, staff - 84 * 112);
    c.put8(staff + 107, 1);
    c.put8(staff + 15 * 112 + 107, 1);
    c.put32(staff + 32, object);
    c.put32(staff + 36, object + 1024);
    c.put32(object + 44, association);
    c.put32(association + 104, 3);
    c.put32(toc - 0x7a64, config + 72);
    c.put32(config + 72, table);
    c.put32(table + 56, table + 80);
    const ReplySet two{.which = 2};
    runCase(*s, buildSidebar, Responses{.reply = two, .related = object + 2048, .inspect = true});
    c.put32(session + 236, 0);
    c.put8(table + 83, 1);
    runCase(*s, buildSidebar, Responses{.reply = two, .enabled = 0});
    c.put16(active + 20, 1);
    runCase(*s, buildSidebar, Responses{.reply = two, .eligible = 0, .enabled = 0, .hidden = 1});
    c.put16(active + 20, 0);
    c.put32(directory + 0x2c64, 1);
    c.put32(active + 40, 7);
    auto result = runCase(*s, buildSidebar, Responses{.reply = two, .special = 1});
    require(Cpu(*result).u8(session + 245) && Cpu(*result).u32(session + 248) == 3, "Three seconds elapsed");
    c.put32(active + 40, 5);
    result = runCase(*s, buildSidebar, Responses{.reply = two});
    require(Cpu(*result).u8(session + 245) && Cpu(*result).u32(session + 248) == 5, "Expired countdown");
    c.put32(staff + 32, 0);
    c.put32(staff + 36, 0);
    runCase(*s, buildSidebar, Responses{.reply = {.which = 1}});
    for (Word count : {1, 2})
        runCase(*s, buildSidebar, Responses{.reply = {.which = 1, .holiday = 1}, .players = count});
    runCase(*s, buildSidebar, Responses{.reply = {.lock = 1, .which = 1}});
    c.put32(active + 4, 0);
    runCase(*s, buildSidebar, Responses{.reply = two});
}
void options() {
    auto s = menu(2);
    Cpu c(*s);
    c.put32(directory + 0x2c64, 1);
    c.put8(object + 40, 0);
    c.put8(object + 50, 0);
    runCase(*s, buildSidebar, Responses{.allowed = 0});
    c.put32(config + 108, 1);
    c.put8(object + 50, 1);
    runCase(*s, buildSidebar, Responses{.reply = {.modal = 1}});
    for (Word kind : {0, 1, 2}) {
        c.put8(game + 8, kind);
        runCase(*s, buildSidebar, Responses{.extra = 1});
    }
    c.put8(game + 8, 1);
    c.put16(active, 1);
    runCase(*s, buildSidebar, Responses{.extra = 1});
    c.put16(active + 20, 1);
    runCase(*s, buildSidebar, Responses{});
}
std::set<Word> resized;
void checkLayout(State& s, Word pc, bool replaced) {
    require(replaced, "Missed adaptive instruction");
    resized.insert(pc);
    Cpu c(s);
    if (pc == 0x102a1188) require(c.r(7) == 899, "Sidebar background height");
    else if (pc < 0x102a4b00) require(c.r(7) == 890, "Sidebar grid height");
    else if (pc == 0x102a4b6c || pc == 0x102a4bec || pc == 0x102a4ce8 || pc == 0x102a4d68 ||
             pc == 0x102a4e70 || pc == 0x102a4eec || pc == 0x102a4f8c || pc == 0x102a5004)
        require(c.r(6) == 850, "Alert top");
    else require(c.r(8) == 890, "Alert bottom");
}
void adaptive() {
    Scope<GuiCanvas(const State&)> canvas(adaptive_gui_canvas_probe, [](const State&) { return GuiCanvas{1440, 900}; });
    Scope<void(State&, Word, bool)> probe(adaptive_gui_instruction_probe, checkLayout);
    runCase(*menu(2), buildSidebar, Responses{});
    alerts();
    require(resized.size() == 21, "Incomplete sidebar layout coverage");
}
void check() {
    auto s = menu(1);
    Cpu c(*s);
    runCase(*s, buildSidebar, Responses{});
    suite.compare(*s, buildSidebar, {.reply = Responses{}, .change = replace(toc - 0x740c, font, -1)});
    career();
    personal();
    options();
    home();
    alerts();
    adaptive();
    runCase(*menu(3), buildSidebar, Responses{});
    c.set(3, 0);
    runCase(*s, buildSidebar, Responses{});
    c.set(3, 1);
    c.put32(toc - 0x740c, missing);
    suite.compare(*s, buildSidebar, {.reply = Responses{}, .fault = true});
}
} // namespace sidebar
