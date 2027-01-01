#pragma once
#include "records.hpp"
#include "contract_manager_adapter.hpp"
#include "date_adapter.hpp"

namespace cm::aot::staff_records {
// A staff history entry is 60 bytes. Its event code determines which
// words after the date and club key are set. Other words survive reuse.
struct Event : Method {
    using Method::Method;
    static constexpr Word club = 8, type = 12, data = 16;
    Word at(Word offset = 0x38) const { return c.sp() + offset; }
    void initialize(Word back, Word offset = 0x38) {
        c.set(3, at(offset));
        owned<try_modern_date>(0x10715880, back);
    }
    void append(Word back) { owned<try_modern_staff_records>(0x10388860, back); }
    void submit(Word person, Word back, Word offset = 0x38) {
        c.set({{3, records.address}, {4, person}, {5, at(offset)}});
        append(back);
    }
    void indirect(Word from, Word to) {
        c.set(0, c.u32(from));
        c.put32(to, c.r(0));
    }
    void optionalClub(Word address, Word offset = 0x38) {
        c.set(0, address ? c.u32(address) : Word(-1));
        c.put32(at(offset) + club, c.r(0));
    }
    void name(unsigned reg, Word person, Word target) {
        for (Word i : {0, 4, 8}) {
            c.set(reg, c.u32(person + 40 + i));
            indirect(c.r(reg) + 32, target + i);
        }
    }
    void header(Word date, Word code, Word offset = 0x38, unsigned compare = 0) {
        c.set(3, c.u8(date + 4));
        c.set(0, code);
        c.set(5, c.u16(date + 2));
        if (compare) c.compare_logical(0, c.r(compare), 0);
        c.set(4, Word(c.i16(date)));
        c.put16(at(offset) + 2, c.r(5));
        c.put16(at(offset), c.r(4));
        c.put8(at(offset) + 4, c.r(3));
        c.put8(at(offset) + type, code);
    }
    void managerHeader(Word code, unsigned subject = 0) {
        c.set(6, c.u8(c.r(31) + 4));
        c.set(0, code);
        c.set(5, c.u16(c.r(31) + 2));
        c.set(3, records.address);
        c.set(7, Word(c.i16(c.r(31))));
        if (subject) c.set(4, c.r(subject));
        c.put16(at() + 2, c.r(5));
        c.set(5, at());
        c.put16(at(), c.r(7));
        c.put8(at() + 4, c.r(6));
        c.put8(at() + type, code);
    }
    void managerNote(Word person, Word code, Word back) {
        c.compare_logical(0, c.r(30), 0);
        if (!c.r(30)) return;
        c.set(4, c.u32(c.r(30) + 144));
        c.compare_logical(0, c.r(4), 0);
        if (!c.r(4)) return;
        managerHeader(code);
        indirect(c.r(30), at() + club);
        indirect(person, at() + data);
        name(6, person, at() + data + 4);
        if (code == 105) indirect(c.r(29), at() + data + 16);
        append(back);
    }
    // Club entries omit the club key. Their type is four bytes
    // earlier than in the corresponding staff record.
    void clubHeader(Word offset, Word code, unsigned day, unsigned year, unsigned leap, unsigned team) {
        c.set(6, c.u8(c.r(leap)));
        c.set(0, code);
        c.set(5, c.u16(c.r(year)));
        c.set(3, records.address);
        c.set(7, Word(c.i16(c.r(day))));
        c.set(4, c.r(team));
        c.put16(at(offset) + 2, c.r(5));
        c.set(5, at(offset));
        c.put16(at(offset), c.r(7));
        c.put8(at(offset) + 4, c.r(6));
        c.put8(at(offset) + 8, code);
    }
    void submitClub(Word back) { owned<try_modern_staff_records>(0x10388920, back); }

    void cap() {
        save<32>();
        spill(31);
        c.set(31, c.toc(-0x7b80));
        spill(30);
        c.set(30, c.r(5));
        spill(29);
        c.set(29, c.r(4));
        spill(28);
        c.set(28, records.address);
        push(0x80);
        initialize(0x10385a14);
        header(c.r(31), 6);
        c.set(3, c.u32(c.r(29) + 36));
        c.compare_logical(0, c.r(3), 0);
        optionalClub(c.r(3));
        c.set(0, c.u32(c.r(30)));
        c.set({{3, records.address}, {4, c.r(29)}, {5, at()}});
        c.put32(at() + data, c.r(0));
        c.set(0, Word(std::int8_t(c.i16(c.r(29) + 92))));
        c.put32(at() + data + 4, c.r(0));
        append(0x10385a78);
        restore<28>(0x80);
    }

    void freeTransfer() {
        save<32>();
        spill(31);
        c.set(31, c.toc(-0x7b80));
        spill(30);
        c.set(30, c.toc(-0x7b78));
        spill(29);
        c.set(29, c.r(4));
        spill(28);
        c.set(28, records.address);
        push(0x80);
        initialize(0x10386394);
        c.set(3, c.toc(-0x7b7c));
        c.set(4, c.r(29));
        c.set(3, c.u32(c.r(3)));
        owned<try_modern_contract_manager>(0x10082f20, 0x103863a4);
        c.compare_logical(0, c.r(3), 0);
        c.put32(c.r(30), c.r(3));
        if (c.r(3)) {
            c.set(0, c.u32(c.r(3) + 4));
            c.set(3, c.toc(-0x7be8));
            c.set(0, c.r(0) * 584);
            c.set(3, c.u32(c.r(3)));
            c.set(30, c.r(3) + c.r(0));
        } else c.set(30, 0);
        managerNote(c.r(29), 104, 0x10386440);
        header(c.r(31), 103, 0x38, 30);
        optionalClub(c.r(30));
        submit(c.r(29), 0x1038648c);
        restore<28>(0x80);
    }

    void onLoan() {
        save<27>();
        c.set(31, c.toc(-0x7b80));
        c.set({{27, records.address}, {28, c.r(4)}, {29, c.r(5)}, {30, c.r(6)}});
        push(0x90);
        initialize(0x103864dc);
        managerNote(c.r(28), 105, 0x10386558);
        managerHeader(106, 28);
        // The optional manager note checks the destination. The player's
        // record below reads both keys unconditionally.
        indirect(c.r(30), at() + club);
        indirect(c.r(29), at() + data);
        append(0x10386598);
        finish<27>(0x90, c.r(3));
    }

    void selected() {
        save<23>();
        c.set(31, c.r(4));
        record(c.r(31));
        c.set(27, c.toc(-0x7b80));
        c.set(28, c.toc(-0x7ba8));
        c.set(30, records.address);
        c.set(29, c.toc(-0x4d94));
        c.set({{23, c.r(5)}, {24, c.r(6)}, {25, c.r(7)}, {26, c.r(8)}});
        push(0xc0);
        if (c.r(31)) c.compare_logical(0, c.r(24), 0);
        if (!c.r(31) || !c.r(24)) {
            alert(29, 28, {0x7ee, 0x40, 0x38, 0x10385428});
            stop(3, false);
        } else {
            initialize(0x10385470, 0x60);
            header(c.r(27), 50, 0x60, 23);
            optionalClub(c.r(23), 0x60);
            c.set(4, c.u32(c.r(24)));
            c.set({{6, c.r(25) & 65535}, {0, Word(std::int8_t(c.r(26)))}, {3, records.address}});
            c.put32(at(0x70), c.r(4));
            c.set({{4, c.r(31)}, {5, at(0x60)}});
            c.put32(at(0x74), c.r(6));
            c.put32(at(0x78), c.r(0));
            append(0x103854d4);
        }
        finish<23>(0xc0, c.r(3));
    }
};
inline void firstCap(State& s, Port* p) { Event(s, 0x103859e0, p).cap(); }
inline void release(State& s, Port* p) { Event(s, 0x10386360, p).freeTransfer(); }
inline void loan(State& s, Port* p) { Event(s, 0x103864b0, p).onLoan(); }
inline void teamHonour(State& s, Port* p) { Event(s, 0x103853d0, p).selected(); }
} // namespace cm::aot::staff_records
