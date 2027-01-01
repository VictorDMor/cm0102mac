#pragma once
#include "leagues.hpp"
#include "database_adapter.hpp"

namespace cm::aot::setup_start {
// The two Greek divisions are adjusted in order before the Australian
// league. Each pass sees the previous pass's changes to the club table.
inline void sizeSelectedDivisions(State& s, Port* port) {
    Launch call(s, 0x10356180, port);
    auto& c = call.c;
    call.save<32>();
    call.spill(31);
    const auto greece = call.load(3, -0x7598);
    call.save_link();
    const auto nations = call.load(31, -0x7b98);
    call.allocate_frame(0x40);
    const auto active = [&](Word key, Word table) {
        const LeagueNation nation{call.keep(3, table + c.u32(key) * 0x128)};
        return call.flag(nation.flags(c));
    };
    if (active(greece, c.u32(nations))) {
        call.invoke<0x10356220>(0x103561c4, {c.u32(c.toc(-0x6a0c)), 14});
        call.invoke<0x10356220>(0x103561d4, {c.u32(c.toc(-0x6a10)), 14});
    }
    const auto australia = call.load(3, -0x7650);
    if (active(australia, call.keep(4, c.u32(nations))))
        call.invoke<0x10356220>(0x10356204, {c.u32(c.toc(-0x7a44)), 14});
    call.restore<31>(0x40);
}

struct DivisionSize : Launch {
    using Launch::Launch;
    Word competition{}, requested{}, general{}, lower{}, competitions{}, clubs{}, count{}, found{};

    bool signedLess(Word left, Word right) {
        c.compare(0, std::int32_t(left), std::int32_t(right));
        return std::int32_t(left) < std::int32_t(right);
    }
    bool pastClubs(Word club, Word back) {
        c.set(3, club);
        owned<try_modern_database>(0x100c7d00, back);
        return flag(c.r(3));
    }
    Word name() const { return c.u32(competitions) + competition * 0x6c + 0x1a; }

    // Excess clubs are moved to the lower division, starting with the
    // first club beyond the limit in database order.
    void trim() {
        auto club = keep(22, c.u32(clubs));
        Word index = 0;
        while (signedLess(index, c.u32(count))) {
            if (pastClubs(club, 0x10356270)) break;
            const auto current = keep(3, c.u32(club + 0x30));
            if (present(current)) {
                const auto id = c.u32(current);
                c.compare(0, std::int32_t(id), std::int32_t(competition));
                if (id == competition) {
                    if (signedLess(keep(3, Word(std::int16_t(found))), Word(std::int16_t(requested)))) {
                        keep(23, ++found);
                    } else {
                        const auto replacement = c.u32(lower);
                        const auto table = keep(6, c.u32(competitions));
                        c.put32(club + 0x30, table + replacement * 0x6c);
                        formatted(0x103562d0, 0x2695, name());
                    }
                }
            }
            keep(24, ++index);
            club = keep(22, club + 0x248);
        }
        keep(6, Word(std::int16_t(found)));
        keep(7, Word(std::int16_t(requested)));
        if (signedLess(c.r(6), c.r(7))) formatted(0x10356318, 0x26be, name());
    }

    bool eligible(Word club) {
        const auto nation = keep(3, c.u32(club + 0x2c));
        if (!present(nation)) return false;
        const auto table = keep(7, c.u32(competitions));
        const auto target = keep(5, keep(6, competition * 0x6c) + table);
        const auto home = c.u32(target + 8);
        c.compare_logical(0, nation, home);
        if (nation != home) return false;
        const auto current = keep(3, c.u32(club + 0x30));
        if (!present(current)) return true;
        const auto id = keep(4, c.u32(current));
        for (auto slot : {lower, general}) {
            const auto category = c.u32(slot);
            c.compare(0, std::int32_t(id), std::int32_t(category));
            if (id == category) return true;
        }
        const auto rating = keep(3, Word(c.i16(current + 0x18)));
        return signedLess(rating, Word(c.i16(target + 0x18)));
    }

    void fill() {
        auto club = keep(30, c.u32(clubs));
        const auto limit = keep(21, Word(std::int16_t(requested)));
        Word index = keep(28, 0);
        while (signedLess(index, c.u32(count)) && signedLess(Word(std::int16_t(found)), limit)) {
            if (pastClubs(club, 0x10356334)) break;
            if (eligible(club)) {
                keep(23, ++found);
                c.put32(club + 0x30, c.r(7) + c.r(6));
            }
            keep(28, ++index);
            club = keep(30, club + 0x248);
        }
    }
    void run() {
        save<20>();
        clubs = load(28, -0x7be8);
        competition = keep(20, c.r(3));
        general = load(25, -0x6890);
        requested = keep(21, c.r(4));
        lower = load(26, -0x7a0c);
        found = keep(23, 0);
        competitions = load(27, -0x7bbc);
        keep(24, 0);
        count = load(29, -0x7b50);
        message = load(30, -0x7bb8);
        pool = load(31, -0x4e18);
        push(0x70);
        trim();
        fill();
        restore<20>(0x70);
    }
};
inline void sizeDivision(State& s, Port* port) { DivisionSize(s, 0x10356220, port).run(); }
} // namespace cm::aot::setup_start
