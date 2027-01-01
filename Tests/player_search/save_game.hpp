namespace save_game {
using namespace owner;
constexpr Word scratch = object + 0x1000;
constexpr Word current = 0x3e03a;

struct Archive {
    Word fail = 0, version = current;
    Word operator()(State& s, Word target, unsigned) const {
        Cpu c(s);
        switch (target) {
        case 0x10747a80: case 0x10747cc0:
            return files::transfer(c, target == 0x10747a80, c.lr() == fail);
        case 0x10775550: return version;
        case 0x10775130: return c.lr() == fail ? 0 : (c.lr() == 0x102f0a74 ? scratch : results::table);
        case 0x1076f7d0: c.put32(object + 500, results::table); break;
        case 0x10773520: return c.lr() == fail ? 0 : files::history;
        case 0x102fe1b0: case 0x102fe3c0:
            c.set({{4, 22604}, {5, 1}, {6, files::handle}});
            return files::transfer(c, target == 0x102fe1b0, false);
        case 0x102efcb0: require(c.r(4) == 0, "Refresh before saving results"); break;
        default: break;
        }
        return 1;
    }
};

auto sample() {
    auto s = input(0x102f0e80);
    Cpu c(*s);
    files::setup(c);
    c.set(4, files::handle);
    c.put32(toc - 0x7b74, cells + 120);
    c.put32(cells + 120, 7);
    return s;
}

// Build the expected stream independently of the load/save calls.
// Older formats only differ here in four optional blocks.
Word stream(State& file, State& source, Word version, bool write) {
    Cpu c(source);
    Word pos = files::bytes;
    const auto block = [&](Word at, Word size) {
        auto data = source.memory.copy_out(at, size);
        if (write) file.memory.copy_in(pos, data);
        else require(file.memory.copy_out(pos, size) == data, "Career search bytes at " + hex_address(at));
        pos += size;
    };
    block(object, 5);
    block(object + 8, 364);
    block(object + 376, 24);
    block(object + 404, 4);
    block(object + 400, 4);
    block(object + 408, 1);
    block(object + 412, 4);
    if (version > 0x3e010) block(object + 416, 1);
    if (version > 0x3e039) {
        block(object + 417, 1);
        block(object + 420, 4);
    }
    block(object + 432, 8);
    if (version > 0x3e010) block(object + 424, 8);
    block(object + 440, 1);
    block(object + 444, 56);
    block(object + 504, 8);
    if (c.i32(object + 508) > 0) block(results::table, c.u32(object + 508) * 48);
    block(object + 512, 175);
    if (c.i32(object + 404) >= 0 && c.u32(object + 372)) block(files::history, 22604);
    return pos;
}

auto load(State& source, Word version) {
    auto s = sample();
    const Word end = stream(*s, source, version, true);
    Cpu c(*s);
    s->pc = 0x102effc0;
    c.put32(cells + 124, end);
    for (Word at = 0; at < 96; at += 4) c.put32(results::table + at, 0xdededede);
    c.put32(files::history + 22600, 0);
    c.put32(object + 416, 0x21de0000);
    c.put32(object + 424, 0x77777777);
    return s;
}

template<bool read> void failures(State& good, std::initializer_list<Word> sites) {
    Rewrite fn = read ? saveGame<true> : saveGame<false>;
    for (Word back : sites) {
        auto s = clone(good);
        if (!back) Cpu(*s).set(4, 0);
        auto out = runCase(*s, fn, Archive{0x102f0000 + back});
        Cpu c(*out);
        require(!c.r(3) && !c.u8(assignment::running), "Short transfer at " + hex_address(back));
    }
    auto s = clone(good);
    suite.compare(*s, fn, {.reply = Archive{}, .change = replace(object + 508, object + 508, 1)});
    Cpu(*s).set(3, missing);
    Cpu(*s).set(4, 0);
    Cpu(*s).put32(toc - 0x7bac, missing);
    suite.compare(*s, fn, {.reply = Archive{}, .fault = true});
}

// If history allocation failed while importing a valid standalone
// search, the club is still set. A career write then omits the book,
// but the corresponding read consumes the following record as a book.
void absentHistory() {
    auto standalone = reader::sample(4, false);
    auto imported = runCase(*standalone, loadFile, reader::Reader{0x102f241c});
    Cpu c(*imported);
    require(c.r(3) && !c.u32(object + 372) && !c.u32(object + 404), "Club without an allocated history");
    const auto prepare = [](State& s, Word entry) {
        s.pc = entry;
        Cpu c(s);
        c.set_lr(return_sentinel);
        c.set({{3, object}, {4, files::handle}});
        c.put32(files::position, files::bytes);
        c.put32(toc - 0x7b74, cells + 120);
    };
    prepare(*imported, 0x102f0e80);
    auto file = runCase(*imported, saveGame<false>, Archive{});
    Cpu saved(*file);
    const Word end = saved.u32(files::position);
    require(saved.r(3) && end == stream(*file, *imported, current, false), "History omitted on save");
    saved.put32(end, 0x12345678);
    saved.put32(end + 22600, 0x89abcdef);
    prepare(*file, 0x102effc0);
    auto restored = runCase(*file, saveGame<true>, Archive{});
    Cpu out(*restored);
    require(out.r(3) && out.u32(files::position) == end + 22604 &&
            out.u32(files::history) == 0x12345678 && out.u32(files::history + 22600) == 0x89abcdef,
            "Missing history consumes the next block");
}

void check() {
    absentHistory();
    auto data = sample();
    auto file = load(*data, current);
    failures<false>(*data, {0, 0xf10, 0xf84, 0xff8, 0x106c, 0x10e0, 0x1154, 0x11c8, 0x123c, 0x12b0, 0x1324,
                            0x1398, 0x140c, 0x1480, 0x14f4, 0x1568, 0x15dc, 0x1650, 0x16d0, 0x1744,
                            0x17c0, 0x1838, 0x18ac, 0x1920, 0x1994, 0x1a08});
    failures<true>(*file, {0, 0x54, 0xc8, 0x13c, 0x1b0, 0x224, 0x2ac, 0x320, 0x394, 0x420, 0x4ac, 0x520, 0x594,
                           0x620, 0x694, 0x708, 0x77c, 0x7f0, 0x864, 0x8d8, 0xa04, 0xc0c, 0xc80, 0xcf4, 0xd68, 0xddc});
    runCase(*file, saveGame<true>, Archive{0x102f0964});
    runCase(*file, saveGame<true>, Archive{0x102f0e50});
    for (Word version : {0x3e010, 0x3e011, 0x3e032, 0x3e033, 0x3e039, 0x3e03a}) {
        auto s = load(*data, version);
        if (version == 0x3e032) runCase(*s, saveGame<true>, Archive{0x102f0a88, version});
        auto out = runCase(*s, saveGame<true>, Archive{0, version});
        Cpu c(*out), before(*data);
        require(c.r(3) && c.u32(files::position) == c.u32(cells + 124) &&
                c.u32(files::history + 22600) == 0x10203040, "Career search length");
        require(c.u8(object + 416) == (version > 0x3e010 ? before.u8(object + 416) : 0x21) &&
                c.u8(object + 417) == (version > 0x3e039 ? before.u8(object + 417) : 0xde) &&
                c.u32(object + 424) == (version > 0x3e010 ? before.u32(object + 424) : 0x77777777),
                "Career search version");
        for (Word i = 0; i < 96; ++i) {
            const Word j = i % 48;
            const bool pad = (j >= 21 && j <= 23) || (j >= 29 && j <= 31) || (j >= 33 && j <= 35);
            Word expected = before.u8(results::table + i);
            if (version <= 0x3e032 && (pad || j == 47)) expected = pad ? 0xde : 255;
            require(c.u8(results::table + i) == expected, "Imported result row " + hex_address(i));
        }
    }
    for (int scenario = 0; scenario < 4; ++scenario) {
        auto source = sample();
        Cpu c(*source);
        if (scenario == 1) c.put32(object + 372, 0);
        if (scenario >= 2) {
            c.put32(object + 404, -2);
            c.put32(object + 508, 0);
            if (scenario == 3) c.put32(object + 504, 0);
            auto s = load(*source, current);
            Cpu(*s).put32(object + 500, 0);
            auto out = runCase(*s, saveGame<true>, Archive{});
            require(Cpu(*out).i32(object + 404) == -1, "Invalid club on load");
        }
        auto out = runCase(*source, saveGame<false>, Archive{});
        require(Cpu(*out).r(3) && Cpu(*out).u32(files::position) == stream(*out, *source, current, false),
                "Career search serialization");
    }
}
} // namespace save_game
