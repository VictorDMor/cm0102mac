#include "fixture.hpp"
#include "compat/ruling_body/bookings.hpp"

namespace cm::checks::rulebooks {
namespace {
constexpr Word moved = fixture + 0x3700;
void lookup() {
    struct Query {
        int row;
        Word create = 0;
        Word existing = 0;
        Word index = 0x82;
        Word base = bookings;
        Word size = 2;
        Word allocation = moved;
    };
    for (Query q : {Query{0}, Query{2}, Query{3}, Query{-2}, Query{4}, Query{-1, 0x100}, Query{-1, 0x80},
                    Query{-1, 1, directory, 0x81}, Query{-1, 1, directory}, Query{-1, 1, 0, 0, bookings, 4},
                    Query{-1, 1, 0, 0, bookings, 4, 0}, Query{-1, 1, 0, 0, 0, 4}, Query{-1, 1, 0, 0, 0, 4, 0}}) {
        auto s = input(0x105bc2b0);
        guest::Cpu c(*s);
        c.set(5, q.create);
        c.put32(book + 12, q.base);
        c.put32(book + 20, q.size);
        c.put8(directory + 8, q.index);
        const auto reply = [=](State& st, Word entry, unsigned) -> Word {
            guest::Cpu cpu(st);
            switch (entry) {
            case 0x100e7040:
                require(cpu.r(3) == manager && cpu.r(4) == person && cpu.r(5) == 0xff && cpu.r(6) == 0x82,
                        "Index lookup");
                return Word(q.row);
            case 0x100e70b0:
                return q.existing;
            case 0x10775130:
                require(!q.base && cpu.r(3) == 104 * 16, "First allocation size");
                return q.allocation;
            case 0x107751b0:
                require(cpu.r(3) == bookings && cpu.r(4) == 104 * 16, "Row growth size");
                return q.allocation;
            case 0x10778300:
                require(!cpu.r(4) && cpu.r(5) == 16, "Cleared row size");
                for (Word j = 0; j < 16; ++j) cpu.put8(cpu.r(3) + j, 0);
                return cpu.r(3);
            case 0x100e7080:
                require(cpu.r(3) == manager && cpu.r(4) == person && cpu.r(5) == 0xff && cpu.r(6) == 0x82 &&
                            cpu.r(7) == (q.row == -1 ? q.size : ~0u),
                        "Row or stale index registration");
                return 42;
            default:
                return q.allocation ? alert(st, entry, 0x295, 0x68, 0x40) : alert(st, entry, 0x2b0, 0x48);
            }
        };
        auto result = exercise(*s, owner::find_booking, reply);
        guest::Cpu out(*result);
        if (q.row == -1 && (q.create & 255) && q.allocation) {
            auto row = (q.size == 4 ? moved : q.base) + q.size * 16;
            require(out.r(3) == row && out.u32(row) == person && out.u16(row + 6) == 0xffff &&
                        out.u32(book + 20) == q.size + 1,
                    "New booking");
            if (q.size == 2) {
                suite.compare(*s, owner::find_booking,
                              {.reply = reply, .change = replace_at(book + 20, book + 12, bookings + 0x100)});
                c.put32(book + 12, invalid);
                suite.compare(*s, owner::find_booking, {.reply = reply, .fault = true});
            }
        } else {
            require(out.r(3) == (q.row >= 0 && q.row < 4 ? bookings + 16 * q.row : 0), "Booking capacity boundary");
            if (!q.allocation)
                require(!out.u8(running) && !out.u32(book + 12) && out.u32(book + 16) == 104, "Failed expansion");
        }
    }
}
void compact_rows() {
    for (Word ref : {0u, directory, directory + 16}) {
        for (int size : {-1, 0, 1, 4}) {
            auto s = input(0x105bd320);
            guest::Cpu c(*s);
            c.put32(book + 20, Word(size));
            c.put32(bookings, 7);
            c.put32(bookings + 16, ~0u);
            c.put32(bookings + 32, 0);
            c.put32(bookings + 48, 9);
            c.put8(directory + 8, 0x82);
            c.put8(directory + 24, 0x83);
            const auto reply = [=](State& st, Word entry, unsigned) -> Word {
                guest::Cpu cpu(st);
                switch (entry) {
                case 0x10739ef0:
                    require(cpu.r(3) + 16 == cpu.r(4) && cpu.r(5) == 16, "Moved booking size");
                    st.memory.copy_in(cpu.r(3), st.memory.copy_out(cpu.r(4), 16));
                    return cpu.r(3);
                case 0x100e70b0:
                    return ref;
                case 0x100e7080:
                    require(cpu.r(7) == (cpu.r(4) == 9 ? 2u : 1u), "Index after compaction");
                    return 0;
                case 0x107751b0:
                    require(cpu.r(4) == (100 + cpu.u32(book + 20)) * 16, "Spare rows");
                    return ref == directory + 16 ? 0 : moved;
                default:
                    return alert(st, entry, 0x594);
                }
            };
            auto result = exercise(*s, owner::compact, reply);
            guest::Cpu out(*result);
            if (size == 4) {
                require(out.u32(book + 20) == 3 && out.u32(bookings + 16) == 0 && out.u32(bookings + 32) == 9,
                        "Compact holes");
                if (ref == directory) require(out.u32(directory + 12) == 2, "Reused discipline index");
                suite.compare(*s, owner::compact, {.reply = reply, .change = replace_at(bookings, book + 20, 1)});
                c.put32(book + 12, invalid);
                suite.compare(*s, owner::compact, {.reply = reply, .fault = true});
            }
        }
    }
}
} // namespace
void check_bookings() {
    lookup();
    compact_rows();
}
} // namespace cm::checks::rulebooks
