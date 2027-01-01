#pragma once
#include "compat/national_transfer_rules/registration.hpp"
#include "human_manager_adapter.hpp"
#include "localization_format_adapter.hpp"

namespace cm::aot::national_transfer_rules {
// Method +0x28 is the loan inquiry. Some national rules consult the
// primary contract for its side effects even when they always allow it.
struct Loan : Decision {
    using Decision::Decision;
    Word output{}, pool{}, cache{}, clubs{}, staffCount{};
    void read() {
        rules = {c.r(3)};
        destination = {c.r(4)};
        person = c.r(5);
        output = c.r(6);
        error = c.r(7);
    }
    Word employer(Word back, unsigned reg, Word table = 0) {
        owned<try_modern_contract_manager>(0x10082f20, back);
        const Word contract = c.r(3);
        const bool found = present(contract);
        c.put32(cache, contract);
        if (!found) return keep(reg, 0);
        const Word id = keep(0, c.u32(contract + 4));
        const Word cell = table ? table : load(3, -0x7be8);
        const Word records = keep(3, c.u32(cell));
        return keep(reg, records + keep(0, id * Counters::clubBytes));
    }
    Word remember(Word back) {
        present(employer(back, 0));
        return 1;
    }
    bool activeWindow(Word back) {
        owned<try_modern_transfer_rule_base>(0x105c4d10, back);
        return flag(c.r(3));
    }
    Word closed(Word offset, Word nameBack, Int slot = 0) {
        if (present(output)) {
            const Word buffer = c.sp() + 0x38;
            c.set(3, c.u32(rules.nation()));
            c.set({{4, buffer}, {5, 100}, {6, 2}});
            external(0x10168a00, nameBack);
            if (slot) pool = load(4, slot);
            c.set({{3, output}, {4, pool + offset}, {5, 100}, {6, 100}, {7, buffer}});
            owned<try_modern_localization_format>(0x10727890, nameBack + (slot ? 28 : 24));
        }
        return reject(error, 9);
    }
    Word finnish() {
        if (!present(destination.base)) return 1;
        c.set({{3, destination.base}, {4, 1}, {5, 1}, {6, 0}, {7, 0}});
        owned<try_modern_human_manager>(0x1014c2e0, 0x106bd3e8);
        if (flag(c.r(3))) return 1;
        const Int day = c.i16(date);
        c.set(0, day);
        c.compare(0, day, 300);
        if (day > 300) return 0;
        c.compare(0, day, 90);
        return day >= 90;
    }
};

inline void unrestrictedLoan(State& s, Port* port) {
    Call f(s, s.pc, port);
    f.c.set(3, 1);
    f.c.finish();
}
inline void rememberLoan(State& s, Port* port) {
    const Word entry = s.pc;
    Loan f(s, entry, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word cell = f.load(3, -0x7b7c);
    c.set(4, c.r(5));
    f.save_link();
    f.cache = f.load(31, -0x7b78);
    f.allocate_frame(0x40);
    c.set(3, c.u32(cell));
    f.restore<31>(0x40, f.remember(entry + 36));
}

template<Region r> void windowLoan(State& s, Port* port) {
    constexpr bool remember = r == turkey || r == usa;
    constexpr bool small = !remember && r != finland;
    constexpr Word offset = r == usa ? 0x21 : r == australia ? 0x27 : r == holland || r == finland ? 0x25 : 0x24;
    constexpr Word frame = small ? 0xb0 : 0xc0;
    const Word entry = s.pc;
    Loan f(s, entry, port);
    auto& c = f.c;
    f.read();
    if constexpr (small) {
        f.save<32>();
        f.spill(31);
        f.date = f.load(4, -0x7b80);
        c.set(31, f.error);
        f.spill(30);
        c.set({{30, f.output}, {5, 0}});
        f.spill(29);
        c.set(29, f.rules.base);
    } else {
        f.save<27>();
        if constexpr (r == finland) {
            f.date = f.load(31, -0x7b80);
            c.set(28, f.destination.base);
        } else {
            c.set(28, f.person);
            f.cache = f.load(31, -0x7b78);
            f.date = f.load(4, -0x7b80);
        }
        c.set({{27, f.rules.base}, {29, f.output}, {30, f.error}, {4, f.date}, {5, 0}});
    }
    f.push(frame);
    Word result = 1;
    if (!f.activeWindow(entry + 0x30)) result = f.closed(offset, entry + 0x54, calendar(r).source);
    else if constexpr (r == finland) result = f.finnish();
    else if constexpr (remember) {
        const Word cell = f.load(3, -0x7b7c);
        c.set(4, f.person);
        c.set(3, c.u32(cell));
        result = f.remember(entry + 0x98);
    }
    if constexpr (small) f.restore<29>(frame, result);
    else f.finish<27>(frame, result);
}
} // namespace cm::aot::national_transfer_rules
