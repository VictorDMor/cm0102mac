#include "fixture.hpp"
#include "cases.hpp"
#include "compat/training/adjustments.hpp"
#include "compat/training/effects.hpp"

namespace cm::checks::training {
void check_adjustments() {
    for (Word entry : {exchange_entry, effect_entry}) {
        const auto run = entry == exchange_entry ? owner::exchange_adjustments : owner::attribute_change;
        const auto answer = [=](bool replace, Word a, Word b) -> Reply {
            return [=](State& st, Word target, unsigned n) -> Word {
                guest::Cpu c(st);
                if (target == rating_entry) {
                    require(c.r(3) == staff, "attribute query");
                    if (n == 3 && replace) c.put8(c.sp() + 0x40, 0x81);
                    return n == 1 ? a : b;
                }
                if (target == apply_entry) {
                    require(c.r(3) == task && c.r(4) == staff && c.r(5) == c.sp() + 0x40, "temporary training changes");
                    for (Word i = 0; i < 5; ++i) c.put8(out + 8 * n + i, c.u8(c.r(5) + i));
                }
                return reply(st, target, n);
            };
        };
        for (int k = 0; k < 256; ++k) {
            auto s = roster(0, 5);
            s->pc = entry;
            guest::Cpu c(*s);
            c.set(5, 0x8475e000 | Word(entry == exchange_entry ? 0 : k));
            c.put8(selection + 4, k);
            c.put8(selection + 5, k + 37);
            c.put8(selection + 6, k + 77);
            const auto result = compare(*s, run, {.reply = answer(false, k, 256 - k), .mutation = true});
            for (Word i = 0; i < 5; ++i) {
                const auto packed = std::uint8_t(s->memory.read<1>(selection + 4 + i / 2));
                const auto delta = std::int8_t((i % 2 ? std::int8_t(packed << 4) : std::int8_t(packed)) >> 4);
                if (entry == exchange_entry) {
                    require(std::int8_t(result->memory.read<1>(previous_delta - i)) == delta &&
                                std::int8_t(result->memory.read<1>(out + 8 + i)) == -delta,
                            "unpacked and saved change");
                } else {
                    require(std::int8_t(result->memory.read<1>(out + 16 + i)) == -delta &&
                                std::int8_t(result->memory.read<1>(out + 32 + i)) == delta,
                            "restored change");
                }
            }
            if (entry == effect_entry) require(result->r<4>(12) == Word(std::int8_t(2 * k - 256)), "signed effect");
        }
        auto s = roster(0, 5);
        s->pc = entry;
        guest::Cpu c(*s);
        c.set(5, 0);
        for (unsigned n = 1; n <= (entry == exchange_entry ? 1u : 4u); ++n)
            compare(*s, run, {.reply = answer(false, 1, 2), .stop_at = n});
        if (entry == exchange_entry) {
            const auto split = compare(
                *s, run, {.reply = answer(false, 0, 0), .on_write = [](State& st, Effects& e, Word at, unsigned) {
                              if (!e.mutated && at == previous_delta) {
                                  e.mutated = true;
                                  st.memory.write<1>(selection + 4, 0x81);
                              }
                          }});
            require(split->memory.read<1>(previous_delta) == 0 && split->memory.read<1>(previous_delta - 1) == 1 &&
                        split->memory.read<1>(out + 8) == 8,
                    "one read per saved change");
            for (int flag : {-128, -1, 1, 2, 127}) {
                c.set(5, Word(flag));
                for (Word i = 0; i < 5; ++i) c.put8(previous_delta - i, flag + i);
                const auto restored = compare(*s, run, {.reply = answer(false, 0, 0), .mutation = true});
                for (Word i = 0; i < 5; ++i)
                    require(restored->memory.read<1>(out + 8 + i) == std::uint8_t(flag + i), "saved changes");
            }
        } else {
            const auto changed = compare(*s, run, {.reply = answer(true, 1, 2)});
            require(changed->memory.read<1>(out + 32) == 0x7f, "second query replaced a byte");
        }
        c.set(5, 0);
        c.put32(player, 0x10821080);
        compare(*s, run, {.reply = answer(false, 1, 2), .fault = true});
        c.put32(staff + 0x14, 0);
        compare(*s, run, {.reply = reply});
        c.set(4, 0);
        compare(*s, run, {.reply = reply});
        for (unsigned n = 1; n <= 4; ++n) compare(*s, run, {.reply = reply, .stop_at = n});
        std::set<Word> deps{apply_entry, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60};
        if (entry == effect_entry) deps.insert(rating_entry);
        report(entry, entry == exchange_entry ? 102 : 101, deps);
    }
}

void check_effects() {
    const auto apply = owner::apply_adjustments;
    const auto answer = [](Word n, Word address = table) -> Reply {
        return [=](State& st, Word target, unsigned step) -> Word {
            if (target != find_entry) return reply(st, target, step);
            guest::Cpu c(st);
            require(c.r(3) == task && c.r(4) == staff && c.r(5) == c.sp() + 0x38, "positions call");
            c.put32(c.r(5), address);
            return n;
        };
    };
    for (int initial : {-128, -125, -1, 0, 1, 10, 20, 21, 125, 127})
        for (int delta : {-128, -5, -2, -1, 0, 1, 2, 5, 127})
            for (int prior : {-8, -3, 0, 3, 7}) {
                auto s = adjustments(delta, prior, initial);
                const auto result = compare(*s, apply, {.reply = answer(0), .mutation = true});
                const int d = (prior + delta) / 2 - prior / 2;
                require(result->memory.read<1>(selection + 4) == Word((prior + delta) & 15) * 17 &&
                            result->memory.read<1>(selection + 6) == Word(((prior + delta) & 15) * 16 + (prior & 15)),
                        "five packed deltas");
                for (Word field : {0x22, 0x1b, 0x3f, 0x29})
                    require(std::int8_t(result->memory.read<1>(player + field)) ==
                                (d ? std::clamp(initial + d, 1, 20) : initial),
                            "rating limits");
                for (Word field : {0x23, 0x27, 0x2a, 0x3a, 0x39})
                    require(std::int8_t(result->memory.read<1>(player + field)) ==
                                (d ? std::clamp(initial + 6 * d, -125, 125) : initial),
                            "underlying limits");
            }
    for (Word i = 0; i < 5; ++i)
        for (int delta : {-5, -1, 1, 2, 7}) {
            auto s = adjustments(0, -2, 9);
            s->memory.write<1>(changes + i, std::uint8_t(delta));
            compare(*s, apply, {.reply = answer(0), .mutation = true});
        }
    constexpr std::array<Word, 10> fields{0xf, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x18, 0x19, 0x17};
    constexpr std::array<Word, 10> masks{1, 2, 4, 8, 16, 32, 64, 128, 512, 2048};
    for (int level : {-128, 14, 15, 127})
        for (Word key : {0x8000, 0xffff, 0,  1,  2,   3,   4,   5,   8,   9,    16,   17,
                         32,     33,     64, 65, 128, 129, 256, 512, 513, 1024, 2048, 2049}) {
            auto s = adjustments(1, 3, 12);
            guest::Cpu c(*s);
            c.put16(table + 4, key);
            c.put8(table + 6, level);
            for (auto field : fields) c.put8(player + field, 15);
            const auto result = compare(*s, apply, {.reply = answer(1), .mutation = true});
            for (unsigned i = 0; i < fields.size(); ++i)
                require(result->memory.read<1>(player + fields[i]) == (key == masks[i] ? level >= 15 ? 20 : 1 : 15),
                        "position lookup");
        }
    {
        auto s = adjustments(1, 0, 1);
        guest::Cpu c(*s);
        for (Word i = 0; i < 10; ++i) {
            c.put8(player + fields[i], 20);
            c.put16(table + 8 * i + 4, masks[i]);
            c.put8(table + 8 * i + 6, 14);
        }
        const auto result = compare(*s, apply, {.reply = answer(10)});
        for (Word i = 0; i < 10; ++i)
            require(result->memory.read<1>(player + fields[i]) == (i == 6 || i == 9 ? 20 : 1), "last role and side");
        for (auto field : fields) c.put8(player + field, 14);
        c.put8(table + 6, 15);
        c.put8(table + 14, 15);
        for (Word i = 0; i < 2; ++i) {
            c.put8(table + 6, 14);
            c.put16(table + 4, masks[i]);
            c.put8(player + fields[i], 20);
            const auto alone = compare(*s, apply, {.reply = answer(1), .mutation = true});
            require(alone->memory.read<1>(player + fields[i]) == 20, "removed the only remaining role");
            c.put8(player + fields[i], 14);
        }
        c.put16(table + 4, masks[0]);
        c.put8(table + 6, 15);
        const auto promoted = compare(*s, apply, {.reply = answer(10)});
        require(promoted->memory.read<1>(player + 0x11) == 14, "promotion did not raise original counts");
        compare(*s, apply, {.reply = answer(0xffffffff)});
        compare(*s, apply, {.reply = answer(2, 0x43000000), .fault = true});
        compare(*s, apply, {.stop_at = 1});
        c.put32(staff, 90);
        compare(*s, apply);
        c.put32(staff, 89);
        c.put32(staff + 0x14, 0);
        compare(*s, apply, {.reply = reply});
        for (unsigned n = 1; n <= 4; ++n) compare(*s, apply, {.reply = reply, .stop_at = n});
        c.set(4, 0);
        compare(*s, apply, {.reply = reply});
        for (unsigned n = 1; n <= 4; ++n) compare(*s, apply, {.reply = reply, .stop_at = n});
    }
    {
        auto s = adjustments(2, 0, 0);
        const auto live =
            compare(*s, apply, {.reply = answer(0), .on_write = [](State& st, Effects& e, Word at, unsigned) {
                                    if (!e.mutated && at == player + 0x22) {
                                        e.mutated = true;
                                        st.memory.write<1>(selection + 5, 0x75);
                                        st.memory.write<1>(changes + 3, 0xfe);
                                    }
                                }});
        require((live->memory.read<1>(selection + 5) & 15) == 3, "live deltas");
        for (Word i = 0; i <= 4; ++i) {
            s->wr<4>(20, fixture + 0x20000 - i);
            compare(*s, apply, {.fault = true});
        }
    }
    report(apply_entry, 771, {find_entry, 0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}
} // namespace cm::checks::training
