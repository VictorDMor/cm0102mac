#pragma once
#include "compat/national_transfer_rules/loans.hpp"
#include "guest_fpu.hpp"
#include "player_stats_adapter.hpp"

namespace cm::aot::national_transfer_rules {
struct LoanLimits : Loan {
    using Loan::Loan;
    Word scale{};

    bool samePointer(Word first, Word second) {
        c.compare_logical(0, first, second);
        return first == second;
    }
    Word currentTeam(Word back, unsigned reg, Word player) {
        c.set(3, c.u32(key));
        c.set(4, player);
        return employer(back, reg, clubs);
    }
    bool fiveDeals(Word manager, bool english) {
        // The club ID precedes the manager read in England, but follows
        // it in Ireland. Preserve the respective partial states on fault.
        if (english) {
            const Word club = keep(0, c.u32(destination.base));
            const Word transfers = keep(3, c.u32(manager));
            const Word offset = keep(0, club * Counters::stride);
            const Word totals = keep(3, c.u32(transfers + Counters::table));
            return full(totals + offset, 5);
        }
        const Word transfers = keep(3, c.u32(manager));
        const Word club = keep(0, c.u32(destination.base));
        const Word totals = keep(3, c.u32(transfers + Counters::table));
        const Word offset = keep(0, club * Counters::stride);
        return full(totals + offset, 5);
    }
    void format(Word offset, Word back) {
        c.set({{3, output}, {4, pool + offset}});
        owned<try_modern_localization_format>(0x10727890, back);
    }
    void teamText(Word offset, Word back) {
        const Word size = c.u8(destination.base + 571);
        c.set({{5, std::int8_t(size)}, {6, std::int8_t(size)}, {7, destination.base + 545}});
        format(offset, back);
    }
    void nationText(Word offset, Word back) {
        const Word country = keep(6, c.u32(rules.nation()));
        c.set({{3, output}, {4, pool + offset}});
        const Word size = c.u8(country + 277);
        c.set({{5, std::int8_t(size)}, {6, std::int8_t(size)}, {7, country + 174}});
        owned<try_modern_localization_format>(0x10727890, back);
    }
    void divisionText(Word id, bool scottish) {
        const Word competitions = load(scottish ? 5 : 4, -0x7bbc);
        const Word offset = keep(scottish ? 6 : 5, id * 108);
        if (scottish) pool = load(4, -0x433c);
        c.set(3, output);
        const Word table = keep(0, c.u32(competitions));
        const Word row = table + offset;
        c.set({{7, offset + 26}, {4, pool + (scottish ? 0x26 : 0x25)}, {5, row}});
        const Word size = c.u8(row + 106);
        c.set({{5, std::int8_t(size)}, {6, std::int8_t(size)}, {7, row + 26}});
        owned<try_modern_localization_format>(0x10727890, scottish ? 0x105c3794 : 0x105bef40);
    }

    bool sameDivision(Word employer, bool british) {
        const Word target = keep(british ? 4 : 3, c.u32(destination.division()));
        const Word previous = keep(0, c.u32(employer + 48));
        return samePointer(target, previous);
    }
    bool blockedDivision(Word employer, bool scottish) {
        if (!sameDivision(employer, true) || !present(c.r(4))) return false;
        const Word cell = load(3, scottish ? -0x67c0 : -0x67a0);
        const Word id = keep(0, c.u32(c.r(4)));
        if (!same(id, keep(3, c.u32(cell)))) return false;
        if (present(output)) divisionText(id, scottish);
        return true;
    }

    template<bool english> bool tooManyLoans() {
        constexpr unsigned memberReg = english ? 18 : 20, used = english ? 24 : 26;
        constexpr unsigned position = english ? 25 : 21, offset = position + 1;
        Word total = 0;
        c.set({{used, 0}, {position, 0}, {offset, 0}});
        for (Word i = 0; ; ++i) {
            const Word field = keep(0, 152 + 4 * i);
            const Word member = keep(memberReg, c.u32(destination.base + field));
            if (present(member)) {
                // England validates the proposed player's ID each time.
                // Italy validates the actual occupant of this slot.
                const Word subject = english ? person : member;
                bool valid = !present(subject);
                if (!valid) {
                    const Word id = keep(3, c.u32(subject));
                    const Word count = keep(0, c.u32(staffCount));
                    c.compare(0, Int(id), Int(count));
                    valid = Int(id) < Int(count);
                }
                if (valid) {
                    c.set(3, c.u32(key));
                    c.set(4, member);
                    owned<try_modern_contract_manager>(0x10083110, english ? 0x105beffc : 0x105c1748);
                    const Word loan = c.r(3);
                    if (present(loan)) {
                        const Word owner = currentTeam(english ? 0x105bf010 : 0x105c175c, 0, member);
                        if (!samePointer(owner, destination.base)) c.set(used, ++total);
                    }
                }
            }
            c.set({{offset, 4 * (i + 1)}, {position, i + 1}, {0, i + 1}});
            c.compare(0, i + 1, 50);
            if (i + 1 == 50) break;
        }
        c.set(0, total);
        c.compare(0, total, english ? 1 : 4);
        return english ? total > 1 : total >= 4;
    }

    Word english() {
        if (!present(currentTeam(0x105bee78, 0, person))) return 1;
        if (blockedDivision(currentTeam(0x105beeb8, 3, person), false)) return reject(error, 29);
        if (fiveDeals(load(3, -0x7b40), true)) {
            if (present(output)) teamText(0x8a, 0x105befa0);
            return reject(error, 30);
        }
        if (tooManyLoans<true>()) {
            if (present(output)) teamText(0xe5, 0x105bf084);
            return reject(error, 38);
        }
        date = load(4, -0x7b80);
        c.set({{3, rules.base}, {5, 0}});
        if (activeWindow(0x105bf0ac)) return 1;
        return closed(0x143, 0x105bf0d0);
    }
    Word irish(Word manager) {
        if (fiveDeals(manager, false)) {
            if (present(output)) teamText(0x25, 0x106bdc9c);
            return reject(error, 30);
        }
        if (!present(currentTeam(0x106bdcc0, 0, person))) return 1;
        if (!sameDivision(currentTeam(0x106bdd00, 4, person), false)) return 1;
        if (present(output)) nationText(0x80, 0x106bdd5c);
        return reject(error, 29);
    }

    bool italianLeague() {
        const Word division = keep(4, c.u32(destination.division()));
        if (!present(division)) return false;
        const Word first = load(3, -0x6760);
        const Word id = keep(4, c.u32(division));
        if (same(id, keep(0, c.u32(first)))) return true;
        for (const Int slot : {-0x6764, -0x6768, -0x676c, -0x6770}) {
            const Word cell = load(3, slot);
            if (same(id, keep(0, c.u32(cell)))) return true;
        }
        return false;
    }
    Word italian() {
        if (!open(0, 0x105c1634) && !open(1, 0x105c1650)) return closed(0x23, 0x105c1674);
        if (!italianLeague() || !tooManyLoans<false>()) return 1;
        if (present(output)) teamText(0x73, 0x105c17d0);
        return reject(error, 37);
    }
    Word scottish() {
        if (!present(currentTeam(0x105c36c8, 0, person))) return 1;
        if (!blockedDivision(currentTeam(0x105c3708, 3, person), true)) return 1;
        return reject(error, 29);
    }
    Word spanish() {
        if (!activeWindow(0x105c3b34)) return closed(0x23, 0x105c3b58);
        if (!present(currentTeam(0x105c3b94, 0, person))) return 1;
        if (!sameDivision(currentTeam(0x105c3bd4, 4, person), false)) return 1;
        const Word cell = load(3, -0x7b3c);
        c.set(5, 2);
        c.set(4, c.u32(person + 20));
        c.set(6, 1);
        c.set(3, c.u32(cell));
        c.set_f(1, c.f32(scale));
        owned<try_modern_player_stats>(0x10303560, 0x105c3c24);
        c.set_f(0, c.f32(scale + 4));
        guest::Fpu(c).fcmp(0, c.f(1), c.f(0));
        if (!(c.f(1) > c.f(0))) return 1;
        if (present(output)) nationText(0x73, 0x105c3c58);
        return reject(error, 31);
    }
};

template<Region r> void limitedLoan(State& s, Port* port) {
    LoanLimits f(s, s.pc, port);
    auto& c = f.c;
    f.read();
    if constexpr (r == england) {
        f.save<18>();
        f.key = f.load(28, -0x7b7c);
        c.set({{19, f.rules.base}, {21, f.person}, {20, f.destination.base}});
        f.staffCount = f.load(27, -0x7be4);
        c.set(22, f.output);
        f.cache = f.load(29, -0x7b78);
        c.set(23, f.error);
        f.clubs = f.load(30, -0x7be8);
        c.set(4, f.person);
        f.pool = f.load(31, -0x435c);
        c.set(24, 0);
        f.push(0xe0);
        f.finish<18>(0xe0, f.english());
    } else if constexpr (r == ireland) {
        f.save<23>();
        const Word manager = f.load(8, -0x7b40);
        c.set(27, f.rules.base);
        f.cache = f.load(23, -0x7b78);
        c.set(28, f.destination.base);
        f.clubs = f.load(24, -0x7be8);
        c.set(29, f.person);
        f.key = f.load(25, -0x7b7c);
        c.set(30, f.output);
        f.pool = f.load(26, -0x4138);
        c.set(31, f.error);
        f.push(0x60);
        f.finish<23>(0x60, f.irish(manager));
    } else if constexpr (r == italy) {
        f.save<20>();
        f.date = f.load(26, -0x7b80);
        c.set(23, f.destination.base);
        f.cache = f.load(27, -0x7b78);
        c.set(20, f.rules.base);
        f.staffCount = f.load(28, -0x7be4);
        c.set(24, f.output);
        f.clubs = f.load(29, -0x7be8);
        c.set(25, f.error);
        f.key = f.load(30, -0x7b7c);
        c.set(4, f.date);
        f.pool = f.load(31, -0x434c);
        f.push(0xd0);
        f.finish<20>(0xd0, f.italian());
    } else if constexpr (r == scotland) {
        f.save<25>();
        f.key = f.load(29, -0x7b7c);
        c.set({{26, f.person}, {25, f.destination.base}});
        f.cache = f.load(27, -0x7b78);
        f.clubs = f.load(28, -0x7be8);
        c.set({{30, f.output}, {31, f.error}, {4, f.person}});
        f.push(0x60);
        f.finish<25>(0x60, f.scottish());
    } else if constexpr (r == spain) {
        f.save<22>();
        c.set({{27, f.destination.base}, {28, f.person}});
        f.scale = f.load(31, -0x4338);
        c.set(26, f.rules.base);
        f.key = f.load(22, -0x7b7c);
        c.set(29, f.output);
        f.cache = f.load(23, -0x7b78);
        c.set(30, f.error);
        f.clubs = f.load(24, -0x7be8);
        c.set(5, 0);
        f.pool = f.load(25, -0x4334);
        f.date = f.load(4, -0x7b80);
        f.push(0xd0);
        f.finish<22>(0xd0, f.spanish());
    }
}
} // namespace cm::aot::national_transfer_rules
