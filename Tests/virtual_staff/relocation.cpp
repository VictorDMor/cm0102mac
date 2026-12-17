#include "fixture.hpp"
#include "compat/virtual_staff/relocation.hpp"

namespace cm::checks::virtuals {
namespace {
constexpr Word root = 0x10432000, notify = 0x103afb90, date = 0x10082c10;
constexpr Word squad = club + 0x98, person = fixture + 0x1100, record = fixture + 0x1300;
constexpr Word dest = fixture + 0x800, attributes = fixture + 0xb00;
constexpr Word team_count = cells, staff_base = cells + 4, players_base = cells + 8, tactics = cells + 12;
constexpr Word start = 12, offset = 18, stride = 112, width = 72;

void fill(guest::Cpu c, Word slot, Word profile, Word ratings, Word id) {
    c.put32(slot, profile);
    for (Word i = 0; i < stride; ++i) c.put8(profile + i, 0x24 + i * 3);
    for (Word i = 0; i < width; ++i) c.put8(ratings + i, 0xc9 - i * 2);
    c.put32(profile + 0x14, ratings);
    c.put32(profile, id);
    c.put32(ratings, id + 0xabc020);
}
auto records() {
    auto s = input(root);
    guest::Cpu c(*s);
    c.set({{3, fixture + 0x1d00}, {4, club}, {5, start}, {6, offset}});
    c.put32(toc - 0x7b38, players_base);
    c.put32(toc - 0x7be0, staff_base);
    c.put32(toc - 0x7be4, team_count);
    c.put32(toc - 0x7a6c, tactics);
    c.put32(players_base, attributes - offset * width);
    c.put32(staff_base, dest - start * stride);
    c.put32(team_count, 10);
    c.put32(tactics, 0xabcd1254);
    for (Word n = 0; n < 3; ++n) {
        for (Word i = 0; i < stride; ++i) c.put8(dest + n * stride + i, 0x83);
        for (Word i = 0; i < width; ++i) c.put8(attributes + n * width + i, 0x93);
    }
    return s;
}
Word transfer(State& s, Word entry, unsigned n) {
    guest::Cpu c(s);
    auto index = (n - 1) % 7;
    if (index < 2) {
        require(entry == notify && c.r(4) == club && c.r(6) == 1 - index && c.r(7) == 1, "Wrong tactical side");
        return 0xb7;
    }
    require(entry == date && c.r(3) == c.sp() + 0x38 + 8 * (index - 2), "Missing date result buffer");
    for (unsigned i : {2, 3, 0, 1, 4}) {
        const auto v = c.u8(c.r(5) + i);
        c.put8(c.r(4) + i, v);
    }
    for (unsigned i = 0; i < 5; ++i) c.put8(c.r(3) + i, c.u8(c.r(4) + i));
    return c.r(3);
}

void verify_record(guest::Cpu c, Word n, Word place, Word from, Word src) {
    const auto p = dest + stride * n, a = attributes + width * n;
    require(c.u32(place) == p && c.u32(p) == start + n && c.u32(p + 0x14) == a && c.u32(a) == offset + n,
            "Migrated IDs");
    for (Word i = 4; i < stride; ++i) {
        if (i >= 0x14 && i < 0x18) continue;
        const bool padding = (i >= 0x34 && i < 0x5c && (i - 0x34) % 8 >= 5) || i >= 110;
        require(c.u8(p + i) == (padding ? 0x83 : c.u8(from + i)), "Staff field or padding");
    }
    for (Word i = 4; i < width; ++i) require(c.u8(a + i) == (i >= 70 ? 0x93 : c.u8(src + i)), "Attributes or padding");
}
} // namespace
void check_relocation() {
    // The forward stores can affect following source fields only in
    // one direction. Test both, self assignment and disjoint edges.
    for (int distance : {-70, -69, -4, -2, -1, 0, 1, 2, 4, 69, 70}) {
        auto s = records();
        guest::Cpu c(*s);
        fill(c, squad, person, record, 37);
        c.put32(players_base, record + distance - offset * width);
        suite.compare(*s, owner::relocate, {.reply = transfer, .repeat_unobserved = true});
    }
    for (bool input_side : {true, false})
        for (Word available : {3u, 5u, 13u, 37u, 38u, 69u, 70u}) {
            auto s = records();
            guest::Cpu c(*s);
            fill(c, squad, person, record, 37);
            const Word edge = fixture + 0x3000 - available;
            if (input_side)
                c.put32(person + 0x14, edge);
            else
                c.put32(players_base, edge - offset * width);
            suite.compare(*s, owner::relocate, {.reply = transfer, .fault = available < 70, .repeat_unobserved = true});
        }
    for (Word id : {0x80000000u, 9u, 10u, 11u, 12u, 36u, 37u, 38u, 0x7fffffffu}) {
        auto s = records();
        guest::Cpu c(*s);
        fill(c, squad, person, record, id);
        fill(c, squad + 196, person + stride, record + width, 48);
        auto result =
            suite.compare(*s, owner::relocate, {.reply = transfer, .mutation = true, .repeat_unobserved = true});
        guest::Cpu r(*result);
        if (id >= 10 && id < 37) {
            require(r.u32(squad + 196) == person + stride && r.u32(dest) == 0x83838383, "Early stop");
        } else {
            const bool moved = (id >= 37 && id < 0x80000000u);
            if (moved) verify_record(r, 0, squad, person, record);
            verify_record(r, moved, squad + 196, person + stride, record + width);
        }
    }
    auto s = records();
    guest::Cpu c(*s);
    fill(c, squad, person, record, 37);
    fill(c, squad + 4, person + stride, record + width, 37);
    auto r = suite.compare(*s, owner::relocate, {.reply = transfer, .mutation = true});
    require(guest::Cpu(*r).u32(squad + 4) == person + stride, "Limit follows the destination cursor");
    for (unsigned i = 1; i <= 7; ++i) suite.compare(*s, owner::relocate, {.reply = transfer, .stop_at = i});
    suite.compare(*s, owner::relocate, {.reply = transfer, .change = [](State& st, Effects& e, Word at, unsigned) {
                                            if (!e.mutated && at == person + 8) {
                                                e.mutated = true;
                                                guest::Cpu(st).put32(person + 0x14, record + width);
                                            }
                                        }});
    suite.compare(*s, owner::relocate, {.reply = transfer, .on_write = [](State& st, Effects& e, Word at, unsigned) {
                                            if (!e.mutated && at == attributes + 0x25) {
                                                e.mutated = true;
                                                guest::Cpu(st).put32(players_base, attributes + width - offset * width);
                                            }
                                        }});
    for (Word at : {squad, person + 0x14, staff_base, players_base, toc - 0x7be4}) {
        auto copy = clone(*s);
        guest::Cpu(*copy).put32(at, invalid);
        suite.compare(*copy, owner::relocate, {.reply = transfer, .fault = true, .repeat_unobserved = true});
    }
    // The second tactics notification can choose a new source, including
    // the destination itself. Production always reloads the squad pointer.
    const auto replace = [](State& st, Word target, unsigned n) {
        const auto answer = transfer(st, target, n);
        if (n == 2) guest::Cpu(st).put32(squad, person + stride);
        return answer;
    };
    suite.compare(*s, owner::relocate, {.reply = replace, .mutation = true});
    c.put32(staff_base, person - start * stride);
    c.put32(players_base, record - offset * width);
    suite.compare(*s, owner::relocate, {.reply = transfer, .mutation = true});
    c.put32(players_base, record + 2 - offset * width);
    suite.compare(*s, owner::relocate, {.reply = transfer, .mutation = true});
    suite.report(root, 275, {notify, date});
}
} // namespace cm::checks::virtuals
