namespace status {
using namespace actions;
void buttons() {
    auto s = setup();
    Cpu c(*s);
    c.put8(session, 2);
    c.put32(config + 12, live);
    c.put32(live + 56, next);
    c.put8(next + 104, 1);
    for (Word before : {0u, 3u}) {
        c.put8(session + 220, before);
        runCase(*s, action, ReplySet{});
    }
    c.put8(next + 104, 2);
    require(Cpu(*runCase(*s, action, ReplySet{})).r(3) == Word(-11), "Leave live match");
    c.put8(next + 104, 8);
    runCase(*s, action, ReplySet{.single = 1});
    c.put8(session + 220, 1);
    c.put32(live + 56, 0);
    runCase(*s, action, ReplySet{});
    c.put32(config + 12, 0);
    for (Word before : {0u, 2u}) {
        c.put8(session + 220, before);
        runCase(*s, action, ReplySet{.remote = 1});
        runCase(*s, action, ReplySet{.remote = 1, .other = 1});
        c.put32(session + 4, live);
        runCase(*s, action, ReplySet{});
        c.put32(session + 4, 0);
    }
}
void clock() {
    auto s = setup();
    Cpu c(*s);
    c.put8(session, 2);
    c.put8(session + 220, 1);
    c.put32(live + 56, next);
    c.put32(next + 32, object);
    c.put32(next + 36, staff);
    c.put8(object + 571, -3);
    c.put8(staff + 571, 2);
    for (Word update : {0u, 1u}) {
        ReplySet responses{.tick = 20, .changed = update};
        c.put32(config + 12, 0);
        runCase(*s, action, responses);
        c.put32(config + 12, live);
        c.put32(session + 236, next);
        c.put8(flags + 3, 0);
        runCase(*s, action, responses);
        c.put8(flags + 3, 1);
        for (Word total : {0u, 1u, 3u, 8u}) {
            c.put32(live + 36, total);
            c.put32(live + 40, 1);
            runCase(*s, action, responses);
        }
        c.put8(session + 8, 1);
        c.put32(game + 4, 0x10000);
        runCase(*s, action, responses);
        c.put32(game + 4, 0);
        runCase(*s, action, responses);
        c.put8(session + 8, 0);
        c.put32(session + 236, 0);
    }
}
void alerts() {
    auto s = setup();
    Cpu c(*s);
    for (Word mode : {0u, 1u, 2u, 3u}) {
        c.put8(session + 224, mode);
        c.put8(dirty, 1);
        runCase(*s, action, ReplySet{.messages = 3});
        runCase(*s, action, ReplySet{});
        c.put8(dirty, 0);
        runCase(*s, action, ReplySet{});
        runCase(*s, action, ReplySet{.count = 2, .which = 2});
        runCase(*s, action, ReplySet{.count = 2, .which = 1});
    }
    c.put32(session + 228, 2);
    c.put32(session + 232, 2);
    for (Word value : {2u, 3u}) runCase(*s, action, ReplySet{.count = 2, .which = value});
    c.put8(dirty, 1);
    c.put8(session, 3);
    runCase(*s, action, ReplySet{.messages = 3, .count = 1});
    c.put32(config + 8, 0);
    c.put32(active + 4, 0);
    runCase(*s, action, ReplySet{});
    c.put16(active + 20, 1);
    runCase(*s, action, ReplySet{});
}
void check() {
    buttons();
    clock();
    alerts();
}
} // namespace status
