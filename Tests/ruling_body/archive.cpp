#include "fixture.hpp"
#include "compat/ruling_body/archive.hpp"

namespace cm::checks::rulebooks {
namespace {
constexpr Word file = fixture + 0x3100, handle = fixture + 0x3150, wire = fixture + 0x4200, sink = fixture + 0x4900;
constexpr Word stadiums = 0x11100400, competitions = 0x22330044, clubs = 0x77788812;
constexpr Word member_read = 0x10747a80, member_write = 0x10747cc0;
struct Transfer {
    bool load;
    int rows = 2, count = 2;
    Word fail = 0, extension = 0x555580;
    bool no_list = false;
    Word row_bytes() const { return 16 * Word(rows); }
    Word count_offset() const { return 4 + row_bytes(); }
    Word block() const { return count_offset() + 2; }

    auto original() const {
        auto s = input(load ? 0x105bb540 : 0x105bb8a0);
        guest::Cpu c(*s);
        c.set(4, file);
        c.put32(file, handle);
        c.put32(handle, 0);
        c.put32(toc - 0x7be8, staff);
        c.put32(staff, clubs);
        c.put32(toc - 0x7548, staff + 4);
        c.put32(staff + 4, stadiums);
        c.put32(toc - 0x7bbc, staff + 8);
        c.put32(staff + 8, competitions);
        c.put32(table + 0x20, 0x123000);
        c.put32(table + 0x60, 0x123000);
        c.put32(table + 0x64, 0x123800);
        c.put32(table + 0x24, 0x123800);
        c.put32(book + 8, no_list ? 0 : reports);
        c.put32(book + 20, load ? 9 : Word(rows));
        c.put32(book + 12, load ? 0 : bookings);
        c.put16(reports, load ? 0 : Word(count));
        c.put32(reports + 4, pending);
        c.put32(wire, Word(rows));
        if (rows < 0 || rows > 2) return s;
        for (Word k = 0; k < row_bytes(); ++k) c.put8(wire + 4 + k, 0x13 + 31 * k);
        c.put16(wire + count_offset(), Word(count));
        for (Word i = 0; i < 2; ++i) {
            auto at = wire + block() + i * 120;
            for (Word k = 0; k < 120; ++k) c.put8(at + k, 0xfd - 11 * k + i);
            c.put32(at + 0x24, i + 1);
            c.put32(at + 0x28, ~i);
            c.put32(at + 0x30, 7 + i);
            c.put32(at + 0x34, 0x80000001u - i);
        }
        if (!load) {
            if (rows) s->memory.copy_in(bookings, s->memory.copy_out(wire + 4, row_bytes()));
            s->memory.copy_in(pending, s->memory.copy_out(wire + block(), 240));
        }
        return s;
    }

    Word transfer(State& s, guest::Cpu& c) const {
        const auto pos = c.u32(handle);
        const auto width = c.r(4), n = c.r(5);
        require(c.r(6) == handle, "Discipline archive handle");
        Word failure;
        if (!pos) {
            require(c.r(3) == book + 20 && width == 4 && n == 1, "Stored booking count");
            failure = load ? 0x5f : 0xae;
        } else if (pos == 4 && rows) {
            require(c.r(3) == bookings && width == 16 && n == Word(rows), "Booking array member");
            failure = load ? 0x74 : 0xb8;
        } else if (pos == count_offset()) {
            require(c.r(3) == c.sp() + 0x38 && width == 2 && n == 1, "Stored hearing count");
            failure = load ? 0x7e : 0xc7;
        } else {
            require((pos == block() || pos == block() + 120) && width == 120 && n == 1 &&
                        c.r(3) == (load ? c.sp() + 0x104 : pending + (pos - block())),
                    "Serialized hearing");
            failure = load ? 0x8b : 0xd5;
            if (pos == block()) failure = 0; // truncate only the second report
        }
        const bool partial = failure && fail == failure;
        const Word size = width * n - (partial ? 1 : 0);
        const Word dest = load ? c.r(3) : sink + pos;
        const Word src = load ? wire + pos : c.r(3);
        s.memory.copy_in(dest, s.memory.copy_out(src, size));
        c.put32(handle, pos + size);
        return n - partial;
    }

    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        if (target == (load ? member_read : member_write)) return transfer(s, c);
        switch (target) {
        case 0x10775130:
            require(load && c.r(3) == row_bytes(), "Booking allocation");
            return fail == 0x6c ? 0 : bookings;
        case 0x10715880:
            require(load && (c.r(3) == c.sp() + 0x108 || c.r(3) == c.sp() + 0x11c), "Dates in hearing buffer");
            c.put32(c.r(3), 0x11119999);
            return c.r(3);
        case 0x10738d10: {
            const auto i = c.u16(reports);
            require(load && c.r(3) == reports && c.r(4) == c.sp() + 0x104 && c.r(5) == 120 && i < 2,
                    "Hearing list append");
            s.memory.copy_in(pending + i * 120, s.memory.copy_out(c.r(4), 120));
            c.put16(reports, i + 1);
            return 0;
        }
        case 0x10738e00: {
            require(!load && c.r(3) == reports, "Hearing cursor");
            const auto result = c.u32(reports + 12);
            c.put32(reports + 12, result == pending ? pending + 120 : 0);
            return result;
        }
        case 0x10781320:
            require(c.r(3) == book && c.r(4) == file && c.r(12) == (load ? 0x123000u : 0x123800u),
                    "Rulebook extension");
            c.put32(c.sp() + 0x14, toc);
            c.set(2, 0xbade0011);
            return extension;
        default:
            switch (fail) {
            case 0x5f:
                return alert(s, target, fail, 0xe4, 0x5c);
            case 0x6c:
                return alert(s, target, fail, 0xc4, 0x54);
            case 0x74:
                return alert(s, target, fail, 0xa4, 0x4c);
            case 0x7e:
                return alert(s, target, fail, 0x84, 0x44);
            case 0x8b:
                return alert(s, target, fail, 0x64, 0x3c);
            case 0xae:
                return alert(s, target, fail, 0xbc, 0x54);
            case 0xb8:
                return alert(s, target, fail, 0x9c, 0x4c);
            case 0xc7:
                return alert(s, target, fail, 0x7c, 0x44);
            case 0xd5:
                return alert(s, target, fail, 0x5c, 0x3c);
            default:
                throw std::runtime_error("Unexpected archive service");
            }
        }
    }
    void verify() const {
        auto s = original();
        const auto rewrite = load ? owner::read_book : owner::write_book;
        auto result = exercise(*s, rewrite, *this);
        guest::Cpu c(*result);
        const Word expected = load ? Word(!fail && std::int8_t(extension) != 0) : (fail ? 0x55555555u : extension);
        require(c.r(3) == expected && c.r(2) == toc && c.u8(running) == !fail, "Archive result, TOC or stop flag");
        if (!load) {
            const auto actual = c.u32(handle);
            require(actual == 0 || result->memory.copy_out(sink, actual) == s->memory.copy_out(wire, actual),
                    "Save bytes");
            if (!fail) require(actual == block() + (count ? 240u : 0u), "Report cursor controls save size");
        } else if (!fail || fail == 0x8b) {
            require(c.u32(book + 20) == Word(rows), "Restored row count");
            if (rows)
                require(result->memory.copy_out(bookings, row_bytes()) == s->memory.copy_out(wire + 4, row_bytes()),
                        "Restored rows");
            const int expected_reports = fail ? 1 : std::max(0, count);
            require(c.u16(reports) == expected_reports, "Restored hearing count");
            for (int i = 0; i < expected_reports; i++) {
                const auto address = pending + 120 * i;
                const auto stored = wire + block() + 120 * i;
                require(c.u32(address + 0x38) == competitions + 0x6c * (1 + i) &&
                            c.u32(address + 0x3c) == stadiums - 0x50 * (1 + i) &&
                            c.u32(address + 0x40) == clubs + 0x248 * (7 + i) &&
                            c.u32(address + 0x44) == clubs + 0x248 * (1 - i),
                        "Restored references");
                for (unsigned j = 0; j < 120; j++)
                    if (j < 0x38 || j >= 0x48) require(c.u8(address + j) == c.u8(stored + j), "Changed hearing bytes");
            }
        }
        if (!fail && count == 2 && rows == 2) {
            suite.compare(*s, rewrite, {.reply = *this, .change = replace_at(file, book, table + 0x40)});
            guest::Cpu(*s).put32(book, invalid);
            suite.compare(*s, rewrite, {.reply = *this, .fault = true});
        }
    }
};
} // namespace
void check_archive() {
    for (Word fail : {0u, 0x5fu, 0x6cu, 0x74u, 0x7eu, 0x8bu}) Transfer{true, 2, 2, fail}.verify();
    for (Word fail : {0u, 0xaeu, 0xb8u, 0xc7u, 0xd5u}) Transfer{false, 2, 2, fail}.verify();
    Transfer{true, 0, 0, 0, 0x100}.verify();
    Transfer{true, 1, -1}.verify();
    Transfer{true, -1, 0, 0x6c}.verify();
    Transfer{true, 0x10000001, 0, 0x6c}.verify();
    Transfer{false, 0, 0, 0, 42, true}.verify();
    Transfer{false, 1, 0}.verify();
    Transfer{false, 2, 1}.verify();
    Transfer{false, 2, -1}.verify();
}
} // namespace cm::checks::rulebooks
