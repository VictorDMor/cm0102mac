namespace offers {
using namespace registration;
constexpr Word bid = fixture + 0x7200, list = bid + 128, cache = cells + 40;

struct OfferCase : Scenario {
    OfferCase(Word pc, Rewrite fn) : Scenario(pc, fn) {
        c.put32(bid + 8, 0);
        c.put32(bid + 12, 0);
        c.put32(toc - 0x7b78, cache);
        c.put32(contracts + 4, 1);
        c.put32(object, table);
        c.put32(table + 20, table + 64);
        c.put32(from, 1);
        c.put16(list, 1);
    }
    Word answerOffer(State& state, Word target, unsigned i) {
        Cpu in(state);
        switch (target) {
        case 0x10738e00: {
            require(in.r(3) == list, "Exchange list");
            const Word row = in.u32(list + 12);
            if (row) in.put32(list + 12, in.u32(row + 4));
            return row;
        }
        case 0x100cab10:
        case 0x100ca6a0:
            if (in.lr() == 0x105c3100 || in.lr() == 0x105c3114) {
                require(in.r(3) == player, "Portuguese outgoing check repeats the offered player");
                in.put32(cache + 4, in.u32(cache + 4) + 1);
            }
            return answer(state, target, i);
        case 0x105c4550:
            require(in.r(3) == object && in.r(4) == bid && in.r(5) == club && in.r(6) == today, "Base offer");
            return accepted;
        case 0x10781320: {
            const Word employer = primary && (in.u8(contracts + 56) >> 2) != 5 ? from : 0;
            require(in.r(3) == object && in.r(4) == (club == to ? to : employer) && in.r(5) == player &&
                    in.r(6) == (club == to ? employer : to) && in.r(7) == today && in.r(8) == marked &&
                    in.r(12) == table + 64, "Virtual registration arguments");
            in.put32(in.sp() + 20, toc);
            in.set(2, 0x13572468);
            return accepted;
        }
        case 0x105c4d10:
            require(in.r(3) == object && in.r(4) == today, "Offer date");
            if (slot < 3) in.put32(in.r(5), windows + slot * 12);
            return 0x100 + (slot != 3);
        default: return answer(state, target, i);
        }
    }
    Reply call() {
        return [this](State& s, Word target, unsigned i) { return answerOffer(s, target, i); };
    }
    auto test(Word reason = 0) {
        c.set({{4, bid}, {5, club}, {6, today}, {7, marked}});
        auto out = suite.runCase(*s, fn, call());
        Cpu in(*out);
        require(in.r(3) == (reason ? 0 : accepted) && in.u16(marked) == (reason ? reason : 0x9876) && in.r(2) == toc,
                "Proposal " + hex_address(s->pc) + " expected " + std::to_string(reason));
        if (reason) {
            c.set(7, 0);
            suite.runCase(*s, fn, call());
            c.set(7, marked);
        }
        return out;
    }
    void probes() {
        auto changed = suite.compare(*s, fn, {.reply = call(), .on_write = replace(stack + 8, stack - 4, 0x99223344)});
        require(Cpu(*changed).r(31) == 0x99223344, "Restored proposal context");
        c.set(4, missing);
        suite.compare(*s, fn, {.reply = call(), .fault = true});
    }
    void viaRegistration() {
        test();
        c.put8(contracts + 56, 20);
        test();
        primary = 0;
        test();
        primary = contracts;
        club = from;
        test();
        c.put32(bid + 4, list);
        c.put8(contracts + 56, 0x86);
        test();
    }
    void counters(bool french) {
        if (!french) {
            primary = 0;
            test();
            primary = contracts;
        }
        test();
        slot = 3;
        test(9);
        slot = 1;
        test();
        c.put8(totals, french ? 1 : 2);
        test(french ? 16 : 14);
        if (french) {
            c.put8(bid + 55, 0x80);
            test();
            c.put8(totals + 1, 1);
            test(15);
        }
        club = from;
        test();
        c.put32(bid + 4, list);
        test();
        c.put8(totals + 16, french ? 1 : 2);
        test(french ? 16 : 14);
        c.put16(list, 0x1ff);
        test();
    }
    void italian() {
        for (Word team : {to, from}) {
            club = team;
            if (team == from) {
                test();
                c.put32(bid + 4, list);
            }
            for (slot = 0; slot < 5; ++slot) {
                test(slot == 2 || slot == 3 || (slot == 4 && team == to) ? 9 : 0);
                if (slot == 2 && team == to) {
                    c.put8(bid + 55, 1);
                    test();
                }
            }
        }
    }
};

void check() {
    for (const auto& [pc, fn] : std::initializer_list<std::pair<Word, Rewrite>>{
             {0x105bd960, proposal<argentina>}, {0x105be000, proposal<belgium>}, {0x105bfa10, proposal<france>},
             {0x105c0630, proposal<germany>}, {0x105c13e0, proposal<italy>}}) {
        OfferCase t(pc, fn);
        if (fn == proposal<argentina> || fn == proposal<france>) t.counters(fn == proposal<france>);
        else if (fn == proposal<italy>) t.italian();
        else t.viaRegistration();
        t.probes();
    }
}
} // namespace offers
