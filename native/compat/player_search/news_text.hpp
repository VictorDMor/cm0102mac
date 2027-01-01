#pragma once
#include "phrases.hpp"
#include <optional>

namespace cm::aot::player_search {
struct NewsText : Phrases {
    using Phrases::Phrases;
    Word begin(Word article, Word cursor, Word back) {
        c.set({{0, 0}, {3, article}});
        c.put8(cursor, 0);
        return field(article, cursor, back);
    }
    // A compound identity advances the same byte index as the numeric
    // fields. It can consume a variable number of fields.
    Word field(Word article, Word cursor, Word back, auto commit) {
        const Word index = keep(4, c.u8(cursor));
        commit();
        c.set(3, article);
        c.put8(cursor, keep(0, index + 1));
        return invoke<0x102cb570>(back);
    }
    Word field(Word article, Word cursor, Word back) {
        return field(article, cursor, back, [] {});
    }
    bool validId(Word value) {
        c.compare(0, Int(value), -1);
        return Int(value) > -1;
    }
    void name(Word identity, Word dest, Word back, Word form = 1) {
        c.set(3, c.u32(identity));
        c.set(6, dest);
        c.set(4, c.u32(identity + 4));
        c.set(7, 200);
        c.set(5, c.u32(identity + 8));
        c.set(8, form);
        c.set(9, c.u32(identity + 12));
        invoke<0x100cb590>(back);
    }
    bool matches(Word identity, Word people, Word back) {
        const Word id = keep(0, c.u32(identity + 12));
        if (!validId(id)) return false;
        c.set(0, id * 112);
        const Word base = keep(3, c.u32(people));
        c.set(4, c.u32(identity));
        c.set(7, identity + 16);
        c.set(5, c.u32(identity + 4));
        c.set(6, c.u32(identity + 8));
        return flag(invoke<0x100cbde0>(back, {base + id * 112}));
    }
    Word person(Word identity, Word people, unsigned reg) {
        const Word id = keep(0, c.u32(identity + 12));
        const Word table = keep(3, c.u32(people));
        return keep(reg, table + keep(0, id * 112));
    }

    struct Links {
        Word output, buffer, people, identity, slot, scoutName, place;
        unsigned assignment;
    };
    // The name links to the scout recorded in the news item. The
    // destination links only if that scout still occupies the slot.
    void append(const Links& links, Word back, bool full, std::optional<Word> managerCell = {}) {
        invoke<0x1074b830>(back, {links.output, links.buffer});
        activate(links, back + 44, full, managerCell);
    }
    void activate(const Links& links, Word match, bool full, std::optional<Word> managerCell = {}) {
        const auto& [output, buffer, people, identity, slot, label, place, reg] = links;
        if (!matches(identity, people, match)) return;
        if (full) {
            const Word id = keep(0, c.u32(identity + 12));
            c.set(3, output);
            const Word base = keep(6, c.u32(people));
            c.set(4, label);
            const Word offset = keep(0, id * 112);
            invoke<0x1074bab0>(match + 40, {output, label, 0x7d7, base + offset});
        }
        const Word lookup = match + (full ? 56 : 24) + (managerCell ? 0 : 4);
        if (!managerCell) {
            managerCell = load(3, -0x7b1c);
            c.set({{4, slot}, {5, 0}});
        }
        const Word assignment = keep(reg, invoke<0x1030f2a0>(lookup, {c.u32(*managerCell), slot, 0}));
        const Word stored = assignment + 376;
        const Word holder = matches(stored, people, lookup + 48) ? person(stored, people, 4) : keep(4, 0);
        const Word original = person(identity, people, 0);
        c.compare_logical(0, holder, original);
        if (holder == original) invoke<0x1074bab0>(lookup + 124, {output, place, 0x7e4, slot});
    }
};
} // namespace cm::aot::player_search
