namespace archive {
using namespace owner;

void header() {
    auto s = input(0x102fdd20);
    Cpu c(*s);
    assignment::initialize(c);
    constexpr Word buffer = object + 512;
    c.set({{4, buffer}, {5, 0x183}});
    const auto file = [](unsigned mode) -> Reply {
        return [=](State& state, Word target, unsigned) {
            Cpu c(state);
            if (target == 0x10778300) {
                require(c.r(3) == buffer && c.r(4) == 0 && c.r(5) == 364, "Cleared header");
                for (Word p = 0; p < 364; p += 4) c.put32(buffer + p, 0);
            }
            if (target == 0x10739de0) return mode == 1 ? 0u : clubs;
            if (target == 0x10775fe0) {
                require(c.r(3) == buffer && c.r(4) == 364 && c.r(5) == 1 && c.r(6) == clubs, "Header size");
                c.put32(buffer, mode == 3 ? 0 : 0x24a9e);
                c.put8(buffer + 4, mode == 4 ? 2 : 1);
                c.put8(buffer + 5, mode == 5 ? 0x82 : 0x83);
                return mode == 2 ? 0u : 1u;
            }
            if (target == 0x107766f0) require(c.r(3) == clubs, "Closed input");
            return 13u;
        };
    };
    for (unsigned mode = 0; mode <= 6; ++mode) {
        c.set(3, mode ? object : 0);
        auto result = runCase(*s, checkHeader, file(mode));
        require(Cpu(*result).r(3) == (mode == 6), "Header marker, version and kind");
    }
    suite.compare(*s, checkHeader, {.reply = file(6), .change = replace(buffer, buffer + 4, 0, 1)});
    c.set(2, missing);
    suite.compare(*s, checkHeader, {.fault = true});
}

template<Word kind> void classify() {
    auto s = input(0x102fde60 + (kind - 1) * 144);
    Cpu c(*s);
    assignment::initialize(c);
    const auto file = [](Word expected) -> Reply {
        return [=](State& state, Word target, unsigned) {
            Cpu c(state);
            if (target == 0x102fdd20) {
                require(c.r(4) == c.sp() + 56 && c.r(5) == kind, "Search type");
                return Word(expected != 2);
            }
            if (target == 0x1077dbd0) {
                require(c.r(3) == c.sp() + 364, "Header password field");
                return Word(expected != 1);
            }
            return Word(expected != 9);
        };
    };
    for (Word status : {1, 2, 5, 9}) {
        auto out = runCase(*s, classifyFile<kind>, file(status));
        require(Cpu(*out).r(3) == status, "Search file classification");
    }
    suite.compare(*s, classifyFile<kind>, {.reply = file(9), .change = replace(toc - 0x7a54, cells + 16, staff)});
    c.put32(toc - 0x7a54, missing);
    suite.compare(*s, classifyFile<kind>, {.reply = file(5), .fault = true});
}

template<Stream mode> void stream(Word root) {
    using namespace records;
    constexpr bool read = mode == Stream::archiveRead || mode == Stream::fileRead;
    constexpr bool file = mode == Stream::fileRead || mode == Stream::fileWrite;
    auto s = input(root);
    Cpu c(*s);
    assignment::initialize(c);
    blocks(c);
    c.set({{3, read ? dest : source}, {4, clubs}});
    const auto io = [](Word count) -> Reply {
        return [=](State& s, Word target, unsigned index) {
            Cpu c(s);
            if (index == 1) {
                require(c.r(4) == 22604 && c.r(5) == 1 && c.r(6) == clubs, "Search record transfer");
                const Word bytes = count ? 22604 : 113;
                const Word from = read ? source : c.r(3), to = read ? c.r(3) : dest;
                s.memory.copy_in(to, s.memory.copy_out(from, bytes));
                return count;
            }
            if (target == 0x10738d10) {
                require(read && count == 1 && c.r(4) == dest && c.r(5) == 4, "Attach completed input");
                c.put32(list, 1);
            }
            return Word(0);
        };
    };
    for (Word quiet : {0x100, 1}) {
        c.set(5, quiet);
        for (Word n : {0, 1}) {
            auto out = runCase(*s, transferBook<mode>, io(n));
            Cpu result(*out);
            const Word bytes = n ? 22604 : 113;
            require(result.r(3) == (read ? dest : n) && result.u32(list) == (read && n) &&
                    result.u8(assignment::running) == (n || (file && quiet == 1)), "Short record policy");
            require(out->memory.copy_out(dest, bytes) == s->memory.copy_out(source, bytes) &&
                    out->memory.copy_out(dest + bytes, 22608 - bytes) == s->memory.copy_out(dest + bytes, 22608 - bytes),
                    "Search record bytes");
        }
    }
    c.set(5, 0);
    suite.compare(*s, transferBook<mode>, {.reply = io(0), .change = replace(toc - 0x5078, toc - 0x7bac, cells + 40)});
    c.put32(toc - 0x7bac, missing);
    suite.compare(*s, transferBook<mode>, {.reply = io(0), .fault = true});
}

void nation() {
    auto s = input(0x102f2d80);
    Cpu c(*s);
    c.put32(toc - 0x7b98, cells);
    c.put32(toc - 0x7b04, cells + 4);
    c.put32(cells + 4, 3);
    runCase(*s, nationByCode, assignment::answer(1));
    auto out = runCase(*s, nationByCode, [](State&, Word, unsigned n) { return n != 2; });
    require(Cpu(*out).r(3) == 1, "Nation position");
    suite.compare(*s, nationByCode, {.reply = assignment::answer(1), .change = replace(cells, cells + 4, 1)});
    c.put32(toc - 0x7b04, missing);
    suite.compare(*s, nationByCode, {.fault = true});
}

void check() {
    header();
    classify<1>();
    classify<2>();
    classify<3>();
    classify<4>();
    stream<Stream::archiveRead>(0x102fe1b0);
    stream<Stream::fileRead>(0x102fe280);
    stream<Stream::archiveWrite>(0x102fe3c0);
    stream<Stream::fileWrite>(0x102fe470);
    nation();
}
} // namespace archive
