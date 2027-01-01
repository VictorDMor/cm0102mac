#pragma once
#include "history.hpp"
#include <optional>

namespace cm::aot::month_ratings {
struct Appearance {
    Cpu& c;
    Word row;
    Word player() const { return c.u32(row); }
    bool played(Word index) const {
        if (c.i8(row + 0x1d) == -5) return false;
        // Reserves have to enter the match to receive credit.
        return index < 11 || c.i8(row + 0x32) != -1;
    }
    Word grade() const { return c.u8(row + 0x35); }
};

struct Credit : Call {
    using Call::Call;
    const Appearance appearance{c, c.r(4)};

    bool grow(Word capacity) {
        history.capacity(capacity + 300);
        const Word old = history.rows();
        c.compare_logical(0, old, 0);
        const Word size = history.capacity();
        c.set(0, size);
        if (old) {
            c.set({{3, old}, {4, size * History::stride}});
            history.rows(heap<0x107751b0>(0x1044401c));
        } else {
            c.set(3, size * History::stride);
            history.rows(heap<0x10775130>(0x10444008));
        }
        const Word current = history.rows();
        c.set(0, current);
        c.compare_logical(0, current, 0);
        if (current) return true;
        compat::source_alert(*this, c.r(28), c.r(27), {277, 0x40, 0x38, 0x10444044}, {0, 0x332, 0x33f});
        const auto running = c.toc(-0x7bac);
        c.set({{3, running}, {0, 0}});
        c.put8(running, 0);
        return false;
    }

    Word division(Word player) {
        const auto staff = c.u32(c.r(31)) + player * 0x70;
        const auto club = c.u32(staff + 0x24);
        c.compare_logical(0, club, 0);
        if (!club) return Word(-1);
        const auto league = c.u32(club + 0x30);
        c.compare_logical(0, league, 0);
        return league ? c.u32(league) : Word(-1);
    }

    Word append() {
        // The club division and age are sampled on the first appearance.
        // Reload the count and row pointer after each potentially aliased store.
        const auto id = appearance.player();
        const auto league = division(id);
        c.put32(history.next(), id);
        c.put32(history.next() + 4, league);
        c.put16(history.next() + 8, 0);
        const auto offset = appearance.player() * 0x70;
        const auto index = history.count();
        const auto staff = c.u32(c.r(31));
        const auto base = history.rows();
        c.put8(base + index * History::stride + 11, c.i16(staff + offset + 0x5c));
        const auto count = history.count();
        const auto rows = history.rows();
        history.count(count + 1);
        c.put8(rows + count * History::stride + 10, 0);
        const auto last = history.count() - 1;
        c.set({{4, history.rows()}, {6, 0}});
        return c.r(4) + last * History::stride;
    }

    std::optional<Word> lookup() {
        Word row = history.rows(), index = 0;
        c.set(5, row);
        for (;;) {
            const auto count = history.count();
            c.set(4, count);
            if (Int(index) >= Int(count)) break;
            const auto id = c.u32(row);
            if (id == appearance.player()) {
                c.set({{6, index}, {7, 1}});
                record(1);
                return row;
            }
            row += History::stride;
            ++index;
        }
        const auto capacity = history.capacity();
        c.set({{3, capacity}, {5, row}, {6, index}});
        c.compare(0, Int(c.r(4)), Int(capacity));
        if (c.r(4) == capacity && !grow(capacity)) return std::nullopt;
        return append();
    }

    void run() {
        save<27>();
        c.set({{31, c.toc(-0x7be0)}, {29, history.base}, {27, c.toc(-0x7ba8)}, {30, appearance.row},
               {28, c.toc(-0x4a30)}, {7, 0}, {6, 0}});
        push(0x80);
        if (const auto row = lookup()) {
            c.set(5, *row);
            const auto total = c.i16(*row + 8);
            c.put16(*row + 8, total + appearance.grade());
            const auto prior = c.u8(*row + 10);
            c.put8(*row + 10, prior + 1);
            c.set(3, prior);
        }
        finish<27>(0x80, c.r(3));
    }
};
inline void creditPlayer(State& s, Port* port) { Credit(s, 0x10443f70, port).run(); }

inline void recordMatch(State& s, Port* port) {
    Call f(s, 0x10443e20, port);
    auto& c = f.c;
    f.save<24>();
    const Word count = c.toc(-0x7be4), staff = c.toc(-0x7be0), results = c.r(5);
    c.set({{31, count}, {26, f.history.base}, {25, staff}, {27, results}, {29, 0}, {30, 0}});
    f.push(0x60);
    for (Word side = 0; side < 2; ++side) {
        const Word offset = side * 0x664;
        c.set({{29, side}, {30, offset}});
        for (Word i = 0; i < 20; ++i) {
            const Word slot = i * 0x4c;
            const Word base = results + offset + slot;
            c.set({{28, i}, {24, slot}, {4, base}, {0, i}});
            c.compare(0, Int(i), 20);
            const Appearance line{c, base + 0x194};
            if (!line.played(i)) continue;
            const auto id = line.player();
            const auto person = c.u32(staff) + id * 0x70;
            c.set(0, id * 0x70);
            f.record(person);
            if (person) {
                const Word key = c.u32(person);
                c.set({{3, key}, {0, c.u32(count)}});
                c.compare(0, Int(key), Int(c.r(0)));
                if (Int(key) >= Int(c.r(0))) continue;
            }
            c.set({{3, f.history.base}, {4, line.row}});
            f.owned<try_modern_month_ratings>(0x10443f70, 0x10443ebc);
        }
    }
    c.compare(0, 2, 2);
    f.finish<24>(0x60, c.r(3));
}
} // namespace cm::aot::month_ratings
