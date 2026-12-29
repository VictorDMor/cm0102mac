#pragma once
#include "storage.hpp"
#include "search.hpp"

namespace cm::aot::stadium {
struct Selection {
    Call call;
    Cpu& c;
    const Word manager, match, assigned, special, england, nations;
    Word flags;
    explicit Selection(State& s, Dispatch* port)
        : call(s, port), c(call.c), manager(c.r(3)), match(c.r(5)), assigned(c.r(6)), special(c.toc(-0x7594)),
          england(c.toc(-0x7a10)), nations(c.toc(-0x7b98)), flags(c.r(4)) {}
    Word home() const { return c.u32(match + 0x1c); }
    Word away() const { return c.u32(match + 0x20); }
    Word competition() const { return c.u32(match + 0x14); }
    Word date() const { return c.sp() + 0x48; }
    Word country(Word id) const { return c.u32(nations) + id * 0x128; }
    Word national(Word id) const { return c.u32(country(id) + 0x7c); }
    void mode(Word value) {
        flags = value;
        c.set(25, flags);
    }
    void clear() {
        c.set(3, 0);
        c.put32(match + 24, 0);
        c.put32(match + 4, -1);
    }
    void place(Word ground) {
        c.put32(match + 24, ground);
        c.set(3, c.u32(match + 24));
        c.put32(match + 4, c.u32(c.r(3)));
    }
    bool international(Word back) {
        c.set(3, home());
        const auto result = std::int8_t(call.invoke(0x100c7d00, back));
        c.compare(0, result, 0);
        return result != 0;
    }
    bool smallHome() {
        const auto team = home(), association = c.u32(team + 0x2c);
        c.set(5, team);
        if (!association) return false;
        const auto id = c.u32(special);
        c.set(6, id);
        if (c.u32(association + 0x68) != id || c.i8(match + 0x42) == -1) return false;
        c.set(4, c.u32(match));
        if (c.r(4) != c.u32(c.toc(-0x7a30)) || !c.u32(team + 0x3c)) return false;
        c.set({{3, manager}, {4, national(id)}, {5, date()}});
        if (!std::int8_t(call.invoke(0x104b3070, 0x104b018c))) return false;
        c.set(4, home());
        const auto seats = c.i32(c.u32(home() + 0x3c) + 4);
        c.compare(0, seats, 40000);
        if (seats >= 40000) return false;
        c.put8(match + 0x3c, 1);
        place(national(c.u32(special)));
        c.put8(match + 0x3c, 1);
        c.set({{3, manager}, {4, c.u32(match + 24)}, {5, date()}, {6, 1}});
        call.invoke(0x104b3110, 0x104b01f0);
        return true;
    }
    bool homeGround() {
        const Word year = c.u16(date() + 2);
        c.compare_logical(0, year, 2003);
        if (year < 2003 && international(0x104b00fc) &&
            c.u32(c.u32(home() + 0x2c) + 0x68) == c.u32(england)) mode(32);
        if (smallHome()) return true;
        c.put8(match + 0x3c, 0);
        if (flags != 32 && home() && c.u32(home() + 0x3c)) {
            const Word association = c.u32(home() + 0x2c);
            c.set(4, association);
            c.compare_logical(0, association, 0);
            if (association) {
                const Word id = c.u32(association + 0x68);
                c.set(4, id);
                const auto first = c.u32(c.toc(-0x7a14));
                c.compare(0, Int(id), Int(first));
                if (id != first) c.compare(0, Int(id), c.i32(c.toc(-0x7a00)));
                if (id == first || id == c.u32(c.toc(-0x7a00))) {
                    c.set({{3, c.u32(c.toc(-0x7b54))}, {4, competition()}});
                    const auto specialMatch = std::int8_t(call.invoke(0x10494d20, 0x104b0264));
                    c.compare(0, specialMatch, 0);
                    if (specialMatch) {
                        mode(32);
                        return false;
                    }
                }
            }
            place(c.u32(home() + 0x3c));
            return true;
        }
        if (!international(0x104b0298)) {
            clear();
            return true;
        }
        mode(32);
        return false;
    }

    // Co-hosted tournaments interleave the two hosts' rotation slots.
    // On failure the backup host searches its own later group of four.
    void hosts(Word& primary, Word& backup) {
        const Word event = competition();
        c.set({{22, event}, {3, c.u32(c.toc(-0x7424))}, {4, c.u32(event)}, {5, c.u16(match + 0x2c)},
               {6, c.sp() + 0x50}, {7, c.sp() + 0x54}, {8, 1}});
        const auto count = std::int8_t(call.invoke(0x1049d1c0, 0x104b0344));
        const auto host = [&](Word offset) { return country(c.u32(c.sp() + offset)); };
        if (count == 2) {
            primary = host(0x54);
            c.set({{4, c.u32(nations)}, {5, primary}});
            const auto order = venue::cohosts(flags);
            if (order.retry) {
                backup = host(0x50);
                if (order.first_country) std::swap(backup, primary);
                mode(order.mode);
            }
        } else primary = count == 1 ? host(0x50) : c.u32(event + 8);
        c.set({{28, backup}, {29, primary}});
        c.compare(0, flags & venue::crowd, 0);
        if ((flags & venue::crowd) && international(0x104b0488)) {
            primary = c.u32(home() + 0x2c);
            c.set(29, primary);
        }
    }
    void find(Word host, Word back) {
        c.set({{3, manager}, {4, flags}, {5, c.u32(competition() + 4)}, {6, host}, {7, date()},
               {8, home()}, {9, away()}, {10, match}});
        c.put32(match + 24, call.invoke(0x104b05f0, back));
    }
    void neutral() {
        c.put8(match + 0x3c, 1);
        if (flags & venue::assigned) {
            c.compare(0, Int(assigned), -1);
            if (assigned == Word(-1)) return clear();
            c.put32(match + 4, assigned);
            c.set(3, c.u32(c.toc(-0x7548)));
            c.put32(match + 24, c.r(3) + assigned * 80);
            return;
        }
        c.compare(0, Int(flags), 1);
        if (flags == 1) return clear();
        Word primary = 0, backup = 0;
        hosts(primary, backup);
        c.compare(0, flags & venue::national_ground, 0);
        if ((flags & venue::national_ground) && primary) {
            const auto ground = c.u32(primary + 0x7c);
            c.compare_logical(0, ground, 0);
            if (ground) {
                place(ground);
                c.set({{3, manager}, {4, c.u32(match + 24)}, {5, date()}});
                call.invoke(0x104b3110, 0x104b0508);
                return;
            }
            mode(international(0x104b04bc) ? 32 : 64);
        }
        find(primary, 0x104b0534);
        if (!c.u32(match + 24) && backup) {
            mode(venue::retry_mode(flags));
            find(backup, 0x104b05b0);
        }
        const Word result = c.u32(match + 24);
        c.set(3, result);
        c.compare_logical(0, result, 0);
        c.put32(match + 4, result ? c.u32(result) : Word(-1));
    }
    void run() {
        const Report report{call, c.toc(-0x46dc), c.toc(-0x7ba8), 0};
        c.set({{22, report.text}, {23, report.source}, {24, manager}, {25, flags}, {26, match},
               {27, assigned}, {29, special}, {30, england}, {31, nations}, {3, date()}});
        call.invoke(0x10715880, 0x104aff5c);
        c.set(28, 0);
        c.compare_logical(0, match, 0);
        if (!match) return report.error(0x104aff7c, 0x1f0, 0x58, 0x40);
        clear();
        c.set({{3, c.sp() + 0x38}, {4, Word(c.i16(match + 0x2a))}, {5, c.u16(match + 0x28)}});
        call.invoke(0x107156b0, 0x104affe4);
        copyDate(c, date(), c.sp() + 0x38);
        c.set(4, c.u16(date() + 2));
        if (flags == 0x8000) {
            const Word club = c.u32(c.toc(-0x7314));
            c.set(4, club);
            if (c.u32(home()) != club && c.u32(away()) != club) {
                c.compare(0, c.i32(away()), Int(club));
                return place(c.u32(c.u32(c.toc(-0x7be8)) + 0x248 * club + 0x3c));
            }
            mode(4);
        }
        if (flags == 4 && competition() && c.u32(competition() + 8)) {
            const Word id = c.u32(c.u32(competition() + 8) + 0x68);
            c.compare(0, Int(id), c.i32(england));
            if (id == c.u32(england) && !international(0x104b0098)) {
                c.compare(0, c.i32(c.r(2) - 0x374c), -1);
                if (c.toc(-0x374c) != Word(-1)) {
                    c.put8(match + 0x3c, 1);
                    return place(national(c.u32(c.toc(-0x757c))));
                }
            }
        }
        if (flags || !homeGround()) neutral();
    }
};
inline void select(State& s, Dispatch* port) {
    Selection selection(s, port);
    Frame frame(selection.c, 0x104aff20, 0xa0, {.first_gpr = 22});
    selection.run();
    selection.call.finish(frame, selection.c.r(3));
}
} // namespace cm::aot::stadium
