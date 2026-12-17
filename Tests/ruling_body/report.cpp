#include "fixture.hpp"
#include "compat/ruling_body/report.hpp"

namespace cm::checks::rulebooks {
void check_report() {
    auto s = input(0x105bd010);
    guest::Cpu c(*s);
    c.set({{4, pending}, {5, person}});
    c.put16(today, 0xfe00);
    c.put8(today + 4, 0xfa);
    for (Word mode : {0x44ff00u, 0x9980u}) {
        c.set(6, mode);
        for (int code : {-1, 8, 9, 10, 11, 12, 13, 127}) {
            const Word card = code & 1;
            c.put8(person + 0x2c, card);
            c.put8(person + 0x2e, 0xff);
            c.put8(person + 0x2f, 0xff);
            c.put8(person + 0x2e + card, Word(code));
            c.put8(person + 0x48, card);
            for (int severity : {-128, -10, -5, -1, 0, 2, 3, 4, 5, 7, 8, 9, 12, 13, 14, 15, 16, 17, 20, 127}) {
                c.put8(book + 6, Word(severity));
                auto result = exercise(*s, owner::make_report, {});
                guest::Cpu out(*result);
                const bool accepted = (code == 9 || code == 10) ? severity >= 3 : code == 11 || code == 12;
                require(out.r(3) == accepted, "Disciplinary reason");
                if (accepted) {
                    require(out.u32(pending + 0x20) == 3 && out.u8(pending + 0x74) == !card &&
                                out.u8(pending + 0x10) == 3,
                            "Report origin");
                    require(out.u16(pending + 4) == 0xfe00 && out.u16(pending + 6) == 2001 &&
                                out.u8(pending + 8) == 0xfa,
                            "Report date");
                } else if (code < 9 || code > 12)
                    break;
            }
        }
    }
    c.put8(person + 0x2c, 2);
    exercise(*s, owner::make_report, {});
    c.put8(person + 0x2c, 0);
    c.put8(person + 0x2e, 11);
    suite.compare(*s, owner::make_report, {.change = replace_at(today + 2, person, 0x80000000)});
    c.set(4, person);
    exercise(*s, owner::make_report, {});
    c.set(4, fixture + 0x5fe0);
    suite.compare(*s, owner::make_report, {.fault = true});
    c.set(3, invalid);
    suite.compare(*s, owner::make_report, {.fault = true});
}
} // namespace cm::checks::rulebooks
