namespace swaps {
using namespace registration;
using offers::bid;
using offers::list;

struct Swap : offers::OfferCase {
    using OfferCase::OfferCase;

    void exchanges(std::initializer_list<Word> ids) {
        c.put32(bid + 4, list);
        c.put16(list, ids.size());
        Word next = 0;
        for (auto id : ids) {
            const Word item = list + 32 + id * 16;
            c.put32(item, id);
            c.put32(item + 4, next);
            next = item;
        }
        c.put32(list + 4, next);
        c.put32(list + 12, missing);
    }
    void squad(Word team, Word size) {
        c.put32(team + 152, invalid);
        c.put32(team + 156, unrestricted);
        c.put32(team + 160, exemptPlayer);
        for (Word i = 0; i < 8; ++i) c.put32(team + 164 + 4 * i, i < size ? member : 0);
    }
    void incoming(bool jp, bool pt) {
        primary = 0;
        counts = false;
        test();
        primary = contracts;
        counts = true;
        if (!jp) {
            exempt = true;
            test();
            exempt = false;
        }
        slot = 3;
        test(9);
        slot = 0;
        test();
        if (jp || pt) {
            squad(to, jp ? 3 : 5);
            test();
            squad(to, jp ? 4 : 6);
            test(jp ? 17 : 21);
        }
        exchanges({4, 3, 1});
        test();
        exchanges({});
        if (!jp) {
            squad(to, 0);
            c.put32(tier, 2);
            test();
            c.put32(tier, 3);
            test(pt ? 0 : 21);
            c.put32(to + 48, 0);
            test();
            c.put32(to + 48, tier);
        }
    }
    void outgoing(bool jp, bool pt) {
        club = from;
        c.put32(bid + 4, 0);
        test();
        exchanges({});
        slot = 3;
        test(9);
        slot = 0;
        test();
        counts = false;
        test();
        counts = true;
        exchanges({1});
        if (jp) {
            squad(from, 0);
            test();
            squad(from, 4);
            test(17);
            counts = false;
            test();
        } else {
            c.put32(tier, 1);
            exempt = true;
            test();
            exempt = false;
            exchanges({1, 2});
            test();
            c.put32(tier, 2);
            test();
            c.put32(tier, 3);
            test(pt ? 0 : 21);
            c.put32(to + 48, 0);
            test();
            c.put32(to + 48, tier);
            if (pt) {
                // None of the four occupants is restricted. The departing
                // player is, and the original tests that same player four
                // times. With a net addition of one, the fourth exceeds 4.
                c.put32(staff + 12, nations + 296);
                for (Word i = 0; i < 4; ++i) {
                    const Word local = staff + (i + 5) * 112;
                    c.put32(local, i + 5);
                    c.put32(local + 12, nations);
                    c.put32(from + 152 + 4 * i, local);
                }
                c.put32(from + 152 + 49 * 4, invalid);
                auto refused = test(21);
                require(Cpu(*refused).u32(offers::cache + 4) == 8, "Four repeated classification pairs");
                counts = false;
                test();
                counts = true;
                exempt = true;
                test();
            }
        }
    }
};

void check() {
    for (const auto& [pc, fn] : std::initializer_list<std::pair<Word, Rewrite>>{
             {0x105c1fe0, exchangeProposal<japan>}, {0x105c2d90, exchangeProposal<portugal>},
             {0x105c3db0, exchangeProposal<spain>}}) {
        Swap t(pc, fn);
        t.incoming(fn == exchangeProposal<japan>, fn == exchangeProposal<portugal>);
        t.outgoing(fn == exchangeProposal<japan>, fn == exchangeProposal<portugal>);
        t.probes();
    }
}
} // namespace swaps
