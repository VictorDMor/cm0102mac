namespace chat {
using namespace owner;
constexpr Word messages = fixture + 0x20000, counts = cells + 512, dirty = counts + 64,
               initialized = dirty + 32, screen = fixture + 0x30000, fallback = directory + 0x25819e;
std::unique_ptr<State> start(Word root) {
    auto s = lists::base(root);
    s->memory.map(messages, 0x8000);
    s->memory.map(screen + Controls::controlText - 1024, 0x3000);
    s->memory.map(fallback & ~0xfffu, 4096);
    Cpu c(*s);
    c.put32(toc - 0x63dc, initialized);
    c.put32(toc - 0x63e4, counts);
    c.put32(toc - 0x63e0, messages);
    c.put32(toc - 0x63b8, dirty);
    c.put32(directory + 704 + 36, screen);
    c.put32(staff + 40, object + 40);
    c.put32(staff + 44, object + 50);
    c.put16(messages + 102, -1);
    c.put16(messages + 104 + 102, 0);
    c.put16(messages + 208 + 102, 1);
    return s;
}

void check() {
    auto s = start(0x102aa490);
    Cpu c(*s);
    Reply draw = [](State&, Word target, unsigned n) -> Word {
        return target == 0x1077dbd0 ? 7 : 0x51 + n;
    };
    auto first = runCase(*s, chatWindow, draw);
    Cpu initial(*first);
    require(initial.u16(counts + 30) == 1 && initial.u16(messages + 16 * 1976 - 2) == 65535 &&
            initial.u8(initialized) == 1, "Initialize all chat transcripts");
    c.put8(initialized, 1);
    runCase(*s, chatWindow, draw);
    suite.compare(*s, chatWindow, {.reply = draw, .change = replace(toc - 0x63e4, initialized, 0, 1)});
    c.put32(toc - 0x63dc, missing);
    suite.compare(*s, chatWindow, {.reply = draw, .fault = true});
}
} // namespace chat
