#pragma once
#include "history.hpp"
#include <algorithm>
#include <optional>

namespace cm::aot::year_ratings {
struct Appearance {
    Cpu& c;
    Word base;
    Word player() const { return c.u32(base); }
    int position() const { return std::int8_t(c.u8(base + 0x1d)); }
    int grade() const { return c.u8(base + 0x35); }
};

// The annual tables keep three separately truncated scores for each player.
// The byte conversions occur before the totals are added to the history.
struct Points {
    Int first, second, third;
    static Points weighted(Int product, int kind) {
        const Int score = std::int8_t(product / 20);
        if (kind == 4) return {score, score, score};
        if (kind == 2) return {score, score, std::int8_t(product / 40)};
        return {score, std::int8_t(product / 60), std::int8_t(product / 80)};
    }
};

struct Credit : Call {
    using Call::Call;
    const Appearance appearance{c, c.r(4)};
    const Word match = c.r(5), team = c.r(6);
    Word competition{}, staff{};

    void begin() {
        save<23>();
        c.set({{30, c.toc(-0x7ba8)}, {25, match}, {31, c.toc(-0x49c4)}, {23, history.base},
               {24, appearance.base}, {26, team}, {7, 0}, {27, 0}});
        push(0x90);
        const Word id = c.u32(match);
        if (Int(id) >= 0) competition = c.u32(c.u32(c.toc(-0x7b5c)) + id * 4);
        c.set(27, competition);
    }

    bool grow(Word capacity) {
        // Publish the new capacity before allocation. A failed realloc
        // overwrites the old pointer with null in the original as well.
        history.capacity(capacity + 400);
        const Word old = history.rows();
        const Word size = history.capacity();
        c.compare_logical(0, old, 0);
        c.set(0, size);
        if (!old) {
            c.set(3, size * History::stride);
            history.rows(heap<0x10775130>(0x1044e790));
        } else {
            c.set({{3, old}, {4, size * History::stride}});
            history.rows(heap<0x107751b0>(0x1044e7a4));
        }
        const auto current = history.rows();
        c.set(0, current);
        c.compare_logical(0, current, 0);
        if (current) return true;
        warn({275, 0x40, 0x38, 0x1044e7cc});
        const auto running = c.toc(-0x7bac);
        c.set({{3, running}, {0, 0}});
        c.put8(running, 0);
        return false;
    }

    Word append() {
        const auto index = history.count();
        const auto player = appearance.player();
        c.put32(history.rows() + index * History::stride, player);
        const auto nation = c.u32(staff + 12);
        const auto nationId = nation ? c.u32(nation + 0x68) : Word(-1);
        c.put32(history.next() + 4, nationId);
        // The owner and buffer can alias. Reload both fields after each
        // store and leave the three padding bytes in every record intact.
        for (Word offset : {8, 10, 12, 16, 18, 20}) c.put16(history.next() + offset, 0);
        const auto used = history.count();
        const auto base = history.rows();
        history.count(used + 1);
        c.put8(base + used * History::stride + 14, 0);
        const auto tail = history.count() - 1;
        return history.rows() + tail * History::stride;
    }

    std::optional<Word> lookup() {
        const auto id = appearance.player();
        const auto staffSlot = c.toc(-0x7be0);
        auto row = history.rows();
        staff = c.u32(staffSlot) + id * 0x70;
        c.set({{5, id}, {29, staff}});
        Word n = 0;
        auto count = history.count();
        while (Int(n) < Int(count)) {
            if (c.u32(row) == id) return row;
            ++n;
            row += History::stride;
            count = history.count();
        }
        const auto capacity = history.capacity();
        c.set({{6, n}, {4, count}});
        if (count == capacity && !grow(capacity)) return std::nullopt;
        return append();
    }

    int competitionWeight(Word assignment) {
        const Int strength = c.i16(team + 0x1ec);
        const Int prestige = c.i16(assignment + 24);
        const int base = std::int8_t(prestige * (strength / 500) / 20);
        const int adjustment = std::int8_t((strength - 5000) / 1700);
        c.set({{8, 0x66666667}, {9, Word(strength)}});
        return std::clamp(int(std::int8_t(base + adjustment)), 1, 20);
    }
    int independentWeight() {
        const int strength = c.i16(team + 0x1ec);
        const auto nation = c.u32(team + 0x2c);
        const int reputation = c.i16(nation + 0xac);
        c.compare(0, reputation, 7000);
        if (reputation <= 7000) c.compare(0, reputation, 4000);
        const int scale = reputation > 7000 ? 16 : reputation > 4000 ? 8 : 4;
        return (strength / 500) * scale / 20;
    }

    Points points() {
        const auto assignment = c.u32(match + 0x14);
        // If an indexed competition has no assignment, the original keeps
        // the caller's r28. The two-sided scan supplies its row offset.
        Word weight = c.r(28);
        if (assignment) weight = Word(competitionWeight(assignment));
        int kind = 0;
        if (competition) {
            kind = std::int8_t(c.u8(competition + 0x42));
            c.compare(0, kind, 3);
            if (kind != 3) c.compare(0, kind, kind < 3 ? 2 : 5);
        } else weight = Word(independentWeight());
        const Word product = weight * Word(appearance.grade());
        // The final power-of-two shift of the signed reciprocal product
        // also defines the PowerPC carry flag seen by the caller.
        carry(high(0x66666667, product), kind == 4 ? 3 : kind == 2 ? 4 : 5);
        return Points::weighted(Int(product), kind);
    }

    void add(Word row, Points score) {
        const auto first = c.i16(row + 8);
        c.put16(row + 8, first + score.first);
        c.put16(row + 10, c.i16(row + 10) + score.second);
        c.put16(row + 12, c.i16(row + 12) + score.third);
        c.put8(row + 14, c.u8(row + 14) + 1);
        const auto goals = c.i16(row + 16);
        c.put16(row + 16, goals + c.u8(appearance.base + 0x21));
        const auto assists = c.i16(row + 18);
        c.put16(row + 18, assists + c.u8(appearance.base + 0x27));
        const Word red = c.u8(appearance.base + 0x2d);
        const Word yellow = c.u8(appearance.base + 0x2c);
        const auto cards = c.i16(row + 20);
        c.put16(row + 20, cards + yellow + 2 * red);
        c.set({{3, row}, {4, yellow}, {5, Word(cards)}, {6, Word(first)}, {7, Word(score.first)}});
    }
    void run() {
        begin();
        if (const auto row = lookup()) add(*row, points());
        finish<23>(0x90, c.r(3));
    }
};
inline void creditPlayer(State& s, Port* port) { Credit(s, 0x1044e6c0, port).run(); }

struct Match : Call {
    using Call::Call;
    const Word match = c.r(4), results = c.r(5), filter = c.r(6);
    Word staffCount{}, staffBase{};

    bool eligible(Appearance appearance, Word index) {
        const auto id = appearance.player();
        c.set(3, id);
        if (id == Word(-1) || appearance.position() == -5 || index >= 11) return false;
        const Word offset = id * 0x70;
        const Word staff = c.u32(staffBase) + offset;
        c.set({{0, offset}, {3, staff}});
        record(staff);
        if (staff) {
            const Word key = c.u32(staff);
            const Word count = c.u32(staffCount);
            c.set({{4, key}, {0, count}});
            c.compare(0, Int(key), Int(count));
            if (Int(key) >= Int(count)) return false;
        }
        c.set({{4, match}, {12, filter}});
        external(0x10781320, 0x1044e660);
        c.set(2, c.u32(c.sp() + 0x14));
        const Word accepted = Word(std::int8_t(c.r(3)));
        c.set(0, accepted);
        record(accepted);
        return accepted != 0;
    }

    void run() {
        save<20>();
        staffCount = c.toc(-0x7be4);
        staffBase = c.toc(-0x7be0);
        c.set({{30, staffCount}, {21, match}, {31, staffBase}, {20, history.base}, {22, results}, {23, filter}});
        push(0x70);
        const auto type = c.u8(match + 0x3a);
        c.compare(0, type, 1);
        if (type != 1) {
            for (Word side = 0; side < 2; ++side) {
                const Word offset = side * 0x664;
                const Word club = c.u32(match + 0x1c + 4 * side);
                c.set({{25, side}, {27, offset}, {29, club}});
                // All twenty rows are read. The first eleven alone reach
                // the award predicate, even when a substitute has a grade.
                for (Word index = 0; index < 20; ++index) {
                    const Word slot = index * 0x4c;
                    const Appearance appearance{c, results + offset + 0x194 + slot};
                    c.set({{24, index}, {28, slot}, {26, appearance.base}});
                    if (!eligible(appearance, index)) continue;
                    c.set({{3, history.base}, {4, appearance.base}, {5, match}, {6, club}});
                    owned<try_modern_year_ratings>(0x1044e6c0, 0x1044e680);
                }
            }
            c.compare(0, 2, 2);
        }
        finish<20>(0x70, c.r(3));
    }
};
inline void recordMatch(State& s, Port* port) { Match(s, 0x1044e5a0, port).run(); }
} // namespace cm::aot::year_ratings
