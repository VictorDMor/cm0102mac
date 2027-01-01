namespace files {
using namespace owner;
constexpr Word path = fixture + 0xc000, nations = path + 0x400, handle = cells + 88, history = fixture + 0x10000,
               bytes = fixture + 0x18000, limit = bytes + 0x8000, position = cells + 100, closes = cells + 104;

void setup(Cpu& c) {
    c.s.memory.map(history, 0x10000);
    roster::prepare(c, 2, 4);
    c.put32(toc - 0x7b98, cells + 80);
    c.put32(cells + 80, nations);
    c.put32(toc - 0x7be8, cells + 84);
    c.put32(cells + 84, clubs);
    c.put32(toc - 0x7b1c, cells + 92);
    c.put32(cells + 92, staff);
    c.set({{4, path}, {5, 0}});
    c.put32(object + 8, 0x24a9e);
    c.put8(object + 12, 1);
    c.put8(object + 13, 4);
    c.put32(object + 0x170, 0xa1b2c3d4);
    c.put32(object + 0x174, history);
    c.put32(object + 0x194, 0);
    c.put32(object + 536, 0);
    c.put32(object + 544, 1);
    c.put32(nations + 225, 0x61626300);
    c.put32(nations + 296 + 225, 0x64656600);
    c.put32(history, 0x1abc);
    c.put32(history + 22600, 0x10203040);
    c.put32(position, bytes);
}

// The same in-memory stream serves the standalone writer and reader.
// Only this small buffer, never a real save, is truncated on a failure.
Word transfer(Cpu& c, bool read, bool shortIO) {
    const Word start = c.u32(position), amount = c.r(4) * c.r(5);
    require(c.r(6) == handle && start >= bytes && start <= limit && amount <= limit - start, "Search stream bounds");
    const Word size = shortIO ? amount / 2 : amount;
    const Word from = read ? start : c.r(3), to = read ? c.r(3) : start;
    if (size) c.s.memory.copy_in(to, c.s.memory.copy_out(from, size));
    c.put32(position, start + size);
    return shortIO ? 0 : c.r(5);
}

constexpr Word shortBook = 0xfffffffe;
struct Writer {
    Word fail = 0;
    Word operator()(State& s, Word target, unsigned) const {
        Cpu c(s);
        switch (target) {
        case 0x10739de0: return fail == c.lr() ? 0 : handle;
        case 0x1077dbd0: return 3;
        case 0x10776360: return transfer(c, false, fail == c.lr());
        case 0x107766f0: c.put32(closes, c.u32(closes) + 1); break;
        case 0x107465a0: require(c.r(4) == 0xf1fffff1, "Search file type"); break;
        case 0x102fe470: {
            require(c.r(3) == history && c.r(4) == handle && c.r(5) == 1, "Quiet book write");
            if (fail != shortBook) {
                c.set({{4, 22604}, {5, 1}, {6, handle}});
                return transfer(c, false, false);
            }
            auto nested = clone(s);
            nested->pc = target;
            Cpu(*nested).set_lr(return_sentinel);
            const Reply truncated = [](State& state, Word pc, unsigned) {
                require(pc == 0x10776360, "Unexpected short write dialog");
                Cpu stream(state);
                return transfer(stream, false, true);
            };
            auto outcome = suite.compare(*nested, transferBook<Stream::fileWrite>, {.reply = truncated});
            Cpu result(*outcome);
            require(result.r(3) == 0, "Short history write");
            const Word offset = c.u32(position), end = result.u32(position);
            s.memory.copy_in(offset, outcome->memory.copy_out(offset, end - offset));
            c.put32(position, end);
            return result.r(3);
        }
        default: break;
        }
        return 1;
    }
};

std::unique_ptr<State> save(Word fail = 0, bool quiet = false, Word kind = 4, bool empty = false) {
    auto s = input(0x102f2530);
    Cpu c(*s);
    setup(c);
    if (fail == 1) c.set(4, 0);
    c.set(5, quiet ? 0x101 : 0x100);
    c.put8(object + 13, kind);
    if (empty) {
        c.put32(object + 536, -1);
        c.put32(object + 544, -1);
        c.put32(object + 0x1fc, 0);
        c.put32(object + 0x194, -1);
        c.put8(object + 0x13c, 0);
    }
    auto out = runCase(*s, saveFile, Writer{fail});
    Cpu result(*out);
    const bool ok = !fail || fail == shortBook;
    require(result.r(3) == ok && result.u8(assignment::running) == (ok || quiet) &&
            result.u32(closes) == (fail != 1 && fail != 0x102f25cc), "Standalone write status " + hex_address(fail));
    if (ok) {
        Word offset = bytes;
        const auto check = [&](Word at, Word n) {
            require(out->memory.copy_out(offset, n) == s->memory.copy_out(at, n), "File bytes at " + hex_address(at));
            offset += n;
        };
        check(object + 8, 364);
        if (kind != 2 && kind != 3) {
            check(object + 504, 8);
            if (!empty) check(results::table, 96);
        }
        check(object + 512, 156);
        for (Word id : {0, 1}) {
            require(result.u32(offset) == (empty ? 0 : 4), "Country bytes including terminator");
            offset += 4;
            if (!empty) check(nations + id * 296 + 225, 4);
        }
        check(object + 668, 16);
        check(object + 404, 4);
        if (!empty) check(history, fail == shortBook ? 11302 : 22604);
        require(offset == result.u32(position) && result.u8(object + 684) == 1, "Search length");
    }
    return out;
}

void writer() {
    for (Word kind : {2, 3, 4}) for (bool empty : {true, false}) save(0, false, kind, empty);
    for (Word fail : {1, 0x102f25cc, 0x102f2644, 0x102f26d4, 0x102f274c, 0x102f27cc, 0x102f2848,
                      0x102f28e8, 0x102f2968, 0x102f29e8, 0x102f2a88, 0x102f2b08, 0x102f2b88,
                      0x102f2c00, 0x102f2c78})
        for (bool quiet : {false, true}) save(fail, quiet, 4, fail == 0x102f29e8 || fail == 0x102f2b88);
    save(shortBook);
    auto s = input(0x102f2530);
    Cpu c(*s);
    setup(c);
    suite.compare(*s, saveFile, {.reply = Writer{}, .change = replace(object + 0x1fc, object + 0x1fc, 1)});
    c.put32(toc - 0x7b98, missing);
    suite.compare(*s, saveFile, {.reply = Writer{}, .fault = true});
}

void check() {
    writer();
}
} // namespace files
