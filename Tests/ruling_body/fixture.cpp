#include "fixture.hpp"
#include "compat/ruling_body/fixture.hpp"
namespace cm::checks::rulebooks {
namespace {
constexpr Word game = fixture + 0x1554, sheet = fixture + 0x3800, home = club, away = club + 0x300,
               match_filter = fixture + 0x3200;
constexpr Word first = sheet + 0x194, second = first + 0x664;
constexpr Word served = staff + 0x30, referred = served + 4;
struct Match {
    Word left = 1, right = 1, serve = 1;
    bool friendly = false, reserves = false, range = false, alternate = false, marked = false;
    bool null_person = false;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        switch (target) {
        case 0x10494d20:
            require(c.r(3) == match_filter && c.r(4) == directory, "Friendly filter");
            return friendly ? 0x80 : 0x100;
        case 0x100c7d00:
        case 0x100ce250:
            require(c.r(3) == home || c.r(3) == away, "Club range argument");
            return target == 0x100c7d00 ? range : alternate;
        case 0x10082f20:
            require(c.r(3) == staff + 0x300, "Contract manager");
            if (!c.r(4)) return 0;
            switch (c.u32(c.r(4))) {
            case 1:
                return 0;
            case 2:
                return staff + 0x100;
            default:
                return staff + 0x180;
            }
        case 0x100e0250:
            require(c.r(3) == manager && (c.r(4) == 0 || c.r(4) == 1) && c.r(5) == 0x82 && c.r(6) == 1,
                    "Credit one match");
            c.put32(served, c.u32(served) + 1);
            return 0;
        case 0x100e05c0:
            require(c.r(3) == manager && (c.r(4) == home || c.r(4) == away), "Serve key holders");
            c.put32(served, c.u32(served) + 100);
            return 0;
        case 0x100e8780:
            require(c.r(3) == manager && c.r(5) == game && c.r(6) == book, "Review match incident");
            return c.r(4) == first + 0x4c || c.r(4) == second + 0x4c ? 0x81 : 0;
        case 0x10781320:
            require(c.r(3) == book && c.r(5) == game && c.r(12) == 0x124800, "Referral method");
            c.put32(referred, c.u32(referred) + 1);
            c.put32(c.sp() + 0x14, toc);
            c.set(2, 0x8a8b8c8d);
            return 7;
        default:
            throw std::runtime_error("Unknown fixture service");
        }
    }
    void check(bool interrupt = false) const {
        auto s = input(0x105bbee0);
        guest::Cpu c(*s);
        c.set({{4, game}, {5, sheet}, {6, left}, {7, right}, {8, serve}});
        c.put32(toc - 0x7b54, staff);
        c.put32(staff, match_filter);
        c.put32(toc - 0x7b7c, staff + 4);
        c.put32(staff + 4, staff + 0x300);
        c.put32(toc - 0x7be4, staff + 8);
        c.put32(staff + 8, 8);
        c.put32(toc - 0x7aa8, staff + 12);
        c.put32(staff + 12, reserves ? 14 : 99);
        c.put32(table + 0x10, 0x124800);
        c.put32(game, 14);
        c.put32(game + 0x14, directory);
        c.put32(game + 0x1c, home);
        c.put32(game + 0x20, away);
        c.put8(game + 0x40, marked);
        c.put8(game + 0x41, marked);
        c.put8(staff + 0x138, 0x17);
        c.put8(staff + 0x1b8, 0xfe);
        if (null_person) c.put32(people_slot, 0);
        for (Word i = 0; i < 9; i++) c.put32(people + i * 0x70, i == 3 ? 8 : i);
        for (auto side : {home, away}) {
            for (Word i : {0u, 2u, 3u, 49u}) c.put32(side + 0x98 + 4 * i, people + (i == 49 ? 1 : i) * 0x70);
        }
        for (auto team : {first, second}) {
            for (Word i = 0; i < 20; i++) {
                const auto at = team + i * 0x4c;
                c.put32(at, i < 8 ? i : (i == 8 || i == 11 || i == 19) ? 0 : ~0u);
                c.put32(at + 4, i == 8 ? ~0u : 1);
                c.put8(at + 0x2d, i == 5 ? 0 : 1);
                c.put8(at + 0x2c, i == 6 ? 2 : 0);
                c.put8(at + 0x2e, i == 4 || i == 7 ? 9 : 10);
                c.put8(at + 0x2f, i == 4 ? 10 : 9);
                c.put8(at + 0x32, i == 11 ? 0xff : 0);
                if (null_person && i) c.put32(at, ~0u);
            }
        }
        auto result = exercise(*s, owner::process_fixture, *this, interrupt);
        guest::Cpu out(*result);
        const Word sides = bool(std::int8_t(left)) + bool(std::int8_t(right));
        const Word credit = !std::int8_t(serve) ? 0 : range && !alternate && marked ? 100 : 2;
        const Word notifications = null_person ? 1 : friendly && !reserves ? 0 : (reserves ? 3 : 6) + Word(range);
        require(out.u32(served) == sides * credit, "Service count");
        require(out.u32(referred) == sides * notifications && out.r(2) == toc, "Incident count or TOC");
        if (interrupt) {
            suite.compare(*s, owner::process_fixture, {.reply = *this, .change = replace_at(first, first + 4, ~0u)});
            c.set(5, invalid);
            suite.compare(*s, owner::process_fixture, {.reply = *this, .fault = true});
        }
    }
};
} // namespace
void check_fixture() {
    Match{}.check(true);
    Match{1, 1, 1, false, true, true, false, true}.check(true);
    Match{0x80, 1, 0x99, false, false, true, true, true}.check();
    Match{1, 0x80, 1, true, false, true}.check();
    Match{0x100, 1, 1, true, true}.check();
    Match{1, 0, 1}.check();
    Match{0x100, 0x100}.check();
    Match{1, 1, 0x100}.check();
    Match{1, 1, 0, false, false, false, false, false, true}.check();
}
} // namespace cm::checks::rulebooks
