// MANAGER_MANAGER.CPP transfer block (manager_manager_transfer.hpp): the text of the people a club's owner has
// lined up, 0x1019c590. Its frame (0xfa0 bytes) holds, where the original keeps them: the count byte (+0x38)
// and the list (+0x7c) the owner's list routines fill, the three groups of person pointers (+0x48, +0x54,
// +0x60, three words each: more entries overrun into the next group, the pointer array and the list), the
// pointer array of the texts (+0x6c), three name buffers (+0x144, +0x20c, +0x2d4: 200 bytes) and three text
// buffers (+0x39c, +0x784, +0xb6c: 1000 bytes). The registers r14-r24 are the original's locals and are set
// where it assigns them, because the callees' prologues save them.
#include "manager_manager_transfer.hpp"
#include "manager_manager_transfer_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace transfer;

namespace {
namespace at {  // frame offsets
constexpr std::uint32_t count = 0x38, group_a = 0x48, group_b = 0x54, group_c = 0x60, pointers = 0x6c, list = 0x7c,
                        name_c = 0x144, name_b = 0x20c, name_a = 0x2d4, text_a = 0x39c, text_b = 0x784, text_c = 0xb6c;
}
namespace person {  // 0x70 bytes
constexpr std::uint32_t post = 0x14, outlook = 0x5c, status = 0x62, since_a = 0x4c, since_b = 0x50;
}
constexpr std::uint32_t formatter = 0x10727890, name_of = 0x100caeb0, name_size = 0xc8;

class Text {
public:
    Text(Cpu& c, guest::Frame& frame, std::uint32_t buffer, std::uint32_t club, std::uint32_t ids)
        : c(c), frame(frame), buffer(buffer), club(club), ids(ids), pool_str(c.toc(slots::pool)) {}

    std::int32_t run() {
        const auto object_cell = c.toc(cell::object), deal_cell = c.toc(cell::deal_cell),
                   clubs_cell = c.toc(cell::clubs), tactics_cell = c.toc(cell::tactics);
        guest::keep(c, {{29, buffer}, {25, deal_cell}, {14, tactics_cell}, {30, club}, {26, object_cell}, {31, ids},
                        {27, clubs_cell}, {22, 0}, {28, pool_str}, {21, 0}, {20, 0}, {15, 0}, {19, 0}, {18, 0}});
        if (!buffer || !club) return fail();
        const auto owner = c.u32(club + club::owner);
        if (!owner || !c.u32(owner + 0x1c)) return fail();
        if (i8(out(c, 0x100c7d00, 0x1019c604, {club})) != 0) return fail();
        const auto level = std::int32_t(i8(out(c, 0x100c9070, 0x1019c62c, {club, 0, 0})));
        c.set(16, c.r(3));
        const auto reputation = std::int32_t(c.i16(club + club::reputation));
        if (level < 0xf) set_seen(1);
        else if (reputation < 2000 && level > 0x1e) set_soft(1);
        else if (reputation < 0xcb2 && level > 0x2d) set_soft(1);
        const auto employer = out(c, 0x10103510, 0x1019c688, {c.u32(c.toc(cell::employer)), club});
        if (employer == 0) {
            set_tied(0);
        } else {
            const auto relation = std::int32_t(i8(out(c, 0x100f55b0, 0x1019c694, {employer})));
            if (relation == -1) {
                set_tied(1);
            } else if (relation < -1 && relation >= -2) {
                set_tied(1);
                if (soft == 0 && c.i16(club + club::reputation) < 0xdac && level > 0x28) set_soft(1);
            } else {
                set_soft(0);
            }
        }
        // The first list: the people who want to go (below the club's reputation) and may be signed.
        const auto list = frame.at(at::list), count_at = frame.at(at::count);
        out(c, 0x100db060, 0x1019c700, {owner, list, count_at});
        c.set(23, list);
        for (std::uint32_t index = 0;; ++index) {
            c.set({{17, index}, {24, 4 * index}});
            if (!(i8(index) < i8(c.u8(count_at)))) break;
            const auto p = c.u32(list + 4 * index);
            if (!p || !c.u32(p + person::post) || c.u8(p + person::status) != 0xb) continue;
            const auto home = home_club(p, 0x1019c740, true);
            if (!home || home != club) continue;
            if (!(c.i16(c.u32(p + person::post) + 0xa) < c.i16(club + club::reputation))) continue;
            if (i8(out(c, 0x103f43b0, 0x1019c798, {c.u32(tactics_cell), p, 0})) != 0) continue;
            if (i8(out(c, 0x100d3150, 0x1019c7ac, {p, home})) != 0) continue;
            if (out(c, 0x10082f90, 0x1019c7c4, {c.u32(object_cell), p, home}) == 0) continue;
            const auto again = out(c, 0x10082f90, 0x1019c7dc, {c.u32(object_cell), p, home});
            if (i8(c.u8(again + 0x54)) != 0) continue;
            add(at::group_a, count_a, p);
            c.set(20, ++count_a);
        }
        // The second list: the people near the club's reputation, in two groups.
        out(c, 0x100dafa0, 0x1019c82c, {owner, list, count_at});
        c.set(16, list);
        c.set(14, 0);
        for (std::uint32_t index = 0, walk = list;; ++index, walk += 4) {
            c.set({{14, index}, {16, walk}});
            if (!(i8(index) < i8(c.u8(count_at)))) break;
            const auto p = c.u32(walk);
            if (!p || !c.u32(p + person::post) || c.u8(p + person::status) != 0xb) continue;
            const auto home = home_club(p, 0x1019c868, false);
            const auto own_rating = std::int32_t(c.i16(club + club::reputation));
            if (home && home == club) {
                const auto outlook = std::int32_t(i8(c.u16(p + person::outlook)));
                if (outlook < 0x24 && std::int32_t(c.i16(c.u32(p + person::post) + 0xa)) > own_rating - 0x2ee) {
                    add(at::group_b, count_b, p);
                    c.set(21, ++count_b);
                    continue;
                }
            }
            const auto rating = std::int32_t(c.i16(c.u32(p + person::post) + 0xa));
            if (rating <= 0x1194) continue;
            if (rating <= own_rating - 0x2ee) continue;
            if (rating >= own_rating + 0x2ee) continue;
            if (std::int32_t(i8(c.u16(p + person::outlook))) >= 0x23) continue;
            add(at::group_c, count_c, p);
            c.set(22, ++count_c);
        }
        // The ids of the three groups, in the order c, b, a.
        const auto sc = std::int32_t(i8(count_c)), sb = std::int32_t(i8(count_b)), sa = std::int32_t(i8(count_a));
        if (ids) {
            // The original's copy loops, with the registers they leave: r3 the count so far, r4 the group's
            // count (less the multiples of 8 once past 8), r5 the group's pointer at its end, r6 the destination,
            // r7 the last person's pointer; the empty fourth group leaves r3 = frame+0x3c, r4 = the end, r6 = 0.
            std::uint32_t done = 0;
            const auto copy = [&](std::uint32_t base, std::int32_t n) {
                c.set({{6, ids + 4 * done}, {5, frame.at(base)}, {4, std::uint32_t(n)}, {3, done}});
                if (n <= 0) return;
                for (std::int32_t k = 0; k < n; ++k) {
                    const auto person_at = c.u32(frame.at(base) + 4 * std::uint32_t(k));
                    c.put32(ids + 4 * (done + std::uint32_t(k)), c.u32(person_at));
                    c.set(7, person_at);
                }
                done += std::uint32_t(n);
                c.set({{3, done}, {5, frame.at(base) + 4 * std::uint32_t(n)}, {6, ids + 4 * done},
                       {4, n < 8 ? std::uint32_t(n) : std::uint32_t(n) & 7}});
            };
            copy(at::group_c, sc);
            copy(at::group_b, sb);
            copy(at::group_a, sa);
            c.set({{4, ids + 4 * done}, {3, frame.at(0x3c)}, {6, 0}});
        }
        // The text of each group.
        group_c_text(sc);
        c.set(14, std::uint32_t(sb));
        group_b_text(sb);
        c.set(17, std::uint32_t(sa));
        group_a_text(sa);
        // The pointers of the three texts, and the whole.
        std::uint32_t parts = 0;
        const auto point = [&](std::uint32_t text) { c.put32(frame.at(at::pointers) + 4 * std::uint32_t(std::int32_t(i8(parts))), frame.at(text)); ++parts; };
        if (i8(count_c) != 0) point(at::text_c);
        if (i8(count_b) != 0) point(at::text_b);
        if (i8(count_a) != 0) point(at::text_a);
        c.set(5, parts);
        const auto word = [&](std::uint32_t n) { return c.u32(frame.at(at::pointers) + 4 * n); };
        const auto total = [&] { return std::int32_t(i8(std::uint32_t(sb + sa + sc))); };
        const auto say = [&](std::int32_t fmt, std::uint32_t back, unsigned n) {
            c.set({{3, buffer}, {4, pool_str + 0x10000 + std::uint32_t(fmt)}});
            if (n > 0) c.set(5, word(0));
            if (n > 1) c.set(6, word(1));
            if (n > 2) c.set(7, word(2));
            if (n > 3) c.set(8, word(3));
            c.call(formatter, back);
        };
        const auto done = [&] { return total(); };
        const auto empty = [&] { c.put8(buffer, 0); return 0; };
        const std::int32_t shown = i8(parts);
        if (tied && soft && i8(count_a) == 0) {
            if (shown == 4) say(0xb6b, 0x1019d114, 4);
            else if (shown == 3) { say(0xcc4, 0x1019d134, 3); say(0xdfe, 0x1019d14c, 2); }
            else if (shown == 2) say(0xdfe, 0x1019d14c, 2);
            else if (shown == 1) say(0xedd, 0x1019d164, 1);
            else say(0xfa0, 0x1019d178, 0);
            return done();
        }
        if (!tied && seen && i8(count_a) == 0) {
            if (shown == 4) say(0xff2, 0x1019d1e4, 4);
            else if (shown == 3) { say(0x112b, 0x1019d204, 3); say(0x1232, 0x1019d21c, 2); }
            else if (shown == 2) say(0x1232, 0x1019d21c, 2);
            else if (shown == 1) say(0x1307, 0x1019d234, 1);
            else say(0x1397, 0x1019d248, 0);
            return done();
        }
        if (shown == 4) say(0x13e8, 0x1019d29c, 4);
        else if (shown == 3) { say(0x14d7, 0x1019d2bc, 3); say(0x1594, 0x1019d2d4, 2); }
        else if (shown == 2) say(0x1594, 0x1019d2d4, 2);
        else if (shown == 1) say(0x161f, 0x1019d2ec, 1);
        else return empty();
        return done();
    }

private:
    Cpu& c;
    guest::Frame& frame;
    std::uint32_t buffer, club, ids, pool_str;
    std::uint32_t seen = 0, soft = 0, tied = 0;                // r15, r19, r18: 0 or 1
    std::uint32_t count_a = 0, count_b = 0, count_c = 0;       // r20, r21, r22

    std::int32_t fail() {
        c.put8(buffer, 0);
        return 0;
    }
    void set_seen(std::uint32_t v) { seen = v; c.set(15, v); }
    void set_soft(std::uint32_t v) { soft = v; c.set(19, v); }
    void set_tied(std::uint32_t v) { tied = v; c.set(18, v); }
    // The club of a person's deal (0x10082f20, which also leaves its result in the shared cell), or 0.
    // The first list keeps it in r16.
    std::uint32_t home_club(std::uint32_t person, std::uint32_t back, bool keep_in_r16) {
        const auto deal = out(c, 0x10082f20, back, {c.u32(c.toc(cell::object)), person});
        c.put32(c.toc(cell::deal_cell), deal);
        const auto home = deal ? c.u32(c.toc(cell::clubs)) + c.u32(deal + 4) * 0x248 : 0;
        if (keep_in_r16) c.set(16, home);
        return home;
    }
    void add(std::uint32_t base, std::uint32_t counter, std::uint32_t person) {
        c.put32(frame.at(base) + 4 * std::uint32_t(std::int32_t(i8(counter))), person);
    }
    std::uint32_t entry(std::uint32_t base, std::uint32_t k) const { return c.u32(frame.at(base) + 4 * k); }
    // A person's name into one of the name buffers.
    void name(std::uint32_t person, std::uint32_t buffer_at, std::uint32_t back) {
        out(c, name_of, back, {person, frame.at(buffer_at), name_size, 1});
    }
    // The formatter into a group's text buffer, over the names that were made (r5.. as the original sets them).
    void format(std::uint32_t text, std::int32_t fmt, std::uint32_t back, unsigned names) {
        c.set({{3, frame.at(text)}, {4, pool_str + 0x10000 + std::uint32_t(fmt)}, {5, frame.at(at::name_a)}});
        if (names > 1) c.set(6, frame.at(at::name_b));
        if (names > 2) c.set(7, frame.at(at::name_c));
        c.call(formatter, back);
    }
    void group_c_text(std::int32_t n) {
        if (n == 3) {
            name(entry(at::group_c, 0), at::name_a, 0x1019cc04);
            name(entry(at::group_c, 1), at::name_b, 0x1019cc18);
            name(entry(at::group_c, 2), at::name_c, 0x1019cc2c);
            format(at::text_c, -0x3d, 0x1019cc48, 3);
        } else if (n == 2) {
            name(entry(at::group_c, 0), at::name_a, 0x1019cc60);
            name(entry(at::group_c, 1), at::name_b, 0x1019cc74);
            format(at::text_c, 0x59, 0x1019cc8c, 2);
        } else if (n == 1) {
            name(entry(at::group_c, 0), at::name_a, 0x1019cca4);
            format(at::text_c, 0xc8, 0x1019ccb8, 1);
        } else {
            c.put8(frame.at(at::text_c), 0);
        }
    }
    void group_b_text(std::int32_t n) {
        if (n == 3) {
            name(entry(at::group_b, 0), at::name_a, 0x1019cd00);
            name(entry(at::group_b, 1), at::name_b, 0x1019cd14);
            name(entry(at::group_b, 2), at::name_c, 0x1019cd28);
            format(at::text_b, 0x115, 0x1019cd44, 3);
        } else if (n == 2) {
            name(entry(at::group_b, 0), at::name_a, 0x1019cd5c);
            name(entry(at::group_b, 1), at::name_b, 0x1019cd70);
            format(at::text_b, 0x1a3, 0x1019cd88, 2);
        } else if (n == 1) {
            const auto first = entry(at::group_b, 0);
            name(first, at::name_a, 0x1019cda0);
            const auto days = std::int32_t(out(c, 0x10718130, 0x1019cdb4, {c.toc(cell::today), c.u32(first + person::since_a), c.u32(first + person::since_b)}));
            if (days < 0x1e) format(at::text_b, 0x215, 0x1019cdd0, 1);
            else format(at::text_b, 0x260, 0x1019cde8, 1);
        } else {
            c.put8(frame.at(at::text_b), 0);
        }
    }
    void group_a_text(std::int32_t n) {
        const bool both = soft && tied;
        if (n == 3) {
            name(entry(at::group_a, 0), at::name_a, 0x1019ce30);
            name(entry(at::group_a, 1), at::name_b, 0x1019ce44);
            name(entry(at::group_a, 2), at::name_c, 0x1019ce58);
            if (both) format(at::text_a, 0x2a9, 0x1019ce84, 3);
            else if (soft) format(at::text_a, 0x3aa, 0x1019ceac, 3);
            else if (seen) format(at::text_a, 0x489, 0x1019ced4, 3);
            else format(at::text_a, 0x56d, 0x1019cef4, 3);
        } else if (n == 2) {
            name(entry(at::group_a, 0), at::name_a, 0x1019cf0c);
            name(entry(at::group_a, 1), at::name_b, 0x1019cf20);
            if (both) format(at::text_a, 0x5f9, 0x1019cf48, 2);
            else if (soft) format(at::text_a, 0x6e5, 0x1019cf6c, 2);
            else if (seen) format(at::text_a, 0x7af, 0x1019cf90, 2);
            else format(at::text_a, 0x88f, 0x1019cfac, 2);
        } else if (n == 1) {
            name(entry(at::group_a, 0), at::name_a, 0x1019cfc4);
            // Two tests in a row (the original has no "else" between them): the second always files its text.
            if (both) format(at::text_a, 0x906, 0x1019cfe8, 1);
            else if (soft) format(at::text_a, 0x9cf, 0x1019d008, 1);
            if (seen) format(at::text_a, 0xa6a, 0x1019d024, 1);
            else format(at::text_a, 0xb23, 0x1019d03c, 1);
        } else {
            c.put8(frame.at(at::text_a), 0);
        }
    }
};
}

std::int32_t people_text(Cpu& c, std::uint32_t buffer, std::uint32_t club, std::uint32_t ids) {
    guest::Frame frame(c, 0x1019c590, 0xfa0, {.first_gpr = 14});
    return Text(c, frame, buffer, club, ids).run();
}
}
