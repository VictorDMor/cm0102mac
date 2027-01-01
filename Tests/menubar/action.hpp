namespace actions {
using namespace chat;
constexpr Word command = shortcuts::link, item = shortcuts::payload, session = sessions,
               config = cells + 768, game = fixture + 0x5000, flags = cells + 1280, date = flags + 32,
               live = game + 1024, next = live + 512, active = directory + 704, pending = fallback + 2;
auto setup(Word event = 0, Word code = 0) {
    auto s = start(0x102a54b0);
    Cpu c(*s);
    c.set(3, event);
    c.put32(command, code);
    c.put32(item, object);
    c.put16(fallback, code);
    c.put32(toc - 0x7ac8, config);
    c.put32(config, game);
    c.put32(toc - 0x7a54, config + 4);
    c.put32(config + 4, config + 100);
    c.put32(toc - 0x7bf0, config + 8);
    c.put32(config + 8, config + 120);
    c.put32(toc - 0x7420, config + 12);
    c.put32(toc - 0x7be0, config + 16);
    c.put32(config + 16, staff);
    c.put32(toc - 0x7b80, date);
    c.put16(date, 60);
    c.put16(date + 2, 2002);
    c.put8(date + 4, 1);
    c.put32(toc - 0x63c8, date + 16);
    c.put32(toc - 0x63d0, flags);
    c.put32(toc - 0x63cc, flags + 1);
    c.put32(toc - 0x63c0, flags + 2);
    c.put32(toc - 0x6430, flags + 3);
    c.put32(toc - 0x79ec, flags + 4);
    c.put32(toc - 0x745c, flags + 5);
    c.put32(toc - 0x7bac, flags + 6);
    c.put32(toc - 0x7a74, flags + 8);
    c.put32(toc - 0x7a80, flags + 10);
    c.put32(toc - 0x7a6c, flags + 12);
    c.put16(flags + 8, 81);
    c.put16(flags + 10, 98);
    c.put16(session + 16, 9);
    c.put16(session + 218, 10);
    c.put16(session + 222, 11);
    c.put32(session + 12, 20);
    return s;
}
struct ReplySet {
    Word owner = session, response = 77, lock = 0, modal = 0, single = 0, remote = 0, other = 0;
    Word tick = 1, days = 0, written = 0, changed = 0, messages = 0, count = 0, which = 0;
    Word now = 10, news = 0, holiday = 0, last = 0, players = 0, space = 25, slots = 2;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x102aa3d0: return owner;
        case 0x1029a680: return response;
        case 0x103557e0: return lock;
        case 0x10744020: return modal;
        case 0x1073fdf0: return single;
        case 0x1073ec00: return remote;
        case 0x1073ecd0: return other;
        case 0x10746a30: return tick;
        case 0x10718130: return days;
        case 0x1034ba30: return written;
        case 0x1077dc90: return changed;
        case 0x102cd440: return messages;
        case 0x103556e0: return c.r(3) ? count : which;
        case 0x1077f900: c.put32(c.r(3), now); return now;
        case 0x102cd8b0: return news;
        case 0x10147e70: return holiday;
        case 0x10148bf0: return last;
        case 0x107435c0: return players;
        case 0x1073afc0: return space;
        case 0x1073b0b0: return slots;
        }
        return object + 4 * n;
    }
};
void save() {
    auto s = setup();
    Cpu c(*s);
    c.put8(session, 2);
    c.put32(game + 4, 0x2000);
    c.put16(game + 10, 4);
    runCase(*s, action, ReplySet{.lock = 1});
    runCase(*s, action, ReplySet{.modal = 1});
    c.put16(active, 1);
    runCase(*s, action, ReplySet{});
    c.put16(active, 0);
    runCase(*s, action, ReplySet{});
    c.put8(flags + 2, 1);
    runCase(*s, action, ReplySet{.days = 3});
    runCase(*s, action, ReplySet{.days = 4, .written = 1});
    for (Word i : {0u, 1u, 2u}) {
        c.put8(flags, i == 1);
        c.put8(flags + 1, i == 2);
        auto out = runCase(*s, action, ReplySet{.days = 4});
        Cpu failed(*out);
        require(failed.r(3) == Word(-4) && failed.u16(date + 18) == 2002 && failed.u16(date + 16) == 60 &&
                !failed.u8(flags) && !failed.u8(flags + 1), "Failed autosave");
    }
}
void check() {
    auto s = setup();
    Cpu c(*s);
    runCase(*s, action, ReplySet{});
    runCase(*s, action, ReplySet{.owner = 0});
    c.put32(command, 0x424);
    runCase(*s, action, ReplySet{});
    c.put32(command, 0);
    suite.compare(*s, action, {.reply = ReplySet{}, .change = replace(command, fallback, 0x424, 2)});
    c.put32(active + 36, missing);
    suite.compare(*s, action, {.reply = ReplySet{}, .fault = true});
    save();
}
} // namespace actions
