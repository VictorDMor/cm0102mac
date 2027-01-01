namespace answers {
using namespace actions;
constexpr Word roster = game + 3072;
struct ReplyOptions {
    ReplySet reply = {};
    Word people = 1, enabled = 0, secondModal = 0;
    bool leaveLocal = false;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x1029a680: return 0;
        case 0x1073e9b0: return people;
        case 0x10149df0:
        case 0x101481d0:
        case 0x101484b0: return enabled;
        case 0x1014a1a0: return roster;
        case 0x10744020:
            if (c.lr() == 0x102a696c || c.lr() == 0x102a6b80) return secondModal;
            if (leaveLocal) c.put16(active, 1);
            break;
        }
        return reply(s, target, n);
    }
};
auto question(Word code, Word answer) {
    auto s = setup();
    Cpu c(*s);
    c.put8(directory + 0x2c5f, 1);
    c.put32(pending, code);
    c.put32(pending + 4, answer);
    c.put32(toc - 0x6434, flags + 7);
    c.put32(toc - 0x7b40, config + 20);
    c.put32(config + 20, game);
    c.put32(game + 0x988, object);
    return s;
}
void holidays() {
    auto s = question(8, 0);
    Cpu c(*s);
    runCase(*s, action, ReplyOptions{});
    c.put32(pending + 4, 0x102);
    runCase(*s, action, ReplyOptions{});
    c.put32(staff + 36, object);
    runCase(*s, action, ReplyOptions{});
    c.put16(active, 1);
    runCase(*s, action, ReplyOptions{.people = 2});
    runCase(*s, action, ReplyOptions{});
    c.put32(staff + 36, 0);
    c.put32(staff + 32, object);
    runCase(*s, action, ReplyOptions{});
    c.put32(staff + 32, 0);
    runCase(*s, action, ReplyOptions{});
    for (Word i : {9, 42, 10, 68}) {
        c.put32(pending, i);
        for (Word answer : {1, 2}) {
            c.put32(pending + 4, answer);
            runCase(*s, action, ReplyOptions{});
        }
        if (i == 42) {
            c.put32(staff + 36, object);
            c.put32(staff + 112 + 36, object + 4);
            for (Word slot = 0; slot < 16; ++slot) c.put32(roster + slot * 8, slot < 2 ? slot : ~0u);
            runCase(*s, action, ReplyOptions{});
        }
        runCase(*s, action, ReplyOptions{.enabled = 1});
    }
}
void save() {
    for (Word i : {7, 58, 62, 55}) {
        auto s = question(i, 0);
        Cpu c(*s);
        runCase(*s, action, ReplyOptions{});
        c.put32(pending + 4, object);
        runCase(*s, action, ReplyOptions{.reply = {.written = 1}});
        if (i != 58) continue;
        runCase(*s, action, ReplyOptions{.reply = {.modal = 1}});
        runCase(*s, action, ReplyOptions{});
        c.put8(flags, 1);
        runCase(*s, action, ReplyOptions{});
        c.put8(flags, 0);
        c.put8(flags + 1, 1);
        runCase(*s, action, ReplyOptions{});
    }
}
// The same marker drives the interval and the later exit prompt.
// A failed attempt advances it too. Preserve this until recovery policy
// is decided independently of the reconstruction.
void failedSaveThenQuit() {
    const auto exitAfter = [](State& state, bool pathExpected) {
        Cpu c(state);
        state.pc = 0x102a54b0;
        c.set_lr(return_sentinel);
        c.set(3, 0);
        c.put32(pending, 11);
        c.put32(pending + 4, 2);
        bool path = false, exit = false;
        runCase(state, action, [&](State& s, Word target, unsigned n) {
            if (target == 0x100edf20) path = true;
            if (target == 0x1076f7d0) exit = true;
            return ReplyOptions{}(s, target, n);
        });
        require(path == pathExpected && exit != path, "Exit after failed save");
    };
    auto s = question(7, object);
    Cpu c(*s);
    c.put8(session, 2);
    c.put8(flags + 2, 1);
    c.put16(date + 16, 59);
    c.put16(date + 18, 2002);
    auto failed = runCase(*s, action, ReplyOptions{});
    Cpu result(*failed);
    require(result.u16(date + 16) == 60 && result.u8(flags + 2) && !result.u8(flags + 7),
            "Failed save still publishes today's date");
    exitAfter(*s, true);
    exitAfter(*failed, false);
    result.put8(flags + 7, 1);
    exitAfter(*failed, true);
}
void quit(Word which) {
    auto s = question(which, 0);
    Cpu c(*s);
    runCase(*s, action, ReplyOptions{});
    c.put32(pending + 4, 2);
    if (which == 11) {
        c.put16(fallback, 0x402);
        c.put16(active, 1);
        runCase(*s, action, ReplyOptions{});
        c.put16(active, 0);
    }
    runCase(*s, action, ReplyOptions{.reply = {.owner = 0}});
    runCase(*s, action, ReplyOptions{.reply = {.modal = 1}});
    runCase(*s, action, ReplyOptions{});
    c.put8(session, 2);
    runCase(*s, action, ReplyOptions{.leaveLocal = true});
    runCase(*s, action, ReplyOptions{.reply = {.lock = 1}});
    runCase(*s, action, ReplyOptions{.secondModal = 1});
    runCase(*s, action, ReplyOptions{});
    c.put8(flags + 2, 1);
    for (Word year : {2001, 2003, 2002}) {
        c.put16(date + 18, year);
        runCase(*s, action, ReplyOptions{});
    }
    for (Word day : {59, 61, 60}) {
        c.put16(date + 16, day);
        runCase(*s, action, ReplyOptions{});
    }
    c.put8(flags + 7, 1);
    runCase(*s, action, ReplyOptions{});
}
void check() {
    holidays();
    save();
    failedSaveThenQuit();
    quit(61);
    quit(11);
}
} // namespace answers
