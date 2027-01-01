namespace reader {
using namespace owner;
using namespace files;

struct Reader {
    Word fail = 0;
    Word operator()(State& s, Word target, unsigned) const {
        Cpu c(s);
        const bool blocked = fail == c.lr();
        switch (target) {
        case 0x10739de0: return blocked ? 0 : files::handle;
        case 0x107464d0: return blocked ? 0 : 0xf1fffff1;
        case 0x10775fe0: return transfer(c, true, blocked);
        case 0x107766f0: c.put32(closes, c.u32(closes) + 1); break;
        case 0x1077fc28: records::move(c); break;
        case 0x10775130: return blocked ? 0 : results::table;
        case 0x1076f7d0: c.put32(object + 500, results::table); break;
        case 0x102f2d80: return c.u8(c.r(3)) == 'a' ? 0 : 1;
        case 0x10310f70: return blocked;
        case 0x10773520: return blocked ? 0 : files::history;
        case 0x102fe280: {
            require(c.r(3) == files::history && c.r(4) == files::handle && c.r(5) == 1, "Quiet book read");
            auto nested = clone(s);
            nested->pc = target;
            Cpu(*nested).set_lr(return_sentinel);
            const bool partial = fail == shortBook;
            const Reply consume = [partial](State& state, Word pc, unsigned) -> Word {
                Cpu stream(state);
                if (pc == 0x10775fe0) return transfer(stream, true, partial);
                require(pc == 0x10738d10 && !partial, "Register only complete books");
                stream.put32(cells + 108, stream.r(4));
                return 1;
            };
            auto outcome = suite.compare(*nested, transferBook<Stream::fileRead>, {.reply = consume});
            Cpu result(*outcome);
            require(result.r(3) == files::history && result.u32(cells + 108) == (partial ? 0 : files::history),
                    "Book read returns its receiver even on failure");
            s.memory.copy_in(files::history, outcome->memory.copy_out(files::history, 22604));
            c.put32(position, result.u32(position));
            return result.r(3);
        }
        default: break;
        }
        return 1;
    }
};

std::unique_ptr<State> sample(Word kind, bool empty, bool partial = false) {
    auto s = files::save(partial ? shortBook : 0, false, kind, empty);
    s->pc = 0x102f1aa0;
    Cpu c(*s);
    c.set_lr(return_sentinel);
    c.set({{3, object}, {4, path}, {5, 0}});
    c.put32(position, bytes);
    c.put32(closes, 0);
    c.put32(files::history, 0);
    c.put32(files::history + 22600, 0xbadc0de);
    c.put32(object + 404, 18);
    c.put8(object + 684, 0);
    return s;
}

void check() {
    auto complete = sample(4, false);
    for (Word fail : {1, 0x102f1b38, 0x102f1ba0, 0x102f1be8, 2, 3, 4, 0x102f1df4, 0x102f1e6c, 0x102f1f80,
                      0x102f1ffc, 0x102f2074, 0x102f2100, 0x102f218c, 0x102f2218, 0x102f22a4, 0x102f231c}) {
        for (bool quiet : {true, false}) {
            auto s = clone(*complete);
            Cpu c(*s);
            if (fail == 1) c.set(4, 0);
            if (fail == 2) c.put32(bytes, 123);
            if (fail == 3) c.put8(bytes + 4, 2);
            if (fail == 4) c.put8(bytes + 5, 0xff);
            c.set(5, quiet ? 0x101 : 0x100);
            auto outcome = runCase(*s, loadFile, Reader{fail});
            Cpu out(*outcome);
            require(!out.r(3) && !out.u8(object + 684) && out.u32(closes) == (fail != 1 && fail != 0x102f1b38)
                    && out.u8(assignment::running) == (quiet || fail == 0x102f1ba0), "Read failure " + hex_address(fail));
        }
    }
    for (Word kind : {2, 3, 4}) for (bool same : {true, false}) for (bool empty : {true, false}) {
        auto s = sample(kind, empty);
        Cpu c(*s);
        if (!same) c.put32(cells + 8, 25);
        if (empty) c.put32(object + 372, 0);
        else c.put32(object + 500, 0);
        auto outcome = runCase(*s, loadFile, Reader{});
        Cpu out(*outcome);
        const bool retained = same && !empty;
        require(out.r(3) == 1 && out.u8(object + 684) && out.u32(closes) == 1 &&
                out.i32(object + 404) == (retained ? 0 : -1) && out.u32(object + 372) == (retained ? files::history : 0)
                && out.u32(object + 368) == c.u32(cells + 8), "Restored search");
    }
    for (Word fail : {0x102f1efc, 0x102f23c4, 0x102f241c}) runCase(*complete, loadFile, Reader{fail});
    auto empty = sample(4, true);
    Cpu c(*empty);
    c.put32(bytes + 364, 0);
    c.put32(bytes + 528, 27);
    c.put32(bytes + 532, -1);
    c.put32(bytes + 552, -2);
    runCase(*empty, loadFile, Reader{});
    auto truncated = sample(4, false, true);
    Cpu(*truncated).put32(object + 372, 0);
    auto outcome = runCase(*truncated, loadFile, Reader{shortBook});
    Cpu out(*outcome);
    require(out.r(3) == 1 && out.u8(object + 684) && out.u32(object + 372) == files::history &&
            out.u32(files::history) == 0x1abc && out.u32(files::history + 22600) == 0xbadc0de &&
            out.u32(position) == bytes + 660 + 11302, "Short history retained as a successful load");
    suite.compare(*complete, loadFile, {.reply = Reader{}, .change = replace(object + 368, cells + 8, 25)});
    Cpu(*complete).put32(toc - 0x7450, missing);
    suite.compare(*complete, loadFile, {.reply = Reader{}, .fault = true});
}
} // namespace reader
