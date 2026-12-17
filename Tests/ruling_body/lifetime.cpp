#include "fixture.hpp"
#include "compat/ruling_body/lifetime.hpp"
namespace cm::checks::rulebooks {
void check_lifetime() {
    for (Word list : {0u, reports}) {
        for (Word load : {0u, 0x100u, 0x80u}) {
            auto s = input(0x105bb3e0);
            guest::Cpu c(*s);
            c.set(4, load ? directory : 0);
            const auto reply = [=](State& st, Word target, unsigned) -> Word {
                guest::Cpu cpu(st);
                switch (target) {
                case 0x10773520:
                    require(cpu.r(3) == 16, "Report list allocation");
                    return list;
                case 0x10738c00:
                    require(list && cpu.r(3) == list, "Report list initialization");
                    return list + 1;
                case 0x105bb540:
                    require(cpu.r(3) == book && cpu.r(4) == directory && cpu.u32(book + 8) == list &&
                                !cpu.u32(book + 12) && !cpu.u32(book + 16) && !cpu.u32(book + 20),
                            "Book before load");
                    return load;
                default:
                    return alert(st, target, 0x36);
                }
            };
            auto result = exercise(*s, owner::construct, reply);
            guest::Cpu out(*result);
            require(out.r(3) == book && out.u32(book + 8) == list && out.u8(running) == (load != 0x100),
                    "Constructed book");
            suite.compare(*s, owner::construct,
                          {.reply = reply, .change = replace_at(toc - 0x436c, toc - 0x5ef8, table + 8)});
            c.set(3, invalid);
            suite.compare(*s, owner::construct, {.reply = reply, .fault = true});
        }
    }
    for (Word flags : {0u, 0x10001u, 0xffffu}) {
        for (unsigned mask = 0; mask <= 4; ++mask) {
            auto s = input(0x105bb4c0);
            guest::Cpu c(*s);
            c.set({{3, mask == 4 ? 0 : book}, {4, flags}});
            if (mask & 1) c.put32(book + 8, 0);
            if (mask & 2) c.put32(book + 12, 0);
            const auto reply = [=](State& st, Word entry, unsigned) -> Word {
                guest::Cpu cpu(st);
                switch (entry) {
                case 0x10738c20:
                    require(cpu.r(3) == reports && cpu.r(4) == 1, "Destroy report list");
                    break;
                case 0x10775170:
                    require(cpu.r(3) == bookings, "Release bookings");
                    break;
                case 0x107735a0:
                    require(cpu.r(3) == book && std::int16_t(flags) > 0, "Release book");
                    break;
                default:
                    throw std::runtime_error("Unexpected book destructor");
                }
                return 0;
            };
            auto result = exercise(*s, owner::release, reply);
            require(guest::Cpu(*result).r(3) == c.r(3), "Returned rulebook receiver");
            if (!mask) {
                suite.compare(*s, owner::release, {.reply = reply, .change = replace_at(book + 8, book + 12, 0)});
                c.set(3, invalid);
                suite.compare(*s, owner::release, {.reply = reply, .fault = true});
            }
        }
    }
}
} // namespace cm::checks::rulebooks
