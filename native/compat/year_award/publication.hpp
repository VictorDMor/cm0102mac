#pragma once
#include "podium.hpp"
#include "compat/runtime/award_news.hpp"
#include "database_adapter.hpp"
#include "tactics_adapter.hpp"
#include "transfer_manager_native_adapter.hpp"

namespace cm::aot::year_award {

struct Publication : compat::AwardNews {
    using AwardNews::AwardNews;
    const Word object = c.r(3), results = c.r(4);

    // The first two slots identify the award. Each place supplies three
    // names, a staff key and a club. The story type splits second and third.
    void placing(Word row, Word index, Word back) {
        field(index, c.u32(row + 4), back);
        field(index + 1, c.u32(row + 8), back + 16);
        field(index + 2, c.u32(row + 12), back + 32);
        field(index + 3, c.u32(row + 16), back + 48);
        field(index + 4, c.u32(row + 24), back + 64);
    }

    Word winner() {
        const auto id = c.u32(results + 16);
        const auto staff = c.u32(c.r(31));
        c.set(0, id * 112);
        return staff + c.r(0);
    }

    void player() {
        field(20, c.u32(winner() + 0x1c), 0x1044d444);
        c.set(3, c.u32(winner() + 0x14));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        owned<try_modern_tactics>(0x10117490, 0x1044d464);
        field(21, Word(std::int16_t(c.r(3))), 0x1044d474);
        const auto id = c.u32(results + 16), club = c.u32(results + 24);
        const auto teams = c.toc(-0x7be8);
        c.set({{5, id * 112}, {6, c.u32(c.r(31))}, {4, c.u32(teams)}, {0, club * 584}});
        c.set({{3, c.r(6) + c.r(5)}, {4, c.r(4) + c.r(0)}});
        owned<try_modern_database>(0x100d71a0, 0x1044d49c);
        field(22, c.r(3), 0x1044d4ac);
    }

    Word recipients() {
        c.set(3, c.u32(c.toc(-0x7b40)));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return 0;
        c.set(4, winner());
        c.set(0, c.u32(c.r(4) + 0x14));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return 0;
        c.set({{6, clubs()}, {5, 0xda}, {7, 30}});
        owned<try_modern_transfer_manager_native>(0x103fc710, 0x1044d4e8);
        return c.r(3);
    }

    enum class Audience { division, nation, continent };

    bool covered(Audience scope) {
        if (scope == Audience::division) {
            c.set(5, c.u32(c.r(29)));
            c.set(0, c.u32(object + 12));
            c.set(3, c.u32(c.r(5) + 48));
        } else {
            c.set(4, c.u32(object + 8));
            c.compare_logical(0, c.r(4), 0);
            if (!c.r(4)) return false;
            c.set(3, c.u32(c.r(31)));
            if (scope == Audience::nation) {
                c.set(0, c.u32(c.r(4) + 8));
                c.set(3, c.u32(c.r(3) + 44));
            } else {
                c.set(3, c.u32(c.r(3) + 44));
                c.compare_logical(0, c.r(3), 0);
                if (!c.r(3)) return false;
                c.set(3, c.u32(c.r(3) + 116));
                c.set(0, c.u32(c.r(4) + 4));
            }
        }
        c.compare_logical(0, c.r(3), c.r(0));
        return c.r(3) == c.r(0);
    }

    void outsideClubs(Audience scope, Word back) {
        const int count = std::int8_t(c.r(26));
        if (scope != Audience::division) c.set(31, clubs());
        c.set({{27, Word(count)}, {29, clubs()}, {26, 0}});
        for (int i = 0; ; ++i) {
            c.set(0, Word(i));
            c.compare(0, i, count);
            if (i >= count) break;
            if (!covered(scope)) {
                c.set({{3, c.u32(c.r(30))}, {4, item()}});
                if (scope != Audience::division) c.set(5, c.u32(c.r(29)));
                owned<try_modern_news>(0x102cc140, back);
            }
            c.set(29, c.r(29) + 4);
            if (scope != Audience::division) c.set(31, c.r(31) + 4);
            c.set(26, Word(i + 1));
        }
    }

    void send(Word target, Word back) {
        c.set({{3, c.u32(c.r(30))}, {4, item()}});
        owned<try_modern_news>(target, back);
    }

    void distribute() {
        c.set(5, c.u32(object + 12));
        c.compare_logical(0, c.r(5), 0);
        if (c.r(5)) {
            send(0x102cc280, 0x1044d50c);
            return outsideClubs(Audience::division, 0x1044d53c);
        }
        c.set(3, c.u32(object + 8));
        c.compare_logical(0, c.r(3), 0);
        if (c.r(3)) {
            c.set(5, c.u32(c.r(3) + 8));
            c.compare_logical(0, c.r(5), 0);
            if (c.r(5)) {
                send(0x102cc400, 0x1044d578);
                return outsideClubs(Audience::nation, 0x1044d5bc);
            }
            c.set(5, c.u32(c.r(3) + 4));
            c.compare_logical(0, c.r(5), 0);
            if (c.r(5)) {
                send(0x102cc730, 0x1044d5f8);
                return outsideClubs(Audience::continent, 0x1044d648);
            }
        }
        send(0x102cc8e0, 0x1044d670);
    }

    void run() {
        save<26>();
        c.set({{29, results}, {30, c.toc(-0x7bf0)}, {26, c.toc(-0x7b90)}, {28, object},
               {27, c.toc(-0x7b84)}, {4, 27}, {31, c.toc(-0x7be0)}, {5, 0}});
        push(0x1b0);
        c.set(3, item());
        owned<try_modern_news>(0x102bdf90, 0x1044d288);
        field(0, c.u32(object + 16), 0x1044d298);
        field(1, c.u32(object + 20), 0x1044d2a8);
        field(2, c.u16(results), 0x1044d2b8);
        placing(results, 3, 0x1044d2c8);
        placing(results + 24, 8, 0x1044d318);
        field(13, 0x420e9, 0x1044d36c);
        placing(results + 48, 14, 0x1044d37c);
        variation(19, c.r(26), c.r(27), 0x1044d3e4, 0x1044d424);
        player();
        c.set(26, recipients());
        distribute();
        finish<26>(0x1b0, c.r(3));
    }
};
inline void publish(State& s, Port* port) { Publication(s, 0x1044d250, port).run(); }
} // namespace cm::aot::year_award
