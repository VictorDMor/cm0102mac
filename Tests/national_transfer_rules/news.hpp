namespace notices {
using namespace owner;
constexpr Word manager = fixture + 0x7100, nation = cells + 24;
void send(Word pc, Rewrite fn) {
    auto s = input(pc, random);
    Cpu c(*s);
    c.put32(toc - 0x7bf0, cells + 20);
    c.put32(cells + 20, manager);
    for (Int slot : {-0x7510, -0x7af4, -0x7a00}) c.put32(toc + slot, nation);
    c.put32(nation, 2);
    c.put32(object + 12, nations + 296);
    c.put8(object + 9, 0xfd);
    c.put8(windows + 2, 255);
    c.put8(windows + 3, 19);
    c.put8(windows + 4, 5);
    c.set({{4, windows}, {6, 2004}});
    const auto answer = [](State& state, Word target, unsigned i) -> Word {
        Cpu in(state);
        constexpr Word item = stack - 0x140 + 0x40;
        if (i == 1) {
            require(target == 0x107156f0 && in.r(4) == 19 && in.r(5) == 5 && in.r(6) == 2004 && in.r(7) == Word(-1),
                    "National news date");
            in.put16(in.r(3), -10);
            in.put16(in.r(3) + 2, 0x8001);
        } else if (i == 2) {
            require(target == 0x102bdf90 && in.r(3) == item && in.r(4) == 0xfb2 && !in.r(5), "Window news");
        } else if (i <= 8) {
            require(target == 0x102cb4b0 && in.r(3) == item && in.r(4) == i - 3, "Numeric payload");
            in.put32(marked + 4 * in.r(4), in.r(5));
        } else {
            require(target == 0x102cc5b0 && in.r(3) == manager && in.r(4) == item, "National delivery");
            in.put32(marked + 24, in.r(5));
        }
        return target;
    };
    const bool french = fn == announce<france>, italian = fn == announce<italy>, norwegian = fn == announce<norway>;
    for (Word index : {0, 1, 2}) for (Word kind : {0x103, 0x181}) {
        c.put8(windows + 1, index);
        c.set(5, kind);
        auto result = suite.runCase(*s, fn, answer);
        Cpu got(*result);
        const bool skip = french ? index == 1 : kind == 0x103 && (norwegian || (italian ? index == 2 : index != 0));
        if (skip) require(got.r(3) == object && !got.u32(marked + 24), "Skip duplicate notice");
        else require(got.u32(marked) == Word(-3) && got.u32(marked + 4) == Word(std::int8_t(kind)) &&
                     got.u32(marked + 8) == index && got.u32(marked + 12) == Word(-10) &&
                     got.u32(marked + 16) == 0x8001 && got.u32(marked + 20) == (italian || norwegian ? 1u : 2u) &&
                     got.u32(marked + 24) == nations + (french ? 2 : 1) * 296, "News fields and destination");
    }
    auto edited = suite.compare(*s, fn, {.reply = answer, .on_write = replace(marked + 20, french ? nation : object + 12,
                                                                            french ? 3 : nations + 296 * 3)});
    require(Cpu(*edited).u32(marked + 24) == nations + 296 * 3, "Live recipient");
    c.set(4, missing);
    suite.compare(*s, fn, {.reply = answer, .fault = true});
}
void check() {
    send(0x105be270, announce<belgium>);
    send(0x105bfd90, announce<france>);
    send(0x105c09d0, announce<germany>);
    send(0x105c19b0, announce<italy>);
    send(0x105c2760, announce<norway>);
}
} // namespace notices
