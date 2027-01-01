namespace news_text {
using namespace owner;
constexpr Word message = fixture + 0x2400, linked = fixture + 0x2700, names = fixture + 0x3000,
               nations = fixture + 0x4300, cups = fixture + 0x5500, parameters = fixture + 0x6400;
constexpr Word links = cells + 112, last = cells + 116;
void setup(Cpu& c, Word full) {
    destinations::prepare(c);
    c.set({{3, message}, {4, full}, {5, linked}});
    c.put32(toc - 0x7bb8, names);
    c.put32(toc - 0x7bbc, cells + 84);
    c.put32(toc - 0x7b98, cells + 88);
    c.put32(cells + 84, cups);
    c.put32(cells + 88, nations);
    c.put8(nations + 296 + 277, 0xfe);
    c.put8(cups + 216 + 106, 0xff);
    c.put32(parameters, 0x80);
    c.put32(object + 388, 1);
}
void put(Cpu& c, Word start, std::initializer_list<Word> values) {
    for (Word value : values) c.put32(parameters + 4 * start++, value);
}
struct ReplySet {
    Word author = 1, stored = 1, record = 1;
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x102cb570: return c.u32(parameters + c.r(4) * 4);
        case 0x1030e2a0:
            c.put8(c.r(4), c.u8(c.r(4)) + 4);
            for (Word j = 0; j < 3; ++j) c.put32(c.r(5) + 4 * j, 47 + j);
            c.put32(c.r(5) + 12, record);
            return 1;
        case 0x100cb590: c.put32(c.r(6), c.r(9)); return 1;
        case 0x10168a00: case 0x10167590: c.put32(c.r(4), c.r(3)); return 1;
        case 0x1077dbf0: c.put8(c.r(3), c.u8(c.r(4))); return 1;
        case 0x10727890: return text_traits::format(s, target, i);
        case 0x100cbde0: return c.r(7) == object + 392 ? stored : author;
        case 0x1074bab0:
            c.put32(links, c.u32(links) + 1);
            c.put32(last, c.r(5));
            return 1;
        case 0x1030f2a0: return object;
        default: return i;
        }
    }
};

void check() {
    auto s = input(0x102f76b0);
    Cpu c(*s);
    for (Word arg : {3, 5}) {
        setup(c, 1);
        c.set(arg, 0);
        runCase(*s, formatStart, ReplySet{});
    }
    for (Word full : {0, 0x1ff}) for (Word destination = 0; destination < 5; ++destination) {
        for (Word i = 0; i < 6; ++i) {
            setup(c, full);
            put(c, 5, {destination ? ~0u : 1, destination == 1 ? 3u : 255u, destination == 2 ? 2u : ~0u,
                       destination == 3});
            ReplySet reply;
            switch (i) {
            case 1: reply.record = -1; break;
            case 2: reply.author = 0; break;
            case 3: c.put32(object + 388, -1); break;
            case 4: reply.stored = 0; break;
            case 5: c.put32(object + 388, 0); break;
            }
            auto out = runCase(*s, formatStart, reply);
            Cpu after(*out);
            const Word active = destination < 3 || (destination == 3 && full);
            const Word expected = active ? (full && i != 1 && i != 2) + (i == 0) : 0;
            require(after.u32(links) == expected, "Assignment news links");
            require(after.r(3) == (destination != 4), "Destination required");
            if (active && i == 0) require(after.u32(last) == 0x7e4, "Current scout still owns assignment");
        }
    }
    setup(c, 1);
    put(c, 5, {1});
    suite.compare(*s, formatStart, {.reply = ReplySet{}, .change = replace(cells + 24, object + 388, 0)});
    c.put32(cells + 88, missing);
    suite.compare(*s, formatStart, {.reply = ReplySet{}, .fault = true});
}
} // namespace news_text
