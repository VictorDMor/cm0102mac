#pragma once
#include "team.hpp"
#include "guest_fpu.hpp"
#include "rule_fixes.hpp"
#include "squad_manager_adapter.hpp"
#include "stdlib_core_adapter.hpp"
#include <array>

namespace cm::aot::team_award {

// The caller supplies candidates in order. A player already picked can
// improve his score, but keeps his original place, club and shirt number.
// Prefer the first vacancy, then a single move. In play a chain of moves
// can also finish an incomplete starting eleven.
struct Nomination : Method {
    using Method::Method;
    const Word person = c.r(4), club = c.r(5);
    int places() const { return Int(c.r(27)); }

    void finishVote() {
        const auto picked = c.i8(team.base + Team::count);
        c.set(3, picked == places());
        c.set(0, c.u32(c.sp() + 0x88));
        c.set(1, c.sp() + 0x80);
        c.set_f(31, c.f64(c.sp() - 8));
        c.set_lr(c.r(0));
        transfer<23, true>(16);
        c.finish();
    }

    bool duplicate() {
        c.set({{6, 0}, {5, 0}});
        for (int i = 0; i < places(); ++i) {
            c.set(4, c.r(5) + Team::players);
            c.set(0, c.u32(person));
            c.set(4, c.u32(team.base + c.r(4)));
            c.compare(0, Int(c.r(4)), Int(c.r(0)));
            if (c.r(4) == c.r(0)) {
                c.set(3, team.base + i * Team::stride);
                c.set_f(0, c.f32(team.player(i) + 24));
                guest::Fpu(c).fcmp(0, c.f(31), c.f(0));
                if (c.cr(0) & 4) c.put_f32(team.player(i) + 24, c.f(31));
                return true;
            }
            c.set({{5, c.r(5) + Team::stride}, {6, Word(i + 1)}});
        }
        return false;
    }

    void candidate() {
        c.set(0, Word(std::int16_t(c.r(7))));
        record(c.r(0));
        if (!c.r(0)) {
            owned<try_modern_tactics>(0x10117490, 0x1044ad94);
            c.set(7, c.r(3));
        }
        c.put16(c.sp() + 0x3a, c.r(7));
        c.set({{3, team.base}, {4, c.sp() + 0x3a}});
        owned<try_modern_team_award>(0x1044b0e0, 0x1044ada8);
        c.set({{3, c.u32(c.r(28))}, {4, club}, {5, 0}});
        owned<try_modern_squad_manager>(0x104ae570, 0x1044adb8);
        c.set(0, Word(std::int8_t(c.r(3))));
        record(c.r(0));
        if (c.r(0)) {
            c.set({{3, c.u32(c.r(28))}, {4, person}, {5, club}});
            owned<try_modern_squad_manager>(0x104add10, 0x1044add0);
            c.set(3, Word(std::int8_t(c.r(3))));
            owned<try_modern_stdlib_core>(0x10775540, 0x1044add8);
            c.set(26, Word(std::int8_t(c.r(3))));
        }
    }

    // The proposed player's mask lives at +58. An incumbent's mask at
    // +56 is recomputed from his current profile on each relocation.
    int vacancy(Word slot) {
        c.set({{3, Word(c.i16(c.sp() + slot))}, {4, 0}, {5, 0}, {7, 0}});
        for (int i = 0; i < places(); ++i) {
            c.set(0, c.r(4) + Team::players);
            c.set(0, c.u32(team.base + c.r(0)));
            if (c.r(0) == Word(-1)) {
                c.set(0, c.r(5) + Team::positions);
                c.set(6, Word(c.i16(team.base + c.r(0))));
                c.set(0, c.r(6) & c.r(3));
                if (c.r(0) == c.r(6)) return i;
            }
            c.set({{4, c.r(4) + Team::stride}, {5, c.r(5) + 2}, {7, Word(i + 1)}});
        }
        c.set(0, c.r(7));
        c.compare(0, Int(c.r(0)), places());
        return -1;
    }

    void place(Word index, bool moved) {
        const Word row = team.player(index);
        if (!moved) {
            c.set(4, c.u32(person));
            c.set(5, index * Team::stride);
            c.put32(row, c.r(4));
        } else c.put32(row, c.u32(person));
        c.put_f32(row + 24, c.f(31));
        c.put32(row + 16, c.u32(club));
        c.put8(row + 20, c.r(26));
        for (Word offset : {0, 4, 8}) {
            const unsigned reg = !moved && offset == 0 ? 4 : 3;
            c.set(reg, c.u32(person + 40 + offset));
            c.compare_logical(0, c.r(reg), 0);
            const Word id = c.r(reg) ? c.u32(c.r(reg) + 32) : Word(-1);
            c.put32(row + 4 + offset, id);
        }
        c.put8(team.base + Team::count, c.u8(team.base + Team::count) + 1);
    }

    void movePlayer(Word source, Word dest) {
        const auto from = team.player(source), to = team.player(dest);
        c.set({{4, dest * Team::stride}, {5, source * Team::stride + team.base}});
        for (Word field : {0, 4, 8, 12, 16}) c.put32(to + field, c.u32(from + field));
        c.put8(to + 20, c.u8(from + 20));
        c.set_f(0, c.f32(from + 24));
        c.put_f32(to + 24, c.f(0));
    }

    void incumbentMask() {
        c.set(3, c.r(4) * 112);
        c.set(4, c.u32(c.r(31)));
        c.set(0, c.r(3) + 20);
        c.set(3, c.u32(c.r(4) + c.r(0)));
        owned<try_modern_tactics>(0x10117490, 0x1044af38);
        c.put16(c.sp() + 0x38, c.r(3));
        c.set({{3, team.base}, {4, c.sp() + 0x38}});
        owned<try_modern_team_award>(0x1044b0e0, 0x1044af48);
    }

    // Only after the original search fails, find the shortest chain of
    // position changes ending at an empty starting place. Visit each
    // place once, in formation order. Move backwards so no player is lost.
    using Masks = std::array<Word, Team::capacity>;
    void completeEleven(const Masks& direct) {
        bool incomplete = false;
        for (Word i = 0; i < 11; ++i)
            if (c.u32(team.player(i)) == Word(-1)) incomplete = true;
        if (!incomplete) return;

        constexpr Word candidateSlot = Team::capacity;
        std::array<Word, Team::capacity> parent, queue;
        parent.fill(Word(-1));
        Word end = 0;
        // Reuse the masks already read in the single-move search.
        for (Word i = 0; i < Word(places()); ++i) {
            if (direct[i] == Word(-1)) continue;
            parent[i] = candidateSlot;
            queue[end++] = i;
        }
        for (Word next = 0; next < end; ++next) {
            const Word source = queue[next];
            Word mask = direct[source];
            if (mask == Word(-1)) {
                const Word id = c.u32(team.player(source));
                if (id >= c.u32(c.toc(-0x7be4)) || !c.u32(c.u32(c.r(31)) + id * 112 + 20)) continue;
                c.set(4, id);
                incumbentMask();
                mask = c.u16(c.sp() + 0x38);
            }
            for (Word i = 0; i < Word(places()); ++i) {
                if (parent[i] != Word(-1)) continue;
                const auto required = c.u16(team.mask(i));
                if ((mask & required) != required) continue;
                parent[i] = source;
                if (c.u32(team.player(i)) != Word(-1)) {
                    queue[end++] = i;
                } else if (i < 11) {
                    Word slot = i;
                    while (parent[slot] != candidateSlot) {
                        movePlayer(parent[slot], slot);
                        slot = parent[slot];
                    }
                    return place(slot, true);
                }
            }
        }
    }

    void replace() {
        const bool search = rule_fixes_enabled() && places() >= 11 && places() <= int(Team::capacity);
        Masks direct;
        if (search) direct.fill(Word(-1));
        c.set({{28, 0}, {30, 0}, {29, 0}});
        for (int i = 0; i < places(); ++i) {
            c.set(0, c.r(30) + Team::players);
            c.set(4, c.u32(team.base + c.r(0)));
            if (c.r(4) != Word(-1)) {
                c.set(3, c.r(29) + Team::positions);
                c.set(0, Word(c.i16(c.sp() + 0x3a)));
                c.set(3, Word(c.i16(team.base + c.r(3))));
                c.set(0, c.r(0) & c.r(3));
                c.compare(0, Int(c.r(3)), Int(c.r(0)));
                if (c.r(0) == c.r(3)) {
                    incumbentMask();
                    const auto dest = vacancy(0x38);
                    if (dest >= 0) {
                        movePlayer(i, dest);
                        return place(i, true);
                    }
                    if (search) direct[i] = c.u16(c.sp() + 0x38);
                }
            }
            c.set({{30, c.r(30) + Team::stride}, {29, c.r(29) + 2}, {28, Word(i + 1)}});
        }
        c.compare(0, Int(c.r(28)), places());
        if (search) completeEleven(direct);
    }

    void run() {
        save<32>();
        c.put_f64(c.sp() - 8, c.f(31));
        c.set_f(31, c.f(1));
        transfer<23, false>(16);
        c.set({{23, team.base}, {24, person}});
        record(person);
        c.set({{31, c.toc(-0x7be0)}, {28, c.toc(-0x7a98)}, {25, club}, {26, 0}});
        push(0x80);
        c.set(3, c.u8(team.base + Team::bench));
        c.set(0, c.r(3) + 11);
        c.set(27, Word(std::int8_t(c.r(0))));
        if (!person) return finishVote();
        c.set(3, c.u32(person + 20));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return finishVote();
        c.compare_logical(0, club, 0);
        if (!club || duplicate()) return finishVote();
        candidate();
        const auto open = vacancy(0x3a);
        if (open >= 0) place(open, false);
        else replace();
        finishVote();
    }
};

inline void nominate(State& s, Port* port) { Nomination(s, 0x1044aca0, port).run(); }
} // namespace cm::aot::team_award
