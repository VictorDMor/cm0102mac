// MANAGER_MANAGER.CPP setup block (manager_manager_setup.hpp): the start-of-game pass over the people and the
// clubs, 0x10194dc0.
//
// The clubs' ratings are drawn with the module's draw table and floating point, in the order and at the
// precision of the original (single-precision operations on values the registers hold as doubles).
#include "manager_manager_setup.hpp"
#include "guest_values.hpp"
#include "manager_manager_move.hpp"
#include "manager_manager_rematch.hpp"
#include "manager_manager_setup_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace setup;
namespace {
namespace person {  // the 0x70-byte records
constexpr std::uint32_t size = 0x70, post = 0x14, club = 0x20, job_club = 0x24, status = 0x60, previous = 0x62;
}
namespace club {  // the 0x248-byte records
constexpr std::uint32_t size = 0x248, id = 0, region = 0x2c, league = 0x30, manager = 0x90, reputation = 0x1ec;
}
namespace row {  // the club's 0x4c-byte row in the object's table
constexpr std::uint32_t kind = 0, flags = 2, bits = 3, count = 4, spare = 5, rating = 6, rating_b = 8, rating_c = 0xa,
                        rating_d = 0xc, counter = 0xe, tally_a = 0x10, tally_b = 0x12, tally_c = 0x14, tally_d = 0x16,
                        date_a = 0x18, date_b = 0x20, amount = 0x28, link = 0x2c, strength = 0x30, reserve = 0x38,
                        tag = 0x40, born = 0x44;
}
namespace pool {  // doubles (cell::pool)
constexpr std::uint32_t scale = 0, reserve = 8, ratio = 0x10, offset = 0x18, slope = 0x20, spread = 0x28, floor = 0x30,
                        magic = 0x38;
}
namespace single {  // singles (cell::floats)
constexpr std::uint32_t none = 0, zero = 4, empty = 8, floor = 0xc, gain = 0x10;
}

class Starter {
public:
    Starter(Cpu& c, std::uint32_t object, const guest::Frame& frame)
        : c(c), fpu(c), t(draw_table::cells(c)), object(object), frame(frame), pool_at(c.toc(cell::pool)),
          floats_at(c.toc(cell::floats)) {}

    void run() {
        c.put8(frame.at(0x38), 0);
        people();
        const auto count_cell = c.toc(cell::club_count);
        std::uint32_t club_at = c.u32(c.toc(cell::clubs)), offset = 0;
        for (std::int32_t index = 0; index < c.i32(count_cell); ++index, offset += object::row_size, club_at += club::size)
            one_club(club_at, offset);
    }

private:
    Cpu& c;
    guest::Fpu fpu;
    draw_table::Table t;
    std::uint32_t object;
    const guest::Frame& frame;
    std::uint32_t pool_at, floats_at;

    static std::int8_t i8(std::uint32_t v) { return std::int8_t(v); }
    std::uint32_t row(std::uint32_t offset, std::uint32_t at) const { return c.u32(object + object::rows) + offset + at; }
    // The module's draw: the cursor steps (and the table is redrawn past its end), then the halfword it points at
    // plus the base. `back` is the address after the original's redraw call at this site.
    std::int32_t next(std::uint32_t back) {
        const auto cursor = c.u32(t.cursor_cell) + 2;
        c.put32(t.cursor_cell, cursor);
        if (cursor > c.u32(t.last_cell)) {
            c.put32(t.cursor_cell, t.first);
            c.call(draw_table::redraw, back);
            c.put32(t.base_cell, c.r(3) & 0xffff);
        }
        return std::int32_t(c.u16(c.u32(t.cursor_cell)) + c.u32(t.base_cell));
    }
    // An integer as the original converts it: the exponent word with the integer's sign-flipped bits, less the pool's
    // magic double (exact), as a double or rounded to single (fsubs).
    double bits_of(std::int32_t x) const {
        return std::bit_cast<double>((std::uint64_t(0x43300000) << 32) | (std::uint32_t(x) ^ 0x80000000u));
    }
    double convert(std::int32_t x) { return fpu.fsub(bits_of(x), c.f64(pool_at + pool::magic)); }
    double convert_single(std::int32_t x) { return fpu.fsubs(bits_of(x), c.f64(pool_at + pool::magic)); }
    double single_at(std::uint32_t at) const { return c.f32(floats_at + at); }
    double pool_double(std::uint32_t at) const { return c.f64(pool_at + at); }

    // ---- the people: managers to their clubs, statuses made consistent ----
    void people() {
        const auto count_cell = c.toc(cell::people_count);
        std::uint32_t at = c.u32(c.toc(cell::people));
        for (std::int32_t index = 0; index < c.i32(count_cell); ++index, at += person::size) {
            const auto club = c.u32(at + person::club);
            if (club == 0) continue;
            const auto status = i8(c.u8(at + person::status));
            if (status == 0xb) continue;
            if (status == 5 || status == 0xc) {  // 0xb < status < 0xd or 5
                c.put32(club + club::manager, at);
                continue;
            }
            if (status == 0xf || status == 0xd) {
                if (c.u32(at + person::post) != 0) {
                    c.put8(at + person::status, 0xb);
                } else {
                    c.put8(at + person::status, 8);
                    c.put32(at + person::club, 0);
                }
            } else {
                c.put32(at + person::club, 0);
            }
            if (c.u32(at + person::job_club) == 0 && i8(c.u8(at + person::previous)) == 0)
                c.put8(at + person::previous, c.u8(at + person::status));
            if (c.u8(at + person::status) != 0xb) c.put8(at + person::status, 0);
        }
    }

    // ---- one club ----
    void one_club(std::uint32_t club_at, std::uint32_t offset) {
        if (i8(out(c, 0x100c7d00, 0x10194f00, {club_at})) != 0) {
            const auto region = c.u32(club_at + club::region);
            if (region == 0 || c.u32(region + 0x74) == 0) return;
        }
        if (i8(out(c, 0x100ce250, 0x10194f28, {club_at})) != 0) {
            if (const auto region = c.u32(club_at + club::region)) {
                const auto cap = std::int32_t(std::uint32_t(std::int32_t(c.i16(region + 0xac))) * 200u);
                if (c.i16(club_at + club::reputation) > cap) c.put16(club_at + club::reputation, std::uint32_t(cap));
            }
            for (const std::uint32_t at : {0x90u, 0x80u, 0x94u, 0x84u, 0x88u, 0x8cu}) c.put32(club_at + at, 0);
            for (std::uint32_t at = 0x160; at <= 0x198; at += 4) c.put32(club_at + at, 0);
        }
        // The row's start: the date it was born, today's date at +0x18, no counter or link, the strength from the
        // reputation squared.
        const auto born = frame.at(0x44);
        out(c, 0x107156f0, 0x10194fc4, {born, 0x17, 6, 0x7b3, 0xffffffff});
        c.put16(row(offset, row::born + 2), c.u16(born + 2));
        c.put16(row(offset, row::born), c.u16(born));
        c.put8(row(offset, row::born + 4), c.u8(born + 4));
        c.put16(row(offset, row::counter), 0);
        c.put32(row(offset, row::link), 0);
        const auto today = c.toc(cell::today);
        c.put16(row(offset, row::date_a + 2), c.u16(today + 2));
        c.put16(row(offset, row::date_a), c.u16(today));
        c.put8(row(offset, row::date_a + 4), c.u8(today + 4));
        c.put8(row(offset, row::kind), 0);
        const auto reputation = std::int32_t(c.i16(club_at + club::reputation));
        const auto square = std::int32_t(std::uint32_t(reputation) * std::uint32_t(reputation));
        const auto strength = fpu.fmul(pool_double(pool::scale), fpu.fsub(bits_of(square), c.f64(pool_at + pool::magic)));
        c.put64(row(offset, row::strength), std::bit_cast<std::uint64_t>(strength));
        c.put64(row(offset, row::reserve), c.u64(pool_at + pool::reserve));
        if (out(c, 0x100c96e0, 0x10195080, {club_at}) != 0) {
            pending_question(club_at, offset);
        } else {
            plain_club(club_at, offset);
        }
    }

    // A club with a pending question (0x100c96e0): its ratings are drawn around its reputation.
    void pending_question(std::uint32_t club_at, std::uint32_t offset) {
        const auto asked = frame.at(0x3c);
        out(c, 0x107156f0, 0x101950a0, {asked, 0x17, 7, 0x7b3, 0xffffffff});
        const auto id_row = c.u32(object + object::rows) + c.u32(club_at + club::id) * object::row_size + row::date_b;
        c.put16(id_row + 2, c.u16(asked + 2));
        c.put16(id_row, c.u16(asked));
        c.put8(id_row + 4, c.u8(asked + 4));
        // f31: the question's base value, as a single.
        double f31;
        const auto question = out(c, 0x100c96e0, 0x101950d4, {club_at});
        if (c.u32(question + 0x1c) == 0 && i8(out(c, 0x1014c2e0, 0x101950f8, {club_at, 0, 1, 0, 0})) == 0) {
            f31 = convert_single(c.i16(club_at + club::reputation));
        } else if (i8(out(c, 0x1014c2e0, 0x1019513c, {club_at, 0, 1, 0, 0})) == 0) {
            const auto first = out(c, 0x100c96e0, 0x101951a4, {club_at});
            f31 = convert_single(c.i16(c.u32(first + 0x1c) + 0x2a));
            const auto second = out(c, 0x100c96e0, 0x101951d0, {club_at});
            const auto record = c.u32(second + 0x1c);
            const auto reputation = c.i16(club_at + club::reputation);
            const auto limit = fpu.fmul(pool_double(pool::ratio), convert(reputation));
            const auto current = convert(c.i16(record + 0x2a));
            if (current < limit) {
                const auto n = std::int32_t(fpu.fctiwz(0, limit));
                const auto third = out(c, 0x100c96e0, 0x10195230, {club_at});
                c.put16(c.u32(third + 0x1c) + 0x2a, std::uint32_t(n));
            }
        } else if (c.u32(club_at + club::manager) == 0) {
            f31 = single_at(single::none);
        } else if (c.u32(out(c, 0x100c96e0, 0x10195158, {club_at}) + 0x1c) == 0) {
            f31 = single_at(single::none);
        } else {
            const auto fourth = out(c, 0x100c96e0, 0x1019516c, {club_at});
            f31 = convert_single(c.i16(c.u32(fourth + 0x1c) + 0x2a));
        }
        // The base is made from the reputation: a single from a floor, or drawn.
        if (single_at(single::zero) == f31) {
            const auto reputation = c.i16(club_at + club::reputation);
            f31 = reputation == 0 ? single_at(single::empty)
                                  : fpu.frsp(fpu.fmul(pool_double(pool::ratio), convert(reputation)));
        } else if (f31 < single_at(single::floor)) {
            f31 = convert_single(remainder(next(0x101952b0), 1000) + 500);
        }
        auto divisor = fpu.frsp(fpu.multiply_add(0x10195334, convert(c.i16(club_at + club::reputation)),
                                                 pool_double(pool::slope), pool_double(pool::offset)));
        if (pool_double(pool::reserve) == divisor) {
            divisor = fpu.frsp(fpu.fmul(pool_double(pool::spread), f31));
        } else if (divisor < pool_double(pool::floor)) {
            divisor = convert_single(remainder(next(0x10195380), 750) + 250);
        }
        f31 = fpu.fmuls(single_at(single::gain), fpu.fdivs(f31, divisor));
        // Four ratings: base + (a draw modulo `spread`) - (a draw modulo 500), cut to a floor and a ceiling by a
        // further draw or the ceiling itself. Their two draws and the clamp's draw are at these call sites.
        struct Rating {
            std::uint32_t at, spread;
            std::uint32_t first_draw, second_draw, floor_draw;
            std::int32_t floor, ceiling, floor_modulus, floor_add;
            bool high_draw;  // the first rating's ceiling is a draw; the others' a constant
            std::uint32_t high_draw_back;
        };
        const Rating ratings[4] = {{row::rating, 500, 0x10195404, 0x10195458, 0x10195510, 0x1676, 0x251c, 750, 0x1676, true, 0x10195584},
                                   {row::rating_b, 500, 0x101955ec, 0x10195640, 0x101956f8, 0x1676, 0x2710, 500, 0x1676, false, 0},
                                   {row::rating_c, 1750, 0x10195774, 0x101957c8, 0x10195880, 0x157c, 0x2710, 250, 0x157c, false, 0},
                                   {row::rating_d, 2500, 0x101958fc, 0x10195950, 0x10195a08, 0x157c, 0x2710, 250, 0x157c, false, 0}};
        for (const auto& r : ratings) {
            const auto first = remainder(next(r.first_draw), std::int32_t(r.spread));
            const auto second = remainder(next(r.second_draw), 500);
            const auto sum = fpu.fadds(f31, convert_single(first));
            const auto value = std::int32_t(fpu.fctiwz(0, fpu.fsubs(sum, convert_single(second))));
            c.put16(row(offset, r.at), std::uint32_t(value));
            const auto stored = std::int32_t(c.i16(row(offset, r.at)));
            if (stored < r.floor) {
                c.put16(row(offset, r.at), std::uint32_t(remainder(next(r.floor_draw), r.floor_modulus) + r.floor_add));
            } else if (stored > r.ceiling) {
                if (r.high_draw) c.put16(row(offset, r.at), std::uint32_t(10000 - remainder(next(r.high_draw_back), 500)));
                else c.put16(row(offset, r.at), 0x2710);
            }
        }
        for (const std::uint32_t at : {row::tally_a, row::tally_b, row::tally_c, row::tally_d}) c.put16(row(offset, at), 0);
        clear_flags(offset);
        c.put32(row(offset, row::amount), 0);
        c.put8(row(offset, row::spare), 0);
        c.put8(row(offset, row::bits), c.u8(row(offset, row::bits)) & 0x7f);
        c.put8(row(offset, row::tag), 0);
        guest::enter(c, 0x10195b98, {object, club_at, 1});
        retire_post(c, object, club_at, 1);
    }

    // The flags and counters of a row that start clear (row byte 2 whole, the count, bits 3..6 of byte 3).
    void clear_flags(std::uint32_t offset) {
        c.put8(row(offset, row::flags), 0);
        c.put8(row(offset, row::count), 0);
        c.put8(row(offset, row::bits), c.u8(row(offset, row::bits)) & 0x87);
    }

    // A club with nothing pending: the ratings 5000, a counter of 0x10, and, for a club with a manager or one the
    // rules ask a search for, the move block and the rematch search.
    void plain_club(std::uint32_t club_at, std::uint32_t offset) {
        const auto answer = frame.at(0x38);
        if (out(c, 0x100ce320, 0x10195bac, {club_at, answer, 1}) != 0 && i8(c.u8(answer)) != 0) return;
        for (const std::uint32_t at : {row::rating, row::rating_b, row::rating_c, row::rating_d}) c.put16(row(offset, at), 5000);
        c.put16(row(offset, row::counter), 0x10);
        for (const std::uint32_t at : {row::tally_a, row::tally_b, row::tally_c, row::tally_d}) c.put16(row(offset, at), 0);
        clear_flags(offset);
        c.put32(row(offset, row::amount), 0);
        c.put8(row(offset, row::spare), 0);
        c.put8(row(offset, row::bits), c.u8(row(offset, row::bits)) & 0x7f);
        c.put8(row(offset, row::tag), 0);
        if (i8(out(c, 0x100d3c40, 0x10195d30, {club_at})) != 0) return search(club_at, 0x10195d48, 0x10195d58);
        if (i8(out(c, 0x100c7d00, 0x10195d64, {club_at})) != 0) return;
        const auto leagues = c.u32(c.toc(cell::leagues));
        if (leagues == 0) return;
        const auto league = c.u32(club_at + club::league), region = c.u32(club_at + club::region);
        if (league == 0 || region == 0) return;
        if (c.u32(leagues + c.u32(league) * 4) == 0) return;
        const auto bits = i8(c.u8(region + 0x120));
        if ((bits & 2) != 0 || (bits & 1) != 0) search(club_at, 0x10195dcc, 0x10195ddc);
    }
    void search(std::uint32_t club_at, std::uint32_t back_move, std::uint32_t back_search) {
        guest::enter(c, back_move, {object, club_at, 1});
        retire_post(c, object, club_at, 1);
        guest::enter(c, back_search, {object, club_at, 0});
        plan_vacancy(c, object, club_at, 0);
    }
};
}

void start_club_rows(Cpu& c, std::uint32_t object) {
    guest::Frame frame(c, 0x10194dc0, 0xd0, {.first_gpr = 13, .gpr_offset = -0x5c, .first_fpr = 31});
    Starter(c, object, frame).run();
}
}
