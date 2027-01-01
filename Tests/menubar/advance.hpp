namespace advance {
using namespace actions;
void limits(State& s, bool vacant = false) {
    Cpu c(s);
    c.put16(active, 0);
    ReplySet replies{.holiday = 1};
    replies.tick = 4000;
    replies.players = 2;
    for (Word route : {0u, 1u, 2u, 3u}) {
        if (route == 3) c.put16(active, 1);
        replies.space = route == 1 ? 24 : 25;
        replies.slots = route == 2 ? 1 : 2;
        if (vacant) c.put32(directory + 0x2c64, 0);
        const auto out = runCase(s, action, replies);
        require(Cpu(*out).r(3) == (route == 1 || route == 2 ? Word(-4) : Word(-5)), "Continue disk guard");
    }
}
void check() {
    {
        auto s = setup(-1);
        Cpu c(*s);
        c.put8(session + 245, 1);
        c.put32(active + 40, 5);
        for (Word elapsed : {0u, 1u, 5u, 6u}) {
            auto out = runCase(*s, action, ReplySet{.now = 5 + elapsed});
            require(Cpu(*out).u8(session + 245) == (elapsed <= 5), "Five-second countdown");
        }
        c.put32(active + 40, 0);
        runCase(*s, action, ReplySet{.news = 1});
        c.put16(active + 20, 1);
        runCase(*s, action, ReplySet{.news = 1});
        limits(*s);
    }
    {
        auto s = setup(-1);
        Cpu c(*s);
        runCase(*s, action, ReplySet{.owner = 0});
        runCase(*s, action, ReplySet{.single = 1});
        runCase(*s, action, ReplySet{.holiday = 1});
        limits(*s);
        const ReplySet pause{.tick = 150, .holiday = 1};
        require(Cpu(*runCase(*s, action, pause)).r(3) == Word(-5), "Native holiday delay");
        auto classic = runCase(*s, action, [pause](State& state, Word callee, unsigned i) {
            replay_session_ui(state).legacy = true;
            return pause(state, callee, i);
        });
        require(Cpu(*classic).r(3) == 77, "Recorded session holiday delay");
        c.set(3, 0);
        runCase(*s, action, ReplySet{.holiday = 1});
        c.put8(directory + 0x2c5f, 1);
        runCase(*s, action, ReplySet{});
    }
    {
        auto s = setup(-1);
        Cpu c(*s);
        c.put32(active + 4, 0);
        runCase(*s, action, ReplySet{});
        c.put8(flags + 5, 1);
        c.put8(flags + 6, 1);
        runCase(*s, action, ReplySet{});
        c.put8(flags + 6, 0);
        c.put32(directory + 0x2c64, 1);
        runCase(*s, action, ReplySet{.players = 1});
        runCase(*s, action, ReplySet{.players = 2});
        c.put16(active, 1);
        runCase(*s, action, ReplySet{.players = 2});
        limits(*s, true);
    }
}
} // namespace advance
