#include "fixture.hpp"
#include "cases.hpp"
#include "compat/training/aptitude.hpp"
#include "compat/training/direction.hpp"

namespace cm::checks::training {
void check_aptitude() {
    const auto run = owner::position_aptitude;
    const auto respond = [](State& st, Word t, unsigned n) {
        if (t == rating_query) {
            require(st.r<4>(12) == player, "rating player");
            return Word(0xbfac0000u | std::uint8_t(st.r<4>(16) - 64));
        }
        return reply(st, t, n);
    };
    for (int mask : {-32768, -1, 0,  1,  2,  3,   4,   5,   7,   8,   9,   15,   16,   17,   31,
                     32,     33, 63, 64, 65, 127, 128, 129, 511, 512, 513, 2047, 2048, 2049, 32767}) {
        for (int v : {-128, -127, -126, -65, -63, -33, -20, -1, 0, 1, 5, 20, 64, 126, 127}) {
            auto s = ability_input(mask, v);
            auto result = compare(*s, run, {.reply = respond, .mutation = true});
            const auto adjusted = [v](int field) { return int(std::int8_t(v + field - 64)); };
            const auto raw = [v](int field) { return int(std::int8_t(v + field)); };
            int expected = 0;
            bool valid = true;
            switch (mask) {
            case 1:
                expected = (v + adjusted(0x39) + adjusted(0x2a) + raw(0x35)) / 4;
                break;
            case 2:
            case 4:
                expected = (v + adjusted(0x32) + adjusted(0x3e) + adjusted(0x39)) / 4;
                break;
            case 8:
            case 16:
            case 32:
                expected = (v + adjusted(0x32) + adjusted(0x37) + raw(0x3f) + raw(0x40)) / 5;
                break;
            case 64:
                expected = (v + adjusted(0x33) + adjusted(0x27) + raw(0x36) + raw(0x40)) / 5;
                break;
            case 128:
                expected = (v + raw(0x30)) / 2;
                break;
            case 512:
                expected = std::uint8_t(v);
                break;
            case 2048:
                expected = (v + raw(0x3b)) / 2;
                break;
            default:
                valid = false;
            }
            require(result->r<4>(12) == Word(expected) && result->memory.read<1>(running) == valid,
                    "position aptitude score");
        }
    }
    for (int mask : {1, 2, 8, 64, 128, 512, 2048, 3}) {
        auto s = ability_input(mask, 15);
        const unsigned calls = mask == 2 ? 3 : mask == 3 ? 4 : mask < 128 ? 2 : 0;
        for (unsigned i = 1; i <= calls; ++i) compare(*s, run, {.reply = respond, .stop_at = i});
        if (mask != 512 && mask != 3) {
            guest::Cpu c(*s);
            c.put32(staff + 0x14, 0);
            compare(*s, run, {.reply = respond, .fault = true});
        }
        s->wr<4>(16, 0);
        compare(*s, run, {.fault = true});
    }
    auto s = ability_input(2, 15);
    compare(*s, run, {.reply = respond, .change = [](State& st, Effects& e, Word at, unsigned) {
                          if (at == player + 0x3e && !e.mutated) {
                              e.mutated = true;
                              guest::Cpu(st).put8(staff + 0x61, 0xff);
                          }
                      }});
    report(suitability_entry, 186, {rating_query, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}

void check_direction() {
    const auto run = owner::start_retraining;
    const auto setup = [](int requested, int years, int learning) {
        auto s = position_table(direction_entry, 1, 4);
        guest::Cpu c(*s);
        c.set({{4, row}, {5, 0x10203000 | std::uint8_t(learning)}});
        c.put16(row + 4, requested);
        c.put16(staff + 0x5c, 0xbe00u | std::uint8_t(years));
        return s;
    };
    const auto response = [](int current, int value) -> Reply {
        return [=](State& st, Word t, unsigned n) {
            if (t == positions_entry) return Word(0xa5a50000 | std::uint16_t(current));
            if (t == suitability_entry) {
                require(st.r<4>(12) == task && st.r<4>(16) == staff, "wrong suitability subject");
                return Word(0x12345600 | std::uint8_t(value));
            }
            return reply(st, t, n);
        };
    };
    for (int requested : {-1, 0, 1, 2, 4, 8, 16, 32, 64, 128, 512, 2048}) {
        for (int current : {-1, 0, 1, 2, 4, 8, 16, 24, 32, 56, 64, 72, 120, 0x8001}) {
            for (int years : {-1, 16, 17, 18, 19, 21, 22, 23, 127}) {
                const int learn = (current ^ years) & 1;
                auto s = setup(requested, years, learn);
                auto result = compare(*s, run, {.reply = response(current, 10), .mutation = true});
                const auto value = std::int8_t(result->memory.read<1>(row + 7));
                require(learn ? value > 0 : value < 0, "wrong direction");
            }
        }
    }
    for (int target : {20, 40, 60, 90, 120, 150})
        for (int d : {-2, 0, 2})
            for (int learning : {-128, 0, 1, 127}) {
                auto s = setup(128, 20, learning);
                const int score = target + d;
                auto result = compare(*s, run, {.reply = response(0, 10 + (score - 90) / 2), .mutation = true});
                const int plus = score <= 20    ? 80
                                 : score <= 40  ? 40
                                 : score <= 60  ? 30
                                 : score <= 90  ? 20
                                 : score <= 120 ? 10
                                 : score <= 150 ? 7
                                                : 5;
                const int minus = score <= 20    ? -5
                                  : score <= 40  ? -7
                                  : score <= 60  ? -10
                                  : score <= 90  ? -20
                                  : score <= 120 ? -30
                                  : score <= 150 ? -40
                                                 : -80;
                require(result->memory.read<1>(row + 7) == std::uint8_t(learning ? plus : minus), "threshold");
            }
    auto s = setup(4, 17, 1);
    guest::Cpu c(*s);
    for (unsigned n = 1; n <= 2; ++n) compare(*s, run, {.reply = response(2, 10), .stop_at = n});
    compare(*s, run, {.reply = response(32, -128), .change = [](State& st, Effects& e, Word at, unsigned) {
                          if (at == staff + 0x5c && !e.mutated) {
                              e.mutated = true;
                              guest::Cpu(st).put16(at, 23);
                          }
                      }});
    c.put32(staff + 0x14, 0);
    auto result = compare(*s, run, {.reply = reply, .repeat_unobserved = true});
    require(!result->memory.read<1>(running) && !result->memory.read<1>(row + 7), "missing player");
    for (unsigned n = 1; n <= 4; ++n) compare(*s, run, {.reply = reply, .stop_at = n});
    c.put32(row, 0x12345678);
    compare(*s, run, {.fault = true});
    c.put32(row, 0);
    c.put32(people_cell, fixture + 0x20000 - 0x20);
    c.put32(fixture + 0x20000 - 0xc, player);
    for (int mask : {1, 2, 4, 8, 16, 32, 64, 128, -1})
        for (int current : {0, 1, 8, 32, 64}) {
            c.put16(row + 4, mask);
            compare(*s, run, {.reply = response(current, 10), .fault = true});
        }
    report(direction_entry, 242, {0x10739890, 0x10768810, 0x1077b720, 0x10769b60, positions_entry, suitability_entry});
}
} // namespace cm::checks::training
