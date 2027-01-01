#pragma once
#include "event.hpp"
#include "press_news_adapter.hpp"
#include "shortlist_manager_adapter.hpp"

namespace cm::aot::staff_records {
// Both awards publish a personal note before inspecting the recipient's
// current jobs. The annual rank affects the separate news item only.
template<bool Annual> struct Honour : Event {
    using Event::Event;
    static constexpr unsigned history = Annual ? 15 : 18, salt = Annual ? 19 : 20;
    static constexpr unsigned cursor = salt + 1, found = cursor + 1, clubs = found + 1;
    static constexpr unsigned transfers = clubs + 1, contracts = transfers + 1;
    static constexpr unsigned date = contracts + 1, factors = date + 1;
    Word person() const { return c.r(29); }

    void note() {
        initialize(Annual ? 0x10384a10 : 0x103855ac, 0x60);
        header(c.r(date), Annual ? 52 : 51, 0x60, 30);
        optionalClub(c.r(30), 0x60);
        if constexpr (Annual) {
            c.set(3, c.u32(c.r(31)));
            c.set({{7, c.r(16) & 65535}, {6, Word(std::int8_t(c.r(17)))}, {0, Word(std::int8_t(c.r(18)))}});
            c.put32(at(0x70), c.r(3));
            c.set({{3, c.r(history)}, {4, person()}, {5, at(0x60)}});
            c.put32(at(0x74), c.r(7));
            c.put32(at(0x78), c.r(6));
            c.put32(at(0x7c), c.r(0));
        } else {
            c.set(4, c.u32(c.r(31)));
            c.set({{6, c.r(19) & 255}, {0, c.r(28) & 65535}, {3, c.r(history)}});
            c.put32(at(0x70), c.r(4));
            c.set({{4, person()}, {5, at(0x60)}});
            c.put32(at(0x74), c.r(6));
            c.put32(at(0x78), c.r(0));
        }
        append(Annual ? 0x10384a7c : 0x10385610);
    }

    bool managerJob(Word field) {
        c.set(0, Word(c.i8(person() + field)));
        c.compare(0, Int(c.r(0)), 5);
        if (c.r(0) == 5) return true;
        c.compare(0, Int(c.r(0)), 12);
        return c.r(0) == 12;
    }
    void managerAward() {
        c.set({{3, c.r(history)}, {4, person()}, {5, 1}});
        owned<try_modern_staff_records>(0x103883d0, Annual ? 0x10384abc : 0x10385650);
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            c.set(4, Word(c.i16(c.r(3) + 164)));
            c.set(0, c.r(4) + 1);
            c.put16(c.r(3) + 164, c.r(0));
        }
    }

    // Each request does its own contract lookup and updates the shared
    // last-result cell. The next lookup can produce a different club.
    void employer(unsigned reg, Word back) {
        c.set(3, c.u32(c.r(contracts)));
        c.set({{4, person()}, {history, 0}});
        owned<try_modern_contract_manager>(0x10082f20, back);
        c.compare_logical(0, c.r(3), 0);
        c.put32(c.r(found), c.r(3));
        if (c.r(3)) {
            const Word flags = c.u8(c.r(3) + 56);
            carry(flags << 24 & 0xfe000000, 26);
            c.set(0, Word(std::int8_t(flags) >> 2));
            c.compare(0, Int(c.r(0)), 5);
            if (c.r(0) != 5) c.set(history, 1);
        }
        c.compare(0, Int(c.r(history)), 0);
        if (c.r(history)) {
            c.set(3, c.u32(c.r(found)));
            c.set(4, c.u32(c.r(clubs)));
            c.set(0, c.u32(c.r(3) + 4) * 584);
            c.set(reg, c.r(4) + c.r(0));
        } else c.set(reg, 0);
    }

    void review() {
        c.set(0, c.u32(c.r(transfers)));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return;
        c.set(4, c.u32(c.r(28) + 40));
        c.set(3, c.r(date));
        c.set(5, c.u32(c.r(28) + 44));
        owned<try_modern_date>(0x10718130, Annual ? 0x10384bd0 : 0x10385764);
        c.compare(0, Int(c.r(3)), 300);
        if (Int(c.r(3)) <= 300) return;
        employer(4, Annual ? 0x10384be8 : 0x1038577c);
        c.set(3, c.u32(c.r(transfers)));
        c.set({{5, person()}, {6, 0}, {7, 0}});
        c.set(3, c.u32(c.r(3) + 0x988));
        owned<try_modern_shortlist_manager>(0x1036d240, Annual ? 0x10384c4c : 0x103857e0);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(3, c.u32(c.r(3) + 16));
        c.set(0, c.u32(person()));
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        if (c.r(3) != c.r(0)) return;
        c.set(3, c.u32(c.r(contracts)));
        c.set(4, person());
        c.set_f(1, c.f64(c.r(factors) + 16));
        c.set({{5, 0}, {6, 0}, {7, Word(-1)}, {10, 1}});
        owned<try_modern_contract_manager>(0x10080d30, Annual ? 0x10384c84 : 0x10385818);
    }
    void news() {
        c.compare_logical(0, person(), 0);
        if constexpr (Annual) {
            c.set(0, Word(std::int8_t(c.r(18))));
            c.compare(0, Int(c.r(0)), 1);
            if (c.r(0) != 1) return;
        }
        c.set(0, c.u32(c.r(28) + 80));
        c.compare(0, Int(c.r(0)), 0);
        if (c.r(0)) return;
        c.set(3, c.u8(person() + 101));
        c.set(0, Word(std::int8_t(c.r(3))));
        c.compare(0, Int(c.r(0)), 15);
        if (Int(c.r(0)) <= 15) return;
        c.set(0, Word(c.i8(person() + 103)));
        c.compare(0, Int(c.r(0)), 10);
        if (Int(c.r(0)) <= 10) return;

        // The bound is already in [16,127]. Reuse the byte read before
        // testing the second trait and advance exactly once.
        c.set(found, c.r(3));
        record(c.r(found));
        c.set(3, c.toc(-0x7b88));
        c.set(4, c.u32(c.r(cursor)));
        c.set(0, c.u32(c.r(3)));
        c.set(3, c.r(4) + 2);
        c.compare_logical(0, c.r(3), c.r(0));
        c.put32(c.r(cursor), c.r(3));
        if (c.r(3) > c.r(0)) {
            c.set(0, c.toc(-0x7b8c));
            c.put32(c.r(cursor), c.r(0));
            auto& s = c.s;
            service<0x1077b770, try_modern_rng_core, rng_core_entries>(
                Annual ? 0x10384cfc : 0x10385884, s.rng_original, s.rng_entry_original,
                s.rng_original_resume, s.rng_observer);
            c.set(0, c.r(3) & 65535);
            c.put32(c.r(salt), c.r(0));
        }
        c.set({{3, 0xffff0000}, {0, 0xffff0001}});
        c.compare(0, Int(c.r(found)), -65535);
        c.set(3, c.u32(c.r(cursor)));
        c.compare(0, Int(c.r(found)), 0);
        c.set(0, c.u32(c.r(salt)));
        c.set(3, c.u16(c.r(3)) + c.r(0));
        c.set(0, Word(Int(c.r(3)) % Int(c.r(found))));
        c.set(Annual ? 15 : 16, c.r(0));
        c.compare(0, Int(c.r(0)), 5);
        if (Int(c.r(0)) > 5) {
            c.set({{3, person()}, {4, c.r(30)}, {5, c.r(31)}});
            owned<try_modern_press_news>(0x100ed220, Annual ? 0x10384e3c : 0x103859c4);
        }
    }

    void recipient() {
        note();
        if (managerJob(98) || managerJob(96)) return managerAward();
        c.set(0, c.u32(person() + 20));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return;
        employer(0, Annual ? 0x10384af0 : 0x10385684);
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return;
        employer(5, Annual ? 0x10384b54 : 0x103856e8);
        c.set(3, c.u32(c.r(contracts)));
        c.set(4, person());
        owned<try_modern_contract_manager>(0x10082f90, Annual ? 0x10384bac : 0x10385740);
        c.set(28, c.r(3));
        record(c.r(28));
        if (c.r(28)) {
            review();
            news();
        }
    }

    void run() {
        constexpr unsigned first = Annual ? 15 : 16;
        constexpr Word frame = Annual ? 0x100 : 0xf0;
        save<first>();
        c.set(29, c.r(4));
        record(person());
        c.set(salt, c.toc(-0x7b90));
        c.set(cursor, c.toc(-0x7b84));
        c.set(history, records.address);
        c.set(found, c.toc(-0x7b78));
        c.set(30, c.r(5));
        c.set(clubs, c.toc(-0x7be8));
        c.set(31, c.r(6));
        c.set(transfers, c.toc(-0x7b40));
        c.set(Annual ? 16 : 19, c.r(7));
        c.set(contracts, c.toc(-0x7b7c));
        c.set(Annual ? 17 : 28, c.r(8));
        c.set(date, c.toc(-0x7b80));
        if constexpr (Annual) c.set(18, c.r(9));
        c.set(factors, c.toc(-0x4d98));
        c.set(Annual ? 27 : 16, c.toc(-0x7ba8));
        c.set(Annual ? 28 : 17, c.toc(-0x4d94));
        push(frame);
        if (person()) c.compare_logical(0, c.r(31), 0);
        if (!person() || !c.r(31)) {
            if constexpr (Annual) alert(28, 27, {0x796, 0x40, 0x38, 0x103849c8});
            else alert(17, 16, {0x813, 0x40, 0x38, 0x10385564});
            stop(3, false);
        } else recipient();
        finish<first>(frame, c.r(3));
    }
};
inline void annualHonour(State& s, Port* p) { Honour<true>(s, 0x10384950, p).run(); }
inline void monthlyHonour(State& s, Port* p) { Honour<false>(s, 0x103854f0, p).run(); }
} // namespace cm::aot::staff_records
