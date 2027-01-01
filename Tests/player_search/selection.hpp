namespace selection {
using namespace owner;
constexpr Word output = fixture + 0xf000, present = output + 4, book = fixture + 0x10000,
               scratch = output + 64, sortClub = cells + 128, sortNote = cells + 132;

struct Replies {
    unsigned mode;
    Word operator()(State& s, Word target, unsigned) const {
        Cpu c(s);
        switch (target) {
        case 0x10775130: return mode == 3 ? 0 : scratch;
        case 0x1076f7d0: c.put32(object + 0x1fc, 0); return 0;
        case 0x10318eb0: return mode != 4 && (mode != 5 || c.r(4) == results::table);
        case 0x10060c00: return 6;
        case 0x10700840: return c.r(5) == staff ? roster::note : 0;
        case 0x10738d10:
            require(c.r(3) == output && c.r(5) == 48, "Result list append");
            c.put32(output, c.u32(output) + 1);
            break;
        case 0x102ed730: c.put8(output + 8, 1); break;
        case 0x102ed300: require(c.r(4) == staff + 112, "Last history entry"); break;
        default: break;
        }
        return 1;
    }
};

void check() {
    auto s = input(0x102ecd70);
    s->memory.map(book, 22604);
    Cpu c(*s);
    for (Word i = 0; i < 50; ++i) c.put32(book + 4 + 452 * i, i == 49 ? 1 : -1);
    c.put32(toc - 0x631c, sortClub);
    c.put32(toc - 0x6320, sortNote);
    for (unsigned i = 0; i <= 11; ++i) {
        roster::prepare(c, i == 1 ? 0 : 3, 3);
        c.set({{4, i ? output : 0u}, {5, present}, {6, i == 2 ? 0u : i == 5 ? sortClub : i == 6 ? sortNote : 1u}});
        c.put32(object + 0x194, i <= 2 ? -1 : 1);
        c.put32(object + 0x174, i == 6 ? book : 0);
        c.put8(object + 13, i == 10 ? 1 : i % 2 ? 2 : 3);
        c.put32(results::table + 24, i == 7 ? 0x009107d1 : i == 8 ? 0x009207d0 : 0x009207d1);
        c.put8(results::table + 32, 2);
        c.put8(results::table + 128, 1);
        if (i == 9) {
            c.put32(object + 512, 0x44aaa884);
            c.put32(object + 516, 0x14140081);
        }
        auto out = runCase(*s, selectResults, Replies{i});
        Cpu result(*out);
        if (i <= 1 || i == 3) require(!result.r(3), "Empty selection");
        else {
            require(result.r(3) == 2 && result.u8(present) == 1 &&
                    result.u32(output) == (i == 4 ? 0 : i == 5 ? 1 : 2), "Visible versus selected results");
            if (i == 5) require(result.u8(scratch + 46) == 6, "Club ordering");
            if (i == 6) require(result.u8(scratch + 47) == 11 && result.u8(scratch + 95) == 255, "Note ordering");
        }
        require(result.u8(output + 8) == (i == 1 || i == 7 || i == 8), "Stale search");
    }
    suite.compare(*s, selectResults, {.reply = Replies{11}, .change = replace(results::table + 32, results::table + 32, 1, 1)});
    c.set(5, missing);
    suite.compare(*s, selectResults, {.reply = Replies{11}, .fault = true});
}
} // namespace selection
