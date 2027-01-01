namespace construction {
using namespace owner;

// Make an accidental reliance on the return value of either dependency visible.
void rule(Region region, Rewrite fn, int first = 77, int second = 66, int flags = 0x59) {
    auto s = input(region.constructor, random);
    Cpu c(*s);
    c.put32(toc + region.table, table);
    c.set({{4, region.id}, {5, 2}, {6, Word(-1)}});
    const auto reply = [&](State& state, Word entry, unsigned i) {
        Cpu in(state);
        const Word record = in.r(3);
        if (i == 1) {
            require(entry == 0x105c4120 && in.r(4) == region.id && in.r(5) == 2 && in.r(6) == Word(-1),
                    "Base rule arguments");
        } else {
            require(i == 2 && entry == region.initialize, "Window initializer");
            if (record == object) require(in.u32(record) == table, "Rule table installed");
            in.put8(record + 21, 77);
            in.put8(record + 22, 66);
            in.put8(record + 23, 0x59);
        }
        return marked;
    };
    auto out = suite.runCase(*s, fn, reply);
    Cpu got(*out);
    require(got.r(3) == object && got.u8(object + 21) == first && got.u8(object + 22) == second &&
            got.u8(object + 23) == flags, "Rule limits " + hex_address(region.constructor));
    auto other = suite.compare(*s, fn, {.reply = reply, .on_write = replace(object, stack + 24, staff)});
    require(Cpu(*other).r(3) == staff, "Reload receiver");
    c.set(3, missing);
    suite.compare(*s, fn, {.reply = reply, .fault = true});
}

void empty(Region region, Rewrite fn) {
    auto s = input(region.initialize, random);
    Cpu c(*s);
    c.put32(object + 4, windows);
    c.put8(object + 8, 3);
    auto out = suite.runCase(*s, fn);
    Cpu got(*out);
    require(!got.u8(object + 8) && got.u32(object + 4) == (region == europe ? windows : 0), "Clear windows");
    auto changed = suite.compare(*s, fn, {.on_write = replace(object + 8, object + 4, staff)});
    require(Cpu(*changed).u32(object + 4) == (region == europe ? staff : 0), "Live window pointer");
    c.set(3, missing);
    suite.compare(*s, fn, {.fault = true});
}

void check() {
    rule(europe, construct<europe>);
    rule(argentina, construct<argentina>, 20);
    rule(australia, construct<australia>, 6);
    rule(belgium, construct<belgium>, 255, 255);
    rule(brazil, construct<brazil>, 3);
    rule(croatia, construct<croatia>);
    rule(denmark, construct<denmark>);
    rule(england, construct<england>);
    rule(finland, construct<finland>, 77, 66, 1);
    rule(france, construct<france>);
    rule(germany, construct<germany>);
    rule(greece, construct<greece>, 77, 6);
    rule(holland, construct<holland>, 50, 50);
    rule(ireland, construct<ireland>);
    rule(italy, construct<italy>, 77, 40);
    rule(japan, construct<japan>);
    rule(northernIreland, construct<northernIreland>);
    rule(norway, construct<norway>);
    rule(poland, construct<poland>, 5, 5);
    rule(portugal, construct<portugal>);
    rule(russia, construct<russia>);
    rule(scotland, construct<scotland>, 77, 66, 1);
    rule(spain, construct<spain>, 77, 6);
    rule(sweden, construct<sweden>, 77, 66, 1);
    rule(turkey, construct<turkey>, 8, 8);
    rule(usa, construct<usa>, 4);
    rule(wales, construct<wales>);
    empty(europe, withoutWindows<europe>);
    empty(denmark, withoutWindows<denmark>);
    empty(sweden, withoutWindows<sweden>);
}
} // namespace construction
