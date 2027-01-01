#pragma once
#include "calendar.hpp"
#include "database_adapter.hpp"
#include "month_ratings_adapter.hpp"
#include "news_adapter.hpp"
#include "rng_core_adapter.hpp"
#include "tactics_adapter.hpp"
#include "transfer_manager_native_adapter.hpp"
#include <bit>

namespace cm::aot::month_award {

constexpr Word staffSize = 0x70, clubSize = 0x248;

inline void selectWinner(State& s, Port* port) {
    Call f(s, 0x10442d60, port);
    auto& c = f.cpu;
    const auto object = c.r(3), table = c.r(4);
    f.save<32>();
    f.spill(31);
    c.set(31, table);
    f.spill(30);
    c.set(30, object);
    f.push(0x40);
    const auto competition = c.u32(object + 0xc);
    c.compare_logical(0, competition, 0);
    c.set({{4, competition ? c.u32(competition) : Word(-1)}, {3, table}});
    // r5 carries the caller's age limit into the monthly rating search.
    f.owned<try_modern_month_ratings>(0x10444180, 0x10442d9c);
    c.compare_logical(0, c.r(3), 0);
    if (c.r(3)) {
        const auto key = c.u32(c.r(3));
        const auto people = c.toc(-0x7be0);
        c.set({{4, key}, {3, people}, {0, key * staffSize}});
        const auto person = c.u32(people) + c.r(0);
        c.set(3, person);
        const auto club = c.u32(person + 0x24);
        c.set(5, club);
        c.compare_logical(0, club, 0);
        c.set({{7, c.u16(table + 14)}, {3, object}});
        if (club) c.set(5, c.u32(club));
        c.set(6, c.u8(table + 12));
        if (!club) c.set(5, Word(-1));
        f.owned<try_modern_month_award>(0x10442e10, club ? 0x10442dd8 : 0x10442df0);
    }
    f.restore<30>(0x40);
}

struct Registration : Call {
    using Call::Call;
    Cpu& c = cpu;

    void applyAward(Word object, Word key, Word club) {
        c.set(0, key * staffSize);
        c.set(3, c.u32(c.r(31)) + c.r(0));
        c.compare(0, Int(club), -1);
        if (Int(club) >= 0) {
            c.set(0, club * clubSize);
            c.set(4, c.u32(c.r(30)) + c.r(0));
        } else c.set(4, 0);
        c.set({{5, Word(c.i16(object + 0x18))}, {6, Word(c.i16(object + 0x1a))}, {7, c.u8(object + 0x1c)}});
        external(0x10435c50, 0x10442ec4);
    }

    // Publication may replace the winner or his club. Read both again
    // from the calendar, even for a negative key that skipped the bonus.
    void storeHistory(Word object, Word row) {
        const auto club = c.u32(row + 4);
        c.set(0, club);
        c.compare(0, Int(club), -1);
        const auto key = c.u32(row);
        if (club != Word(-1)) {
            c.set({{3, key}, {0, club * clubSize}, {4, c.u32(c.r(30))}, {8, c.r(27)},
                   {10, c.u32(c.r(31))}, {7, std::uint8_t(c.r(26))}, {9, key * staffSize}});
            c.set({{3, c.u32(c.r(29))}, {5, c.r(4) + c.r(0)}, {6, c.u32(object + 8)}, {4, c.r(10) + c.r(9)}});
        } else {
            c.set({{0, key}, {8, c.r(27)}, {4, c.u32(c.r(31))}, {7, std::uint8_t(c.r(26))}});
            c.set({{0, key * staffSize}, {3, c.u32(c.r(29))}, {6, c.u32(object + 8)}, {5, 0}, {4, c.r(4) + key * staffSize}});
        }
        external(0x103854f0, club != Word(-1) ? 0x10442f0c : 0x10442f38);
    }

    void run() {
        const auto object = c.r(3), key = c.r(4), club = c.r(5);
        const auto month = std::int8_t(c.r(6));
        const Word year = std::uint16_t(c.r(7));
        save<24>();
        c.set({{26, c.r(6)}, {25, object}, {29, c.toc(-0x7b48)}, {27, c.r(7)}, {3, year},
               {30, c.toc(-0x7be8)}, {31, c.toc(-0x7be0)}, {6, Word(month)}, {28, 0}, {7, 0}});
        push(0x60);

        // Registration searches all twelve slots, independent of the
        // length used by the season rollover.
        const Award award{c, object};
        for (Word i = 0; ; ++i) {
            c.set(0, i);
            c.compare(0, Int(i), Award::slots);
            if (i == Award::slots) break;
            const auto row = award.row(i);
            c.set(8, row - Award::first);
            const int slotMonth = c.i8(row + 8);
            c.set(0, Word(slotMonth));
            c.compare(0, slotMonth, month);
            if (slotMonth == month) {
                const Word slotYear = c.u16(row + 10);
                c.set(0, slotYear);
                c.compare_logical(0, slotYear, year);
                if (slotYear == year) {
                    c.compare(0, Int(key), -1);
                    c.set({{0, i * Award::stride}, {24, row - Award::first}});
                    c.put32(row, key);
                    c.put32(row + 4, club);
                    if (Int(key) >= 0) applyAward(object, key, club);
                    c.set({{3, object}, {4, i}});
                    owned<try_modern_month_award>(0x10442fd0, 0x10442ed0);
                    storeHistory(object, row);
                    break;
                }
            }
            c.set({{7, (i + 1) * Award::stride}, {28, i + 1}});
        }
        finish<24>(0x60, c.r(3));
    }
};
inline void registerWinner(State& s, Port* port) { Registration(s, 0x10442e10, port).run(); }

struct Publication : Call {
    using Call::Call;
    Cpu& c = cpu;
    Word item() const { return c.sp() + 0xb0; }
    Word clubs() const { return c.sp() + 0x38; }

    void field(Word index, Word value, Word back) {
        c.set({{3, item()}, {4, index}, {5, value}});
        owned<try_modern_news>(0x102cb4b0, back);
    }

    void variation() {
        const auto end = c.toc(-0x7b88);
        const auto current = c.u32(c.r(31));
        const auto last = c.u32(end);
        const Word next = current + 2;
        c.set({{4, current}, {0, last}, {3, next}});
        c.compare_logical(0, next, last);
        c.put32(c.r(31), next);
        if (next > last) {
            c.set(0, c.toc(-0x7b8c));
            c.put32(c.r(31), c.r(0));
            auto& s = c.s;
            service<0x1077b770, try_modern_rng_core, rng_core_entries>(
                0x10443100, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
            c.set(0, std::uint16_t(c.r(3)));
            c.put32(c.r(30), c.r(0));
        }
        const auto sample = c.u32(c.r(31));
        const Word salt = c.u32(c.r(30));
        const Word sum = c.u16(sample) + salt;
        const Word variant = Word(Int(sum) % 3);
        c.set({{0, sum - variant}, {6, sum}});
        field(10, variant, 0x10443140);
    }

    void identity(Word object, Word row, Word person) {
        field(0, c.r(5), 0x10443034);
        field(1, c.u32(object + 0x14), 0x10443044);
        field(2, c.u32(row), 0x10443054);
        field(3, c.u32(c.u32(person + 0x28) + 0x20), 0x10443068);
        field(4, c.u32(c.u32(person + 0x2c) + 0x20), 0x1044307c);
        field(5, c.u32(c.u32(person + 0x30) + 0x20), 0x10443090);
        field(6, c.u32(row + 4), 0x104430a0);
        field(7, Word(c.i8(row + 8)), 0x104430b4);
        field(8, c.u16(row + 10), 0x104430c4);
        field(9, 0x420e9, 0x104430d8);
    }

    void playerDetails(Word person, Word row) {
        c.set(0, std::countl_zero(c.u32(person + 0x14)));
        field(11, c.r(0) >> 5, 0x10443158);
        c.set(3, c.u32(person + 0x14));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            owned<try_modern_tactics>(0x10117490, 0x10443168);
            field(12, Word(std::int16_t(c.r(3))), 0x10443178);
            c.set(0, c.u32(row + 4));
            c.set({{3, person}, {4, c.toc(-0x7be8)}});
            c.set(0, c.r(0) * clubSize);
            c.set(4, c.u32(c.r(4)) + c.r(0));
            owned<try_modern_database>(0x100d71a0, 0x10443194);
            field(13, c.r(3), 0x104431a4);
        }
        const Word role = Word(c.i8(person + 0x62));
        c.s.wr<1>(guest::reg::xer_ca, role <= 12);
        c.set(0, std::countl_zero(12u - role));
        field(14, c.r(0) >> 5, 0x104431c4);
    }

    Word recipients(Word person) {
        c.set(3, c.u32(c.toc(-0x7b40)));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return 0;
        c.set(0, c.u32(person + 0x14));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return 0;
        c.set({{4, person}, {6, clubs()}, {5, 0x48}, {7, 30}});
        owned<try_modern_transfer_manager_native>(0x103fc710, 0x104431f4);
        return c.r(3);
    }

    void distribute(Word object) {
        c.set(5, c.u32(object + 0xc));
        c.compare_logical(0, c.r(5), 0);
        if (c.r(5)) {
            c.set({{3, c.u32(c.r(29))}, {4, item()}});
            owned<try_modern_news>(0x102cc280, 0x10443218);
        } else {
            c.set(5, c.u32(object + 8));
            c.compare_logical(0, c.r(5), 0);
            if (c.r(5)) {
                c.set({{3, c.u32(c.r(29))}, {4, item()}, {5, c.u32(c.r(5) + 8)}});
                owned<try_modern_news>(0x102cc400, 0x10443238);
            }
        }
        const int count = std::int8_t(c.r(25));
        c.set({{28, Word(count)}, {27, clubs()}, {25, 0}});
        for (int i = 0; ; ++i) {
            c.set(0, Word(i));
            c.compare(0, i, count);
            if (i >= count) break;
            c.set(5, c.u32(c.r(27)));
            c.set(0, c.u32(object + 0xc));
            c.set(3, c.u32(c.r(5) + 0x30));
            c.compare_logical(0, c.r(3), c.r(0));
            if (c.r(3) != c.r(0)) {
                c.set({{3, c.u32(c.r(29))}, {4, item()}});
                owned<try_modern_news>(0x102cc140, 0x10443268);
            }
            c.set({{27, c.r(27) + 4}, {25, Word(i + 1)}});
        }
    }

    void run() {
        save<25>();
        const auto object = c.r(3);
        c.set({{25, c.r(4)}, {29, c.toc(-0x7bf0)}, {30, c.toc(-0x7b90)},
               {26, object}, {31, c.toc(-0x7b84)}, {4, 27}, {5, 0}});
        push(0x1c0);
        c.set(3, item());
        owned<try_modern_news>(0x102bdf90, 0x10443004);
        c.set(0, Word(std::int8_t(c.r(25))));
        const auto people = c.toc(-0x7be0);
        const Word offset = c.r(0) * Award::stride;
        c.set({{3, people}, {25, offset}});
        c.set(5, c.u32(object + 0x10));
        c.set(6, c.u32(people));
        const auto row = object + offset + Award::first;
        c.set({{3, item()}, {4, 0}, {28, row - Award::first}});
        c.set(0, c.u32(row) * staffSize);
        const auto person = c.r(6) + c.r(0);
        c.set(27, person);
        identity(object, row, person);
        variation();
        playerDetails(person, row);
        c.set(25, recipients(person));
        distribute(object);
        finish<25>(0x1c0, c.r(3));
    }
};
inline void publish(State& s, Port* port) { Publication(s, 0x10442fd0, port).run(); }
} // namespace cm::aot::month_award
