#include "fixture.hpp"
#include "compat/ruling_body/reset.hpp"
namespace cm::checks::rulebooks {
void check_reset() {
    for (Word ref : {0u, directory, directory + 16}) {
        for (unsigned mask = 0; mask < 4; mask++) {
            auto s = input(0x105bbd40);
            guest::Cpu c(*s);
            c.put32(book + 20, 6);
            c.put32(book + 24, mask & 1 ? ~0u : 7);
            c.put32(book + 28, mask & 2 ? ~0u : 6);
            c.put8(directory + 8, 0x82);
            c.put8(directory + 24, 0x7f);
            const int years = mask == 3 ? 4 : 2;
            for (int n = 0; n < 6; n++) {
                const Word row = bookings + 16 * n;
                c.put32(row, Word(n - 1));
                c.put16(row + 4, 0x308);
                c.put16(row + 6, n == 1 ? 0xffff : n);
                c.put16(row + 8, 0x3777);
                c.put8(row + 12, 0xfe);
                c.put16(bans + 24 * n + 6, n == 5 ? 0xfffa : 2001 - years + n - 3);
            }
            const auto reply = [=](State& st, Word target, unsigned) -> Word {
                guest::Cpu cpu(st);
                switch (target) {
                case 0x100e0090:
                    require(cpu.r(3) == manager && cpu.r(4) + 1 == cpu.r(5) && (cpu.r(5) == 2 || cpu.r(5) == 3),
                            "Expired suspension");
                    return 0;
                case 0x100e70b0:
                    require(cpu.r(3) == manager && cpu.r(4) < 3 && cpu.r(5) == 0xff, "Retired player");
                    return ref;
                case 0x100e7080:
                    require(cpu.r(3) == manager && cpu.r(4) < 3 && cpu.r(5) == 0xff && cpu.r(6) == 0x82 &&
                                cpu.r(7) == ~0u,
                            "Remove association");
                    return 0;
                case 0x105bd320:
                    require(cpu.r(3) == book, "Compact after reset");
                    return 0x900033;
                default:
                    throw std::runtime_error("Unknown season service");
                }
            };
            auto result = exercise(*s, owner::reset_book, reply);
            guest::Cpu out(*result);
            require(out.r(3) == 0x900033, "Compaction reply lost");
            for (int n = 0; n < 6; n++) {
                const Word row = bookings + 16 * n;
                if (n < 4)
                    require(out.u32(row) == ~0u && out.u16(row + 4) == 0x308, "Free row");
                else
                    require(out.u32(row) == Word(n - 1) && !out.u16(row + 4) && !out.u16(row + 8) &&
                                out.u8(row + 12) == 2,
                            "Carried ban");
            }
            if (ref == directory) require(out.u32(ref + 12) == ~0u, "Existing association not cleared");
            if (!mask) {
                suite.compare(*s, owner::reset_book, {.reply = reply, .change = replace_at(bookings, book + 20, 1)});
                c.put32(book + 12, invalid);
                suite.compare(*s, owner::reset_book, {.reply = reply, .fault = true});
                c.put32(book + 20, ~0u);
                exercise(*s, owner::reset_book, reply);
            }
        }
    }
}
} // namespace cm::checks::rulebooks
