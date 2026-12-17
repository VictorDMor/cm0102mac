#include "fixture.hpp"
#include "compat/key_nation/initial.hpp"
namespace cm::checks::nations {
namespace {
constexpr Word group = 0x101932f0, number = 0x101933f0, label = 0x10193420, match = 0x101934f0;
constexpr Word selection = fixture + 0x2300;

void partition() {
    auto s = input(group);
    guest::Cpu c(*s);
    constexpr Word other = fixture + 0x2500, disabled = fixture + 0x2700, third = fixture + 0x2900;
    c.put32(row(1), nation);
    c.put32(row(2), disabled);
    c.put32(row(3), other);
    c.put32(row(33), third);
    c.put8(nation + 0xae, 'A');
    c.put8(nation + 0xe1, 'B');
    c.put8(other + 0x120, 2);
    c.put8(other + 0xae, 'K');
    c.put8(other + 0xe1, 'L');
    c.put8(third + 0x120, 3);
    c.put8(third + 0xae, 0xe7);
    c.put8(third + 0xe1, 0xcc);
    for (unsigned i = 0; i < 34; ++i) c.put8(cells + i, i);
    for (auto filter : {0u, 0x80u})
        for (auto alt : {0u, 1u}) {
            c.set({{3, selection}, {4, filter}, {5, cells}, {6, alt}});
            for (Word count : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u, 0x80u, 0x81u, 0x83u, 0xfeu, 0xffu, 0x12340003u}) {
                const auto reply = [=](State& s, Word t, unsigned n) {
                    guest::Cpu c(s);
                    require(t == 0x10193550 && n == 1 && c.r(3) == selection && !c.u8(selection) &&
                                c.u8(selection + 8) == filter && c.u32(selection + 4) == cells &&
                                c.u8(selection + 10) == alt,
                            "Initial group query");
                    return count;
                };
                auto result = suite.compare(*s, owner::group_by_initial,
                                            {.reply = reply, .mutation = true, .repeat_unobserved = true});
                if (count == (filter ? 2 : 3)) {
                    require(result->memory.read<1>(selection) == Word('K' + alt) && result->r<4>(12) == selection,
                            "Group pivot");
                    suite.compare(*s, owner::group_by_initial, {.reply = reply, .stop_at = 1});
                    auto changed = suite.compare(*s, owner::group_by_initial,
                                                 {.reply = reply, .change = replace_at(cells + 33, third + 0x120, 0)});
                    require(changed->memory.read<1>(selection) == Word('K' + alt), "Read after pivot");
                }
            }
        }
    c.put8(cells + 10, 0xff);
    c.put32(table - 0x4c, other);
    suite.compare(*s, owner::group_by_initial, {.reply = [](State&, Word, unsigned) { return 4u; }, .mutation = true});
    c.put32(row(33), invalid);
    suite.compare(*s, owner::group_by_initial, {.reply = [](State&, Word, unsigned) { return 1u; }, .fault = true});
}
void boundary() {
    auto s = input(number);
    guest::Cpu c(*s);
    c.set(3, selection);
    for (int n = -128; n <= 127; ++n) {
        c.put8(selection + 9, n);
        auto result = suite.compare(*s, owner::group_count, {.mutation = true});
        require(result->r<4>(12) == Word(n > 16 ? 2 : 1), "Group size threshold");
    }
    auto changed =
        suite.compare(*s, owner::group_count, {.change = replace_at(selection + 9, selection + 9, 16u << 24)});
    require(changed->r<4>(12) == 1, "Current group size");
    c.set(3, invalid);
    suite.compare(*s, owner::group_count, {.fault = true});
    s = input(match);
    guest::Cpu d(*s);
    d.set({{3, selection}, {4, nation}});
    for (int alt : {0, 1, 255}) {
        d.put8(selection + 10, alt);
        for (int pivot : {-128, -1, 0, 1, 65, 127})
            for (int letter : {-128, -127, -1, 0, 1, 64, 65, 66, 126, 127}) {
                d.put8(selection, pivot);
                d.put8(nation + (alt ? 0xe1 : 0xae), letter);
                auto result = suite.compare(*s, owner::initial_group, {.mutation = true});
                require(result->r<4>(12) == Word(letter > pivot), "Signed initial");
            }
    }
    suite.compare(*s, owner::initial_group, {.change = replace_at(nation + 0xe1, selection, 0)});
    d.set(4, invalid);
    suite.compare(*s, owner::initial_group, {.fault = true});
}
void labels() {
    auto s = input(label);
    guest::Cpu c(*s);
    c.set({{3, selection}, {4, cells}, {5, 20}});
    for (Word second : {0u, 1u, 0x100u, 0x80u})
        for (int pivot : {-128, -1, 0, 65, 127}) {
            c.set(6, second);
            c.put8(selection, pivot);
            const auto reply = [=](State& s, Word t, unsigned) {
                guest::Cpu c(s);
                const bool next = std::uint8_t(second);
                require(t == 0x10727890 && c.r(3) == cells && c.r(4) == pool + (next ? 0xc4 : 0xa9) &&
                            c.r(5) == Word(pivot + next),
                        "Group label");
                c.put32(cells, c.r(5));
                return cells;
            };
            suite.compare(*s, owner::initial_label, {.reply = reply, .mutation = true, .repeat_unobserved = true});
            if (!pivot) suite.compare(*s, owner::initial_label, {.reply = reply, .stop_at = 1});
        }
    auto changed = suite.compare(*s, owner::initial_label,
                                 {.reply = [](State& s, Word, unsigned) { return guest::Cpu(s).r(5); },
                                  .change = replace_at(selection, selection, 65u << 24)});
    require(changed->r<4>(12) == 'B', "Group label reloaded");
    c.set(3, invalid);
    suite.compare(*s, owner::initial_label, {.fault = true});
    for (Word size : {19u, UINT32_MAX})
        for (unsigned stop = 0; stop <= 4; ++stop) {
            c.set(5, size);
            auto out = suite.compare(
                *s, owner::initial_label,
                {.reply = [](State& s, Word t, unsigned) { return alert(s, t, 0x574); }, .stop_at = stop});
            if (!stop) require(out->r<4>(12) == running && !out->memory.read<1>(running), "Group alert running flag");
        }
}
} // namespace
void check_initials() {
    partition();
    boundary();
    labels();
}
} // namespace cm::checks::nations
