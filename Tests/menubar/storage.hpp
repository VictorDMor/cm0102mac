namespace storage {
using namespace owner;
void check() {
    {
        auto s = input(0x102aa3d0);
        Cpu c(*s);
        for (Word id : {0u, 83u, 84u, 99u, 100u, 101u, 0x80000064u, ~0u}) {
            c.put32(staff, id);
            for (Word person : {staff, 0u}) {
                c.set(3, person);
                require(Cpu(*runCase(*s, session)).r(3) ==
                            (id < 84 || id >= 100 ? 0 : sessions + (id - 84) * 252), "Reserved manager ID");
            }
        }
        c.put32(directory + 708, 0);
        runCase(*s, session);
        suite.compare(*s, session, {.change = replace(toc - 0x7bb0, directory + 708, staff)});
        c.set(3, missing);
        suite.compare(*s, session, {.fault = true});
    }
    const Reply accept = [](State&, Word, unsigned) { return 0x102030ff; };
    {
        auto s = input(0x102aa430);
        Cpu c(*s);
        c.put32(toc - 0x515c, cells + 8);
        c.put32(toc - 0x5160, cells + 12);
        runCase(*s, openChat, accept);
        runCase(*s, openChat, [](State&, Word, unsigned) { return 0x100; });
        suite.compare(*s, openChat, {.reply = accept, .change = replace(toc - 0x515c, toc - 0x5160, cells)});
        c.set(2, missing);
        suite.compare(*s, openChat, {.fault = true});
    }
    {
        auto s = input(0x102aac10);
        Cpu c(*s);
        c.put32(toc - 0x7520, cells);
        c.put32(cells, staff);
        c.put8(object, -1);
        c.put8(object + 1, 2);
        for (Word l : {object, 0u}) for (Word r : {object + 1, 0u}) {
            c.set({{3, l}, {4, r}});
            const Word order = Cpu(*runCase(*s, compareRegions, accept)).r(3);
            require(order == (!l ? 1 : !r ? ~0u : 0x102030ff), "Region name comparison");
        }
        c.set({{3, object}, {4, object + 1}});
        suite.compare(*s, compareRegions, {.reply = accept, .change = replace(object, object + 1, 128, 1)});
        c.set(4, missing);
        suite.compare(*s, compareRegions, {.fault = true});
    }
    {
        auto s = input(0x102aace0);
        Cpu c(*s);
        c.put32(toc - 0x63ec, object);
        runCase(*s, disposeSessions, accept);
        suite.compare(*s, disposeSessions, {.reply = accept, .change = replace(toc - 0x5158, toc - 0x63ec, staff)});
        c.set(2, missing);
        suite.compare(*s, disposeSessions, {.fault = true});
    }
    {
        auto s = input(0x102aad10);
        Cpu c(*s);
        for (Word self : {0u, object}) for (Word mode : {0u, 1u, 0x8000u, 0x10002u}) {
            c.set({{3, self}, {4, mode}});
            require(Cpu(*runCase(*s, releaseSession, accept)).r(3) == self, "Destructor identity");
        }
        suite.compare(*s, releaseSession, {.reply = accept, .on_write = replace(stack + 8, stack - 4, 456)});
        c.set(1, missing);
        suite.compare(*s, releaseSession, {.fault = true});
    }
    {
        auto s = input(0x102aad50);
        Cpu c(*s);
        auto result = runCase(*s, startSession);
        require(Cpu(*result).u8(object + 220) == 1 && Cpu(*result).u8(object + 13) == 0 &&
                Cpu(*result).u32(object + 24) == c.u32(object + 24), "Fresh session and untouched text");
        suite.compare(*s, startSession, {.on_write = replace(object, object + 24, 1)});
        c.set(3, missing);
        suite.compare(*s, startSession, {.fault = true});
    }
}
} // namespace storage
