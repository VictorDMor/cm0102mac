namespace shortcuts {
using namespace chat;
constexpr Word link = screen + Controls::controlText - 112, payload = link + 64,
               competition = fixture + 0xf000, stage = competition + 512, groups = stage + 512;
struct Replies {
    Word reject = 0, group = 5;
    bool held = false, change = false;
    Word operator()(State& s, Word target, unsigned) const {
        if (target == 0x104abf40 || target == 0x1048fa30) return target == reject;
        if (target == 0x10450b60) return stage;
        if (target == 0x104648c0) return group;
        if (target == 0x100c7d00) return held;
        if (target == 0x101494b0) return held;
        if (target == 0x10149790 || target == 0x1029f600) return change;
        if (target == 0x10743eb0 && change) Cpu(s).put32(link, 0x7d4);
        return 0;
    }
};

auto setup() {
    auto s = start(0x102a83a0);
    Cpu c(*s);
    Word next = cells + 1024;
    for (Word offset : {0x7bbc, 0x7b54, 0x7b34, 0x7b5c, 0x7a54, 0x7b64, 0x7b4c}) {
        c.put32(toc - offset, next);
        c.put32(next, next + 128);
        next += 4;
    }
    c.put32(c.toc(-0x7b64), 4);
    c.put32(c.toc(-0x7b5c), cells + 2000);
    c.put32(cells + 2000, competition);
    c.put32(cells + 2004, competition);
    c.put32(competition + 4, object);
    c.put32(competition + 48, 1);
    c.put32(object, 1);
    c.put32(object + 44, object + 200);
    c.put32(object + 316, 0);
    c.put32(stage + 160, groups);
    c.put16(groups + 8, 1);
    c.put16(groups + 128, 5);
    c.put8(stage + 168, 2);
    c.put32(payload, object);
    c.set(3, 0);
    return s;
}

void check() {
    auto s = setup();
    Cpu c(*s);
    const auto select = [&](Word key, Replies reply = {}) {
        c.put32(link, key);
        c.put16(fallback, key);
        return Cpu(*runCase(*s, shortcut, reply)).r(3);
    };
    for (Word sender : {0u, ~0u}) {
        c.set(3, sender);
        for (Word key : {0x426, 0x7e6, 0x7d1, 0x7d3, 0x7d6, 0x7d4, 0x7d7, 0x7e7, 0x7d8, 0x7da, 0x7d9,
                         0x7db, 0x7dc, 0x7dd, 0x7df, 0x7de, 0x7e0, 0x7d2, 0x7e4, 0x7e5}) select(key);
        require(select(0x7d2, {.held = true, .change = true}) == Word(-11), "Toggle action");
        select(0x7d2, {.change = true});
        select(0x7d3, {.change = true});
    }
    c.set(3, 0);
    require(select(0x426, {.change = true}) == Word(-4), "Changed control command");
    select(0x7d5);
    select(0x7d5, {.held = true});
    c.put32(object + 316, 1);
    select(0x7d5, {.held = true});
    c.put32(object + 44, 0);
    select(0x7d5, {.held = true});
    select(0x7d5);
    c.put32(payload, -1);
    select(0x7d3);
    c.put32(payload, object);
    for (Word key : {0x7d0, 0x7e5}) {
        if (key == 0x7e5) c.put32(payload, 1u << 22 | 17u << 11 | 9);
        for (Word blocked : {0x104abf40, 0x1048fa30, 0}) select(key, {.reject = blocked});
        c.put32(cells + 2004, 0);
        select(key);
        c.put32(cells + 2004, competition);
    }
    c.put16(stage + 58, 17);
    select(0x7e5);
    c.put8(stage + 67, 1);
    select(0x7e5, {.group = 7});
    require(select(0x7e5) == Word(-4), "Stage and group");
    c.put32(payload, -1);
    select(0x7e5);
    suite.compare(*s, shortcut, {.reply = Replies{}, .change = replace(payload, payload, 17 << 11)});
    c.set(3, -1);
    for (Word code : {0x7d0, 0x7d5}) {
        c.put16(fallback, code);
        suite.compare(*s, shortcut, {.reply = Replies{}, .fault = true});
    }
    // Only the test maps the low page. This separates the sentinel
    // payload selection from the subsequent load that otherwise faults.
    s->memory.map(0, 4096);
    c.put32(0, 1);
    c.put32(44, 0);
    select(0x7d0);
    select(0x7d5);
}
} // namespace shortcuts
