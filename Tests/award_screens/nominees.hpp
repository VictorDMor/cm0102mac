constexpr Word national = fixture + 0x6700, comp = fixture + 0x6900, footer = grid + 0x100;

auto page(Word entry) {
    auto s = table(entry);
    Cpu c(*s);
    c.put32(toc - 0x7bf4, ink + 18);
    c.put16(ink + 18, 0x8311);
    c.put32(toc - 0x7bbc, groups - 24);
    c.put32(groups - 24, comp);
    c.put32(toc - 0x7bc0, groups - 28);
    c.put32(groups - 28, 0);
    c.put32(category + 16, national);
    c.put32(award + 12, comp + 108);
    c.put32(shortlist, records);
    c.put16(shortlist + 4, 4);
    for (Word i = 0; i < 4; ++i) {
        c.put32(records + i * 16, i == 1 ? Word(-1) : i);
        c.put32(records + i * 16 + 4, i == 3 ? Word(-1) : i == 2 ? 1 : 0);
    }
    c.put32(person + 12, national);
    return s;
}

struct Title {
    Word show = 0, background = 0, lock = 0, height = 18;
    Word operator()(State& s, Word target, unsigned) const {
        Cpu c(s);
        switch (target) {
        case 0x1073ef70: return c.r(4) ? show : award;
        case 0x10713400: return background;
        case 0x10713260: return 1;
        case 0x100c76c0: return club + 1168;
        case 0x100c7a50: case 0x100c7bc0: {
            const auto reg = target == 0x100c7a50 ? 5 : 4;
            c.put16(c.r(reg), 0x7a);
            c.put16(c.r(reg + 1), 0xcc);
            return 0;
        }
        case 0x10744250: require(c.r(4) == 0xcc && c.r(5) == 0x7a, "Title colours"); return 1;
        case 0x107442f0: case 0x102a1070: case 0x10727890: return 0;
        case 0x1076d470: return height;
        case 0x1073ea20: case 0x1073eb00: return lock;
        case 0x1074b0a0: return 0;
        default: throw std::runtime_error("Unknown title call " + hex_address(target));
        }
    }
};
struct NomineePage : Title {
    Word selected = Word(-1);
    Word operator()(State& s, Word target, unsigned i) const {
        Cpu c(s);
        switch (target) {
        case 0x107198c0: return c.r(4) == 100 ? footer : grid;
        case 0x10439c10:
            require(c.r(3) == shortlist && c.r(4) == voter, "Ballot lookup");
            return selected;
        case 0x107444e0:
            if (c.r(4) == footer) {
                c.put32(marked + 4 * c.r(5), c.u32(c.sp() + 64));
            } else {
                require(c.r(4) == grid && c.r(6) < 4 && c.r(5) < 3, "Nominee link");
                const Word item = marked + 16 + 48 * c.r(6) + c.r(5) * 16;
                for (Word field : {0, 4, 8, 12}) c.put32(item + field, c.u32(c.sp() + 56 + field));
            }
            return 0;
        case 0x107445a0: return 0;
        case 0x100caeb0: case 0x1077b720: case 0x1014c2e0: return Cells{}(s, target, i);
        default: return Title::operator()(s, target, i);
        }
    }
};

void nominees() {
    auto s = page(0x100026d0);
    Cpu c(*s);
    const auto fn = owner::buildNominees;
    for (Word competition : {0u, comp + 108}) for (bool nationalGroup : {false, true}) {
        c.put32(award + 12, competition);
        c.put8(category + 20, nationalGroup ? 1 : 2);
        for (Word selected : {Word(-1), Word(-2), 2u}) for (bool ballot : {false, true}) {
            const auto enabled = ballot && selected == Word(-1);
            NomineePage reply{{ballot ? 1u : 0u, nationalGroup ? 1u : 0u, selected == 2 ? 1u : 0u}, selected};
            auto result = check(*s, fn, reply);
            Cpu out(*result);
            require(out.u32(marked) == (ballot ? 2u : 0u) &&
                    out.u32(marked + 4) == (ballot && selected != 2 ? Word(-3) : 0), "Ballot footer");
            require(out.u32(marked + 16 + 8) == (enabled ? 1u : 2007u) &&
                    out.u32(marked + 16 + 12) == person &&
                    out.u32(marked + 16 + 48 + 12) == person + 2 * 112 &&
                    out.u32(marked + 16 + 48) == (selected == 2 ? 0x7181u : 0x7185u),
                    "Preserve the vote's source index across a gap");
        }
    }
    c.put16(shortlist + 4, 0);
    check(*s, fn, NomineePage{});
    auto live = suite.compare(*s, fn, {.reply = NomineePage{}, .change = replace(shortlist + 4, shortlist + 4, 0x10000)});
    require(Cpu(*live).u32(marked + 28) == person, "Reread shortlist size");
    NomineePage zero;
    zero.height = 0;
    suite.compare(*s, fn, {.reply = zero, .zero_divisor = true});
    c.put32(award + 36, missing);
    suite.compare(*s, fn, {.reply = NomineePage{}, .fault = true});
}
