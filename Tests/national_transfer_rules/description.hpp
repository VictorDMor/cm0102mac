namespace descriptions {
using namespace owner;
constexpr Word item = fixture + 0x5500, text = item + 128, pool = item + 512, output = item + 256;
void inspect(Word pc, Rewrite fn, Int slot) {
    auto s = input(pc, random);
    Cpu c(*s);
    c.put32(toc - 0x7bb8, text);
    c.put32(toc + slot, pool);
    c.put32(text, 0x11223344);
    c.put32(item + 20, 2);
    c.set({{4, item}, {5, 0x101}, {6, output}});
    const auto service = [](State& state, Word target, unsigned) -> Word {
        Cpu in(state);
        switch (target) {
        case 0x102cb570:
            require(in.r(3) == item, "Read the supplied news item");
            return in.u32(item + 4 * in.r(4));
        case 0x10168a00:
            require((in.r(3) == nations + 2 * 296 || in.r(3) == nations + 3 * 296) &&
                    in.r(5) == 100 && (in.r(6) == 2 || in.r(6) == 14), "Country name");
            in.put32(in.r(4), in.r(3));
            return in.r(4);
        case 0x10727890: {
            require(in.r(3) == text && in.r(4) > pool && in.r(4) < pool + 1024, "Format range");
            const Word name = in.r(7) == 100 ? in.r(9) : in.r(7);
            require(in.u32(name) == nations + 2 * 296, "Formatted country");
            in.put32(text, in.r(4));
            return text;
        }
        case 0x1074b830:
            require(in.r(3) == output && in.r(4) == text, "Copy the formatted notice");
            in.put32(output, in.u32(text));
            return output;
        case 0x100c76c0:
            return in.r(3) + 1;
        case 0x1074bab0:
            require(in.r(3) == output && in.r(5) == 0x7d5, "Country link");
            in.put32(output + 4, in.r(6));
            return output;
        case 0x105c55e0:
            require(in.r(3) == object && in.r(4) == item && in.r(6) == output, "Common text fallback");
            in.put32(output, 0x2345);
            return output;
        default: throw std::runtime_error(hex_address(target));
        }
    };
    for (Word event : {0, 1, 2, 3, 255}) for (Word index : {0, 1, 2, 255}) {
        c.put32(item + 4, 0x100 + event);
        c.put32(item + 8, 0x100 + index);
        auto out = suite.runCase(*s, fn, service);
        Cpu got(*out);
        if (event < 3 && ((fn == describe<france> && index == 1) || (fn == describe<germany> && index == 2) ||
                          (fn == describe<belgium> && index == 255)))
            require(got.u32(output) == 0x11223344, "Unrecognized window reuses existing text");
    }
    c.set(5, 0x100);
    c.put32(item + 4, 3);
    c.put32(item + 8, 1);
    auto shortForm = suite.runCase(*s, fn, service);
    require(Cpu(*shortForm).u32(output) == 0x2345, "Short text uses the common reader");
    c.set(5, 1);
    c.put32(item + 4, fn == describe<argentina> ? 3 : 0);
    c.put32(item + 8, fn == describe<argentina> ? 1 : 0);
    auto edited = suite.compare(*s, fn, {.reply = service, .on_write = replace(output, cells, nations + 296)});
    if (fn == describe<france> || fn == describe<italy> || fn == describe<norway>)
        require(Cpu(*edited).u32(output + 4) == nations + 3 * 296 + 1, "Link lookup reloads the table");
    c.put32(cells, missing);
    // The name helper is isolated. Make its caller's load of the table cell fault.
    c.put32(toc - 0x7b98, missing);
    suite.compare(*s, fn, {.reply = service, .fault = true});
}

void check() {
    inspect(0x105bdb20, describe<argentina>, -0x4368);
    inspect(0x105be370, describe<belgium>, -0x4364);
    inspect(0x105bfea0, describe<france>, -0x4358);
    inspect(0x105c0ad0, describe<germany>, -0x4354);
    inspect(0x105c1ab0, describe<italy>, -0x434c);
    inspect(0x105c2860, describe<norway>, -0x4344);
}
} // namespace descriptions
