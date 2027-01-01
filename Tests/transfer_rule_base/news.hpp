#pragma once
namespace notices {
constexpr Word item = fixture + 0x5000, formats = fixture + 0x5200, text = fixture + 0x5500, output = fixture + 0x5600;

void announce() {
    auto s = input(0x105c54b0, random);
    Cpu c(*s);
    c.set({{4, windows}, {5, 0x183}, {6, 2024}});
    c.put8(windows + 1, 0xff);
    c.put8(windows + 2, 0xfe);
    c.put8(windows + 3, 29);
    c.put8(windows + 4, 1);
    c.put8(object + 9, 0x81);
    c.put32(toc - 0x7bf0, cells + 20);
    c.put32(cells + 20, item);
    c.put32(nations + 104, 17);
    const auto service = [](State& state, Word target, unsigned index) -> Word {
        Cpu in(state);
        constexpr Word at = stack - 0x140 + 0x40;
        if (index == 1) {
            require(target == 0x107156f0 && in.r(3) == at - 8 && in.r(4) == 29 && in.r(5) == 1 &&
                    in.r(6) == 2024 && in.r(7) == Word(-2), "Window date");
            in.put16(at - 8, 0x8001);
            in.put16(at - 6, 0xfffa);
        } else if (index == 2) {
            require(target == 0x102bdf90 && in.r(3) == at && in.r(4) == 0xfb2 && !in.r(5), "Opening news");
        } else if (index <= 8) {
            require(target == 0x102cb4b0 && in.r(3) == at && in.r(4) == index - 3, "Numeric news field");
            in.put32(item + 4 * in.r(4), in.r(5));
        } else {
            require(index == 9 && in.r(3) == item && in.r(4) == at, "News delivery");
            in.put32(marked, in.r(5));
        }
        return target;
    };
    for (const auto& [country, area] : {std::pair{0u, 0u}, {0u, continents}, {nations, continents}}) {
        c.put32(object + 12, country);
        c.put32(object + 16, area);
        auto result = suite.runCase(*s, owner::announce, service);
        Cpu out(*result);
        require(out.r(3) == (country ? 0x102cc5b0 : area ? 0x102cc730 : 0x102cc8e0) &&
                out.u32(marked) == (country ? country : area), "News recipients");
        require(out.u32(item) == Word(-127) && out.u32(item + 4) == Word(-125) &&
                out.u32(item + 8) == Word(-1) && out.u32(item + 12) == Word(-32767) &&
                out.u32(item + 16) == 0xfffa && out.u32(item + 20) == (country ? 17 : Word(-1)), "News values");
    }
    auto live = suite.compare(*s, owner::announce, {.reply = service, .change = replace(nations + 104, object + 12, 0)});
    require(Cpu(*live).r(3) == 0x102cc730, "Recheck destination");
    c.put32(object + 12, missing);
    suite.compare(*s, owner::announce, {.reply = service, .fault = true});
}

void describe() {
    auto s = input(0x105c55e0, random);
    Cpu c(*s);
    c.set({{4, item}, {6, output}});
    c.put32(toc - 0x4330, formats);
    c.put32(toc - 0x7bb8, text);
    c.put32(item + 20, 2);
    const auto service = [](State& state, Word target, unsigned) -> Word {
        Cpu in(state);
        switch (target) {
        case 0x102cb570:
            require(in.r(3) == item && (in.r(4) == 1 || in.r(4) == 5), "News lookup");
            return in.u32(item + 4 * in.r(4));
        case 0x10168a00:
            require(in.r(5) == 100 && in.r(6) == 2, "National name format");
            in.put32(in.r(4), in.r(3));
            break;
        case 0x10727890:
            require(in.r(3) == text, "Text scratch");
            if (in.r(4) < formats + 0x140) {
                require(in.r(5) == 100 && in.r(6) == 100, "Text dimensions");
                in.put32(marked, in.u32(in.r(7)));
            }
            in.put32(text, in.r(4));
            break;
        case 0x1074b830:
            require(in.r(3) == output && in.r(4) == text, "Linked text");
            in.put32(output, in.u32(text));
            break;
        default: throw std::logic_error("Unexpected wording service");
        }
        return target;
    };
    for (Word full : {0x100u, 0xffu}) for (Word kind : {0u, 0x101u, 2u, 3u, 4u, 0xffu}) {
        c.set(5, full);
        c.put32(item + 4, kind);
        auto result = suite.runCase(*s, owner::describe, service);
        Cpu out(*result);
        constexpr Word offsets[2][4]{{0x140, 0x152, 0x16a, 0x188}, {0, 0x50, 0x9e, 0xf0}};
        const Word type = kind & 0xff;
        const bool detailed = full == 0xff;
        require(out.u32(output) == (type < 4 ? formats + offsets[detailed][type] : 0) &&
                out.u32(marked) == (type < 4 && detailed ? nations + 592 : 0), "Wording selection");
    }
    c.put32(item + 4, 1);
    auto live = suite.compare(*s, owner::describe, {.reply = service, .change = replace(item + 4, item + 20, 3)});
    require(Cpu(*live).u32(marked) == nations + 888, "Read country after kind");
    c.put32(toc - 0x7b98, missing);
    suite.compare(*s, owner::describe, {.reply = service, .fault = true});
}
} // namespace notices
