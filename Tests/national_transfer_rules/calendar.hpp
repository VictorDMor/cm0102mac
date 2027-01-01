namespace calendars {
using namespace owner;

template<Region r> void checkOne(unsigned count) {
    auto source = input(r.initialize, random);
    Cpu c(*source);
    constexpr Word text = fixture + 0x5000, buffer = text + 0x400, running = marked + 16;
    c.put32(toc + calendar(r).source, text);
    c.put32(toc - 0x7ba8, buffer);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 0x5a);
    c.put32(object + 4, staff);
    Word location = windows;
    Word bytes = count * 12;
    const auto answer = [&](State& state, Word target, unsigned i) -> Word {
        Cpu in(state);
        if (i == 1) {
            require(target == 0x10775130 && in.r(3) == bytes, "Window allocation");
            return location;
        }
        if (i == 2) {
            require(target == 0x10739890 && in.r(3) == text, "Source name");
            in.put32(in.r(6), 0x01020304);
            in.put32(in.r(7), 0x10111213);
        } else if (i == 3) {
            require(target == 0x10768810, "Source alert context");
            return 0x5555;
        } else if (i == 4) {
            require(target == 0x1077b720 && in.r(3) == buffer && in.r(5) == 0x5555 &&
                    in.u32(in.r(6)) == 0x01020304 && in.u32(in.r(7)) == 0x10111213, "Window alert format");
            in.put32(buffer, in.r(8));
        } else {
            require(i == 5 && target == 0x10769b60 && in.r(4) == buffer && in.u32(buffer) && !in.r(5),
                    "Window alert message");
        }
        return marked;
    };
    constexpr Rewrite fn = initialize<r>;
    auto result = suite.runCase(*source, fn, answer);
    Cpu got(*result);
    require(got.u32(object + 4) == windows && got.u8(object + 8) == count && got.u8(running) == 0x5a,
            "Transfer window table");
    for (unsigned i = 0; i < 2 * count; ++i) {
        const Word date = windows + 6 * i;
        require(got.u8(date) == r.id && got.u8(date + 1) == i / 2 && got.u8(date + 5) == !(i & 1),
                "Paired opening and closing");
        if (i) {
            auto edited = suite.compare(*source, fn, {.reply = answer, .on_write = replace(date - 1, object + 4, staff)});
            require(Cpu(*edited).u8(staff + 6 * i) == r.id, "Reload destination after each date");
        }
    }
    // Allocation uses the signed byte in memory. The number of records
    // written on success remains specific to the initializer.
    bytes = Word(-12);
    auto changed = suite.compare(*source, fn, {.reply = answer, .on_write = replace(object + 8, object + 8, 0xff000000)});
    require(Cpu(*changed).u8(windows + count * 12 - 6) == r.id, "Fixed number of writes");
    bytes = count * 12;
    location = 0;
    auto failed = suite.runCase(*source, fn, answer);
    Cpu err(*failed);
    require(!err.u8(running) && err.u8(object + 8) == count && !err.u32(object + 4), "Failed window allocation");
    for (unsigned prefix = 0; prefix < 7; ++prefix) {
        location = fixture + 0x9000 - prefix;
        suite.compare(*source, fn, {.reply = answer, .fault = true});
    }
}

void check() {
    checkOne<argentina>(2);
    checkOne<australia>(1);
    checkOne<belgium>(3);
    checkOne<brazil>(1);
    checkOne<croatia>(1);
    checkOne<england>(1);
    checkOne<finland>(1);
    checkOne<france>(3);
    checkOne<germany>(2);
    checkOne<greece>(2);
    checkOne<holland>(1);
    checkOne<ireland>(1);
    checkOne<italy>(3);
    checkOne<japan>(2);
    checkOne<northernIreland>(1);
    checkOne<norway>(1);
    checkOne<poland>(1);
    checkOne<portugal>(2);
    checkOne<russia>(2);
    checkOne<scotland>(1);
    checkOne<spain>(2);
    checkOne<turkey>(1);
    checkOne<usa>(1);
    checkOne<wales>(1);
}
} // namespace calendars
