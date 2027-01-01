#pragma once
#include "event.hpp"
#include "database_adapter.hpp"
#include "transfer_offer_unit_adapter.hpp"
#include "transfer_offer_unit_detail.hpp"

namespace cm::aot::staff_records {
// An offer records the main move and each player going the other way.
// Managers also keep two high fees, counts and signed 64-bit totals.
struct Transfer : Event {
    using Event::Event;
    static constexpr auto exchange = transfer_offer_unit::field::exchange;
    Word offer() const { return c.r(23); }
    Word buyer() const { return c.r(24); }
    Word player() const { return c.r(25); }
    Word manager() const { return c.r(26); }
    Word seller() const { return c.r(27); }
    Word amount() const { return c.r(30); }
    Word row() const { return c.r(31); }

    void parties() {
        c.set(0, c.u32(offer() + transfer_offer_unit::field::player));
        c.set(4, c.u32(c.r(29)));
        c.set(0, c.r(0) * 112);
        c.set(3, c.u32(c.r(3)));
        c.set(25, c.r(4) + c.r(0));
        c.set(4, player());
        owned<try_modern_contract_manager>(0x10082f20, 0x10385aec);
        c.compare_logical(0, c.r(3), 0);
        c.put32(c.r(26), c.r(3));
        if (c.r(3)) {
            const Word flags = c.u8(c.r(3) + 56);
            carry(flags << 24 & 0xfe000000, 26);
            c.set(0, Word(std::int8_t(flags) >> 2));
            c.compare(0, Int(c.r(0)), 5);
            if (c.r(0) != 5) c.set(24, 1);
        }
        c.compare(0, Int(buyer()), 0);
        if (buyer()) {
            c.set(3, c.u32(c.r(26)));
            c.set(4, c.u32(c.r(30)));
            c.set(0, c.u32(c.r(3) + 4) * 584);
            c.set(27, c.r(4) + c.r(0));
        } else c.set(27, 0);
        c.set(0, c.u32(offer() + transfer_offer_unit::field::buyer));
        c.set(3, at());
        c.set(4, c.u32(c.r(30)));
        c.set(0, c.r(0) * 584);
        c.set(24, c.r(4) + c.r(0));
        owned<try_modern_date>(0x10715880, 0x10385b50);
        // Include the exchange valuations in the agreed fee. Omit the
        // two appearance bonuses and the prospective sell-on share.
        c.set({{3, offer()}, {4, 1}, {5, 0}, {6, 0}, {7, 1}});
        owned<try_modern_transfer_offer_unit>(0x10416710, 0x10385b68);
        c.set(30, c.r(3));
    }
    void others(unsigned reg) {
        c.set(reg, c.u32(offer() + exchange));
        c.set(0, Word(c.r(reg) != 0));
    }
    bool hasExchange(unsigned reg = 3) {
        c.set(reg, c.u32(offer() + exchange));
        c.compare_logical(0, c.r(reg), 0);
        return c.r(reg);
    }
    void rewind() {
        c.set(0, c.u32(c.r(3) + 4));
        c.put32(c.r(3) + 12, c.r(0));
    }
    bool next(Word back) {
        c.set(3, c.u32(offer() + exchange));
        owned<try_modern_record_list>(0x10738e00, back);
        c.compare_logical(0, c.r(3), 0);
        return c.r(3);
    }

    void largest(bool buying) {
        const Word saved = row() + (buying ? 0 : 40);
        c.set(0, c.u32(saved + 24));
        c.compare(0, Int(amount()), Int(c.r(0)));
        if (Int(amount()) <= Int(c.r(0))) return;
        c.set(0, c.u32(player()));
        c.compare_logical(0, buying ? seller() : buyer(), 0);
        c.put32(saved, c.r(0));
        name(3, player(), saved + 4);
        c.set(0, c.u16(c.r(28) + 2));
        c.put16(saved + 18, c.r(0));
        c.set(0, Word(c.i16(c.r(28))));
        c.put16(saved + 16, c.r(0));
        c.set(0, c.u8(c.r(28) + 4));
        c.put8(saved + 20, c.r(0));
        c.put32(saved + 24, amount());
        others(3);
        c.put8(saved + 28, c.r(0));
        c.set(0, seller() ? c.u32(seller()) : Word(-1));
        c.put32(saved + 32, c.r(0));
        c.set(0, buyer() ? c.u32(buyer()) : Word(-1));
        c.put32(saved + 36, c.r(0));
    }
    void sign(Word value) {
        c.set(0, Word(Int(value) >> 31));
        carry(value, 31);
    }
    void add(Word low, Word left, Word right, Word upper) {
        const Word sum = left + right;
        const bool overflow = sum < left;
        c.set(3, sum);
        c.s.wr<1>(guest::reg::xer_ca, overflow);
        c.put32(low, sum);
        const auto highWord = std::uint64_t(upper) + c.r(0) + overflow;
        c.set(0, Word(highWord));
        c.s.wr<1>(guest::reg::xer_ca, highWord >> 32);
        c.put32(low - 4, c.r(0));
    }
    void update(bool buying) {
        largest(buying);
        const Word count = row() + (buying ? 166 : 168), low = row() + (buying ? 176 : 184);
        c.set(3, Word(c.i16(count)));
        sign(amount());
        c.set(3, c.r(3) + 1);
        c.put16(count, c.r(3));
        c.set(3, c.u32(low));
        c.set(4, c.u32(low - 4));
        add(low, c.r(3), amount(), c.r(4));
        if (!hasExchange(4)) return;
        const Word opposite = row() + (buying ? 168 : 166), value = row() + (buying ? 184 : 176);
        c.set(3, Word(c.i16(opposite)));
        c.set(0, Word(c.i16(c.r(4))));
        c.set(0, c.r(3) + c.r(0));
        c.put16(opposite, c.r(0));
        c.set(3, c.u32(offer() + exchange));
        rewind();
        while (next(buying ? 0x10385cbc : 0x10385f6c)) {
            c.set(0, c.u32(c.r(3)));
            c.set(4, c.u32(c.r(29)));
            c.set(3, c.r(0) * 112);
            c.set(6, c.u32(value));
            c.set(5, c.u32(value - 4));
            c.set(0, c.r(3) + 8);
            c.set(3, c.u32(c.r(4) + c.r(0)));
            sign(c.r(3));
            add(value, c.r(6), c.r(3), c.r(5));
        }
    }

    void headerFor(Word who, Word code) {
        header(c.r(28), code);
        c.set(3, c.u32(who + 36));
        c.compare_logical(0, c.r(3), 0);
        optionalClub(c.r(3));
    }
    void role() {
        c.set(0, Word(c.i8(offer() + transfer_offer_unit::field::kind)));
    }
    void managerEntry(bool buying) {
        headerFor(manager(), buying ? 100 : 101);
        c.set(0, c.u32(player()));
        const Word other = buying ? seller() : buyer();
        c.compare_logical(0, other, 0);
        c.put32(at() + data, c.r(0));
        name(3, player(), at() + data + 4);
        c.put32(at(0x58), amount());
        others(3);
        c.put32(at(0x5c), c.r(0));
        c.set(0, other ? c.u32(other) : Word(-1));
        c.put32(at(0x60), c.r(0));
        c.set({{3, records.address}, {4, manager()}, {5, at()}});
        role();
        c.put32(at(0x64), c.r(0));
        append(buying ? 0x10385d7c : 0x1038602c);
    }
    void exchangeEntry(bool buying) {
        // Manager of the main buyer lets this player go. The other
        // manager signs him under job code 11 with no separate cash fee.
        c.set(3, c.u32(c.r(3)));
        c.set(0, buying ? 101 : 100);
        if (buying) {
            c.set(5, c.u32(c.r(29)));
            c.set({{6, 0}, {4, c.r(3) * 112}});
            c.put8(at() + type, c.r(0));
            c.set({{0, 1}, {3, records.address}, {8, c.r(5) + c.r(4)}, {4, manager()}});
        } else {
            c.set(4, c.u32(c.r(29)));
            c.set({{7, 0}, {3, c.r(3) * 112}});
            c.put8(at() + type, c.r(0));
            c.set({{6, 1}, {0, 11}, {9, c.r(4) + c.r(3)}, {3, records.address}});
        }
        const auto person = c.r(buying ? 8 : 9);
        const unsigned reg = buying ? 7 : 8;
        c.set(reg, c.u32(person));
        if (!buying) c.set(4, manager());
        c.set(5, at());
        c.put32(at() + data, c.r(reg));
        for (Word i : {0, 4, 8}) {
            c.set(reg, c.u32(person + 40 + i));
            c.set(reg, c.u32(c.r(reg) + 32));
            c.put32(at() + data + 4 + i, c.r(reg));
        }
        c.put32(at(0x58), 0);
        c.put32(at(0x5c), 1);
        const unsigned key = buying ? 0 : 6;
        c.set(key, c.u32(buying ? seller() : buyer()));
        c.put32(at(0x60), c.r(key));
        if (buying) role();
        c.put32(at(0x64), c.r(0));
        append(buying ? 0x10385e0c : 0x103860b8);
    }
    void clubSide(bool buying) {
        const Word team = buying ? buyer() : seller();
        c.compare_logical(0, team, 0);
        if (!team) return;
        c.set(26, c.u32(team + 144));
        c.compare_logical(0, manager(), 0);
        if (!manager()) return;
        c.set(3, c.u8(buying ? offer() + transfer_offer_unit::field::kind : player() + 98));
        owned<try_modern_database>(0x100c7a20, buying ? 0x10385b88 : 0x10385e38);
        c.set(0, Word(std::int8_t(c.r(3))));
        record(c.r(0));
        if (c.r(0)) {
            c.set({{3, records.address}, {4, manager()}, {5, 1}});
            owned<try_modern_staff_records>(0x103883d0, buying ? 0x10385ba0 : 0x10385e50);
            c.set(31, c.r(3));
            record(row());
            if (row()) update(buying);
        }
        managerEntry(buying);
        if (!hasExchange()) return;
        rewind();
        while (next(buying ? 0x10385e14 : 0x103860c0)) exchangeEntry(buying);
    }

    void employees() {
        headerFor(player(), 102);
        c.compare_logical(0, buyer(), 0);
        c.set(0, buyer() ? c.u32(buyer()) : Word(-1));
        c.put32(at() + data, c.r(0));
        c.set({{3, records.address}, {4, player()}, {5, at()}});
        c.put32(at(0x4c), amount());
        others(6);
        c.put32(at(0x50), c.r(0));
        role();
        c.put32(at(0x54), c.r(0));
        append(0x10386154);
        if (!hasExchange()) return;
        rewind();
        while (next(0x103861c0)) {
            c.set(4, c.u32(c.r(3)));
            c.set(6, 0);
            c.set(7, c.u32(c.r(29)));
            c.set({{0, 1}, {4, c.r(7) + c.r(4) * 112}, {5, at()}});
            c.set(7, c.u32(c.r(4) + 36));
            c.set(7, c.u32(c.r(7)));
            c.put32(at() + club, c.r(7));
            c.set(7, c.u32(seller()));
            c.put32(at() + data, c.r(7));
            c.put32(at(0x4c), 0);
            c.put32(at(0x50), 1);
            c.set(0, c.u8(c.r(3) + 6));
            c.set({{3, records.address}, {0, Word(std::int8_t(c.r(0)))}});
            c.put32(at(0x54), c.r(0));
            append(0x103861b8);
        }
    }

    void run() {
        save<22>();
        c.set(22, records.address);
        c.set(29, c.toc(-0x7be0));
        c.set(23, c.r(4));
        c.set(3, c.toc(-0x7b7c));
        c.set(26, c.toc(-0x7b78));
        c.set(24, 0);
        c.set(30, c.toc(-0x7be8));
        c.set(28, c.toc(-0x7b80));
        push(0xa0);
        parties();
        clubSide(true);
        clubSide(false);
        employees();
        finish<22>(0xa0, c.r(3));
    }
};
inline void transfer(State& s, Port* p) { Transfer(s, 0x10385aa0, p).run(); }
} // namespace cm::aot::staff_records
