namespace conversation {
using namespace chat;
Reply events(Word menu, Word key) {
    return [=](State& s, Word target, unsigned index) -> Word {
        Cpu c(s);
        switch (target) {
        case 0x102a54b0: return menu;
        case 0x102a83a0: return key;
        case 0x1073ef70: return -1;
        case 0x1077dc90: return index < 24;
        case 0x1077dbf0: c.put8(c.r(3), c.u8(c.r(4))); break;
        case 0x1077b720: c.put8(c.r(3), 0x45); break;
        }
        return 123;
    };
}
void check() {
    auto s = start(0x102aa850);
    Cpu c(*s);
    constexpr Word command = screen + Controls::controlText - 112;
    c.set(3, 0);
    c.put32(command, 0x421);
    runCase(*s, chatAction, events(0, 0));
    c.put32(command, 0);
    c.put8(dirty, 1);
    runCase(*s, chatAction, events(2, 0));
    runCase(*s, chatAction, events(0, 3));
    c.put8(dirty, 0);
    runCase(*s, chatAction, events(0, 0));
    c.put32(command, 1);
    c.put16(fallback, 1);
    c.put16(counts, 19);
    c.put8(messages + 104, 0x41);
    for (Word event : {0u, ~0u}) {
        c.set(3, event);
        auto out = runCase(*s, chatAction, events(0, 0));
        Cpu sent(*out);
        require(sent.r(3) == Word(-11) && sent.u16(counts) == 19 && sent.u8(messages) == 0x41 &&
                    sent.u16(messages + 102) == 0 && sent.u8(messages + 18 * 104) == 0x45 &&
                    sent.u16(counts + 30) == 1 && sent.u8(dirty + 15), "Scroll, append and notify");
    }
    suite.compare(*s, chatAction, {.reply = events(0, 0), .change = replace(counts, counts, 6, 2)});
    c.put32(toc - 0x63e4, missing);
    suite.compare(*s, chatAction, {.reply = events(0, 0), .fault = true});
}
} // namespace conversation
