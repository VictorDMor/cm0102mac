#include "fixture.hpp"
#include "compat/virtual_staff/positions.hpp"
namespace cm::checks::virtuals {
namespace {
constexpr Word staff = fixture + 0x1400, attributes = fixture + 0x1501;
void positions() {
    constexpr Word root = 0x10431260;
    auto t = input(root);
    guest::Cpu c(*t);
    c.set(4, staff);
    c.put32(staff + 0x14, 0);
    suite.compare(*t, owner::classify_position, {.repeat_unobserved = true});
    c.put32(staff + 0x14, attributes);
    for (unsigned bits = 0; bits < 512; ++bits) {
        for (unsigned b = 0; b < 9; ++b) c.put8(attributes + 0xf + b + (b >= 7), 14 + ((bits >> b) & 1));
        c.put8(attributes + 0x16, 0xff);
        suite.compare(*t, owner::classify_position, {.mutation = bits > 1, .repeat_unobserved = true});
    }
    for (unsigned role : {0x10u, 0x13u}) {
        for (unsigned n = 15; n <= 24; ++n) c.put8(attributes + n, 0);
        c.put8(attributes + role, 20);
        for (unsigned b = 0; b <= 255; ++b) {
            c.put8(attributes + 0x17, b);
            auto r = suite.compare(*t, owner::classify_position, {.mutation = true});
            const bool right = b >= 15 && b < 128;
            require(guest::Cpu(*r).r(3) == (role == 0x10 ? (right ? 2u : 3u) : (right ? 6u : 5u)),
                    "Signed right rating");
        }
    }
    suite.compare(*t, owner::classify_position, {.change = [](State& s, Effects& e, Word at, unsigned) {
        if (at == attributes + 0xf && !e.mutated) {
            e.mutated = true;
            guest::Cpu(s).put8(attributes + 0x11, 15);
        }
    }});
    c.put32(staff + 0x14, invalid);
    suite.compare(*t, owner::classify_position, {.fault = true});
    c.set(4, invalid);
    suite.compare(*t, owner::classify_position, {.fault = true});
    suite.report(root, 68, {});
}
void assignments() {
    constexpr Word root = 0x10430880;
    auto t = input(root);
    guest::Cpu c(*t);
    c.set(4, club);
    c.put32(toc - 0x7be4, cells);
    c.put32(cells, 100);
    for (Word slot : {0u, 11u, 49u}) {
        for (unsigned i = 0; i < 50; ++i) c.put32(club + 0x98 + 4 * i, 0);
        suite.compare(*t, owner::assigned_squad);
        c.put32(club + 0x98 + 4 * slot, staff);
        for (Word employee : {99u, 100u, 101u, UINT32_MAX, 0x7fffffffu})
            for (Word a : {0u, club})
                for (Word b : {0u, club}) {
                    c.put32(staff, employee);
                    c.put32(staff + 0x20, a);
                    c.put32(staff + 0x24, b);
                    auto r = suite.compare(*t, owner::assigned_squad, {.mutation = true, .repeat_unobserved = true});
                    require(guest::Cpu(*r).r(3) == (std::int32_t(employee) >= 100 && (a == club || b == club)),
                            "Stale squad member");
                }
    }
    c.put32(club + 0x98, staff + 0x70);
    c.put32(staff + 0x70, 104);
    c.put32(staff + 0x70 + 0x24, club);
    c.put32(staff + 0x24, 0);
    c.put32(staff + 0x20, 0);
    auto last = suite.compare(*t, owner::assigned_squad);
    require(!guest::Cpu(*last).r(3), "Foreign link after positive match");
    suite.compare(*t, owner::assigned_squad, {.change = [](State& s, Effects& e, Word at, unsigned) {
        if (!e.mutated && at == staff + 0x24) {
            e.mutated = true;
            guest::Cpu(s).put32(staff + 0x20, club);
        }
    }});
    c.put32(club + 0x98 + 49 * 4, invalid);
    suite.compare(*t, owner::assigned_squad, {.fault = true});
    c.put32(toc - 0x7be4, invalid);
    suite.compare(*t, owner::assigned_squad, {.fault = true});
    suite.report(root, 33, {});
}
} // namespace
void check_positions() {
    positions();
    assignments();
}
} // namespace cm::checks::virtuals
