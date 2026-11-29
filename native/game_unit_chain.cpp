// GAME.CPP block `chain`: 0x1013b040, the chain step of a competition: each club's funds (+8 of its row) are moved by what the club's standing row in the competition's
// statistics says, scaled by a factor that depends on the competition's kind (a double), with up to nine pooled draws, then limited by the competition's tier and held
// between the club's floor (+0xc) and ceiling (+0x10). The paths, by the row's second figure (+0x76), the competition's limit bytes and the virtual calls: the first and
// the second glue test (the club's own division: figure 1, or below 3), the competition the +0x1c id names (a tier gap upward), the second figure's limit (+0xc1), the
// competition the +0x20 id names (a tier gap downward, and a sample modulo 0x2ee when that one ends the chain) and the last, plain path.
//
// Like the other blocks it keeps the original's frame (stmw r17, f31) and the non-volatile registers it holds at each call (Kept; tools/call_registers.py), because its
// callees save them: r17, r18 and r21 carry the draws' limits and results as the original assigns them (the limit's and result's registers differ per site), r23 and r24 are
// the competitions the +0x1c and +0x20 ids name, r26 the statistics rows, r27 the row index, r31 the club row, f31 the factor.
//
// The callees: COMP_STATS' 0x10459db0 (the rows, generated), the competition's virtual +0xa0 and +0xa4 through the pointer glue 0x10781320 (r12 the descriptor in the
// vtable, r2 reloaded from sp+0x14; generated, the checks answer it), the refill 0x1077b770 (ten sites) and the draw's second level 0x10119e90 (nine, called directly), and
// the heap's free 0x10775170 (an owner the original's page calls in place: the cases run it for real). Leftover registers: the glue reads r3-r10 (call_arguments.py prints ff:
// the arity of an indirect call is not known), so r4 and r5 are set where the original sets them (the row's club index and the club table's base, before the first glue of
// each row) and r6-r10 are left as the callee before left them; a large-arm draw leaves r4-r8 as the original's inline first level does (draw_word's `leave_registers`, since
// the second level's small arm leaves them as they come in). The caller 0x1013afc0 hands r4-r10 on (the daily schedule reads them after it), so every
// inline write to r5 that no call replaces is mirrored too (the reputation word, a sample's sum, the funds before the draw's addition, the funds times 4); the cases never show
// a difference without these (the heap's free writes r5 before it returns), they are kept because the free's paths the cases do not take may leave it. The stack contract (tools/stack_contract.py module GAME.CPP) lists no reader of the bytes this
// routine leaves; the count the rows call stores at sp+0x38 is read back from there.
//
// The draws are inlined at the original's sites (game_unit_pool.hpp). Every limit here is a word (a double's truncation), so each can take the large arm. Two copies of the
// block that spreads the row's money look alike but are not: the first (0x1013bfe0) multiplies by the factor as well, the second (0x1013c9e4) does not.
#include "aot_runtime.hpp"
#include "game_unit_detail.hpp"
#include "game_unit_pool.hpp"
#include <bit>

namespace cm::aot::game_unit {
namespace {
// A competition's statistics row (0x7c bytes, COMP_STATS.CPP): the club's index, the rank-like bytes this routine reads and the money it carries.
namespace rows {
inline constexpr std::uint32_t size = 0x7c, club = 0x00, money = 0x08, flag = 0x05, first_figure = 0x75, second_figure = 0x76;
}
// The club row's fields this routine moves.
namespace club_funds {
inline constexpr std::uint32_t funds = 0x08, floor = 0x0c, ceiling = 0x10, reputation = 0x1ec, rich = 0x23e /* signed byte, nonzero for a club with extra income */;
}
// The competition object's fields.
namespace object_fields {
inline constexpr std::uint32_t record = 0x04, stats = 0x08, first_link = 0x1c, next = 0x20, club_count = 0x3e, limit_a = 0xc0, limit_b = 0xc1, margin = 0xc3,
                               tier = 0x18 /* signed halfword of the record */;
}
namespace callee_entry {
inline constexpr std::uint32_t rows_of = 0x10459db0, glue = 0x10781320, release = 0x10775170;
}
}

void run_chain_step(Cpu& c, std::uint32_t object) {
    Kept k(c);
    Frame frame(c, 0x1013b040, 0xb0, {.first_gpr = 17, .gpr_offset = -0x4c, .first_fpr = 31});
    Fpu fp(c);
    k[30] = object;
    k[29] = c.toc(toc::constants);
    k[19] = c.toc(toc::clubs);
    k[25] = c.toc(toc::rng_salt);
    k[22] = c.toc(toc::rng_start);
    k[20] = c.toc(toc::rng_end);
    k[28] = c.toc(toc::rng_cursor);
    const Pool pool{k[25], k[22], k[20], k[28]};
    // The competitions the two link ids name (no bounds test; -1: none).
    const auto linked = [&](std::uint32_t id) {
        return id == 0xffffffffu ? 0u : c.u32(cell(c, toc::competitions) + id * 4);
    };
    k[23] = linked(c.u32(object + object_fields::first_link));
    k[24] = linked(c.u32(object + object_fields::next));

    // The factor: from the competition record's kind word against the unit's kind words (four ids, then five, then one), or the default.
    const auto constant = [&](std::uint32_t offset) { return c.f64(k[29] + offset); };
    double factor;
    const auto record = c.u32(object + object_fields::record);
    if (record == 0 || c.u32(record + 8) == 0) {
        factor = constant(0x18);
    } else {
        const auto kind = [&] { return c.i32(c.u32(c.u32(object + object_fields::record) + 8) + 0x68); };
        const auto is = [&](std::int32_t slot) { return kind() == std::int32_t(cell(c, slot)); };
        if (is(-0x757c) || is(-0x7574) || is(-0x7578) || is(-0x7650)) factor = constant(0x110);
        else if (is(-0x750c) || is(-0x7594) || is(-0x7504) || is(-0x7514) || is(-0x7a20)) factor = constant(0x78);
        else if (is(-0x7a1c)) factor = constant(0xe8);
        else factor = constant(0x18);
    }
    c.set_f(31, factor);

    // The statistics rows of the competition (`10459db0(stats, 1, &count, 1000)`; the count lands at sp+0x38).
    k.sync();
    k[26] = invoke(c, callee_entry::rows_of, 0x1013b228, {c.u32(object + object_fields::stats), 1, frame.at(0x38), 1000});
    if (k[26] == 0) return;

    // double(value) as the original converts a word (the high word 0x43300000 over the sign-flipped value, less the bias); the product with the factor truncated.
    const auto to_double = [&](std::uint32_t value) {
        return fp.fsub(std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | (value ^ 0x80000000u)), constant(8));
    };
    const auto truncate = [&](double value) { return std::uint32_t(fp.fctiwz(0, value)); };
    // factor * double(value), truncated.
    const auto scaled = [&](std::uint32_t value) { return truncate(fp.fmul(factor, to_double(value))); };
    // factor * ((table double * double(reputation)) * double(gap)), truncated.
    const auto scaled_reputation = [&](std::uint32_t offset, std::uint32_t reputation, std::uint32_t gap) {
        const auto converted = to_double(reputation);
        const auto weighted = fp.fmul(constant(offset), converted);
        const auto gap_double = to_double(gap);
        return truncate(fp.fmul(factor, fp.fmul(weighted, gap_double)));
    };
    // `mullw` / `mulli`: the product wraps in a word.
    const auto mul = [](std::int32_t a, std::int32_t b) { return std::uint32_t(a) * std::uint32_t(b); };
    const auto tier_of = [&](std::uint32_t competition) {
        return std::int32_t(sext16(c.u16(c.u32(competition + object_fields::record) + object_fields::tier)));
    };
    // `bl 0x10781320` with r12 the descriptor in the object's vtable at `slot`: the glue saves the caller's TOC at sp+0x14 and the caller reloads it. The result is a signed byte.
    const auto glue = [&](std::uint32_t slot, std::uint32_t back) {
        k.sync();
        c.set(3, object);
        c.set(12, c.u32(c.u32(object) + slot));
        c.call(callee_entry::glue, back);
        c.set(2, c.u32(c.sp() + 0x14));
        return std::int8_t(c.r(3));
    };
    // The draw below the limit in register `limit_reg`, its result in `result_reg` (0 without drawing for a limit of 0); r17/r18/r21 as the site holds them.
    const auto draw = [&](unsigned limit_reg, unsigned result_reg, std::uint32_t refill_back, std::uint32_t call_back) {
        const auto limit = std::int32_t(k[limit_reg]);
        k[result_reg] = limit == 0 ? 0 : std::uint32_t(draw_word(c, k, pool, limit, result_reg, k[29], refill_back, call_back, true));
    };

    for (k[27] = 0; std::int32_t(k[27]) < c.i32(frame.at(0x38)); ++k[27]) {
        const auto row = k[26] + k[27] * rows::size;
        const auto club_index = c.u32(row + rows::club);
        c.set(4, club_index);
        c.set(5, c.u32(k[19]));
        k[31] = c.u32(k[19]) + club_index * 0x248;
        const auto club = k[31];
        const auto first_figure = [&] { return std::int32_t(c.u8(row + rows::first_figure)); };
        const auto second_figure = [&] { return std::int32_t(c.u8(row + rows::second_figure)); };
        const auto funds = [&] { return c.u32(club + club_funds::funds); };
        const auto set_funds = [&](std::uint32_t value) { c.put32(club + club_funds::funds, value); };
        const auto rich = [&] { return std::int8_t(c.u8(club + club_funds::rich)) != 0; };
        const auto tier = [&] { return tier_of(object); };
        const auto raise_ceiling_to_funds = [&] {
            if (std::int32_t(funds()) > c.i32(club + club_funds::ceiling)) c.put32(club + club_funds::ceiling, funds());
        };
        const auto lower_floor_to_funds = [&] {
            if (std::int32_t(funds()) < c.i32(club + club_funds::floor)) c.put32(club + club_funds::floor, funds());
        };
        // The row's second figure and the first, as a halfword: first + extra - second (the sign-extended halfword of the sum).
        const auto gap = [&](std::int32_t extra) { return std::uint32_t(sext16(std::uint32_t(first_figure() + extra - second_figure()))); };
        // The money the row carries over, spread by its flag: funds * 4 plus the row's money over the flag, times the table's 0x90 double, and (in the first copy of
        // the block, 0x1013bfe0, after the paths on the second figure's limit) the factor as well; the second copy (0x1013c9e4) has no factor.
        const auto share_block = [&](bool with_factor) {
            if (c.u8(row + rows::flag) == 0) return;
            c.set(5, funds() << 2);
            const auto share = divide(c.i32(row + rows::money), std::int32_t(c.u8(row + rows::flag)));
            const auto converted = to_double((funds() << 2) + std::uint32_t(share));
            const auto weighted = fp.fmul(constant(0x90), converted);
            set_funds(truncate(with_factor ? fp.fmul(factor, weighted) : weighted));
        };
        // The funds' first limits, by the tier at which the original's blocks differ.
        const auto weak_tier_limits = [&](std::int32_t t) {
            const auto capped = scaled(std::uint32_t(t * 250));
            if (std::int32_t(funds()) >= std::int32_t(capped)) return;
            set_funds(scaled(std::uint32_t(t * 250)));
            raise_ceiling_to_funds();
        };
        const auto strong_tier_limits = [&](std::int32_t t, std::uint32_t fma_site) {
            const auto base = scaled(std::uint32_t((t - 4) * 0x2ee));
            if (std::int32_t(funds()) >= std::int32_t(base + 0x3e8)) return;
            const auto converted = to_double(std::uint32_t((t - 4) * 0x2ee));
            set_funds(truncate(fp.multiply_add(fma_site, factor, converted, constant(0x270))));
            raise_ceiling_to_funds();
        };
        // The competition's own limit on the funds: tier * the step, then the floor.
        const auto cap_by_tier = [&](std::int32_t t, std::int32_t step) {
            if (std::int32_t(funds()) <= t * step) return;
            set_funds(std::uint32_t(t * step));
            lower_floor_to_funds();
        };
        // The same through the factor (the next competition's tier).
        const auto cap_by_scaled_tier = [&](std::int32_t t, std::int32_t step) {
            const auto capped = scaled(std::uint32_t(t * step));
            if (std::int32_t(funds()) <= std::int32_t(capped)) return;
            set_funds(scaled(std::uint32_t(t * step)));
            lower_floor_to_funds();
        };

        const auto body = [&] {
            if (c.u8(row + rows::second_figure) == 1 && glue(0xa0, 0x1013b270) == 0) {
                k[21] = gap(1) & 0x80000000u ? 0 : gap(1);
                set_funds(funds() + scaled(mul(tier() + sext16(k[21]), rich() ? 200 : 100)));
                return;
            }
            if (glue(0xa0, 0x1013b364) == 0 && second_figure() < 3) {
                k[21] = gap(1) & 0x80000000u ? 0 : gap(1);
                set_funds(funds() + scaled(mul(tier() + sext16(k[21]), rich() ? 0x7d : 0x41)));
                return;
            }
            if (glue(0xa0, 0x1013b46c) != 0 && second_figure() <= std::int32_t(std::int8_t(c.u8(object + object_fields::limit_a)))) {
                // The competition the +0x1c id names, with a tier gap of at least 1 above this one.
                if (k[23] == 0) return;
                k[21] = std::uint32_t(sext16(std::uint32_t(tier_of(k[23]) - tier())));
                if (std::int32_t(k[21]) < 1) k[21] = 1;
                c.set(5, std::uint32_t(sext16(c.u16(club + club_funds::reputation))) ^ 0x80000000u);
                k[21] = scaled_reputation(0x110, std::uint32_t(sext16(c.u16(club + club_funds::reputation))), std::uint32_t(sext16(k[21])));
                if (std::int32_t(k[21]) < 0x64) k[21] = 0x64;
                if (!rich()) {
                    set_funds(funds() + k[21]);
                } else {
                    draw(21, 18, 0x1013b564, 0x1013b63c);
                    set_funds(k[18] + funds() + k[21]);
                }
                const auto t = tier_of(k[23]);
                if (t < 5) weak_tier_limits(t); else strong_tier_limits(t, 0x1013b7e8);
                return;
            }
            // The glue said no, or the second figure is above the first limit.
            if (std::int8_t(c.u8(object + object_fields::limit_b)) != 0 && second_figure() <= std::int32_t(std::int8_t(c.u8(object + object_fields::limit_b)))) {
                k[21] = gap(0);
                if (std::int32_t(k[21]) > 0) {
                    const auto product = [&](std::int32_t factor_word) { return mul(std::int32_t(mul(sext16(k[21]), tier())), factor_word); };
                    if (rich()) {
                        k[17] = scaled(product(0x4b));
                        draw(17, 18, 0x1013b8e0, 0x1013b9b8);
                        c.set(5, funds());
                        set_funds(k[18] + funds() + scaled(product(0x4b)));
                    } else {
                        k[18] = scaled(product(0x19));
                        draw(18, 17, 0x1013bae0, 0x1013bbb8);
                        c.set(5, funds());
                        set_funds(k[17] + funds() + scaled(product(10)));
                    }
                } else if (rich()) {
                    k[18] = scaled(std::uint32_t(tier() * 0x32));
                    draw(18, 17, 0x1013bce4, 0x1013bdbc);
                    set_funds(funds() + k[17]);
                } else {
                    k[18] = scaled(std::uint32_t(tier() * 0x19));
                    draw(18, 17, 0x1013be98, 0x1013bf70);
                    set_funds(funds() + k[17]);
                }
                share_block(true);
                return;
            }
            if (glue(0xa4, 0x1013c068) != 0 &&
                second_figure() > c.i16(object + object_fields::club_count) - std::int32_t(std::int8_t(c.u8(object + object_fields::margin)))) {
                // The competition the +0x20 id names, with a tier gap of at most -1.
                if (k[24] == 0) return;
                k[21] = std::uint32_t(sext16(std::uint32_t(tier_of(k[24]) - tier())));
                if (std::int32_t(k[21]) > -1) k[21] = 0xffffffffu;
                c.set(5, std::uint32_t(sext16(c.u16(club + club_funds::reputation))) ^ 0x80000000u);
                k[21] = scaled_reputation(0x90, std::uint32_t(sext16(c.u16(club + club_funds::reputation))), std::uint32_t(sext16(k[21])));
                if (std::int32_t(k[21]) > -0x64) k[21] = std::uint32_t(-0x64);
                if (c.i32(k[24] + object_fields::next) == -1) {
                    // The next link ends: the limit moves by a sample taken modulo 0x2ee, plus 0xfa (the compiler's multiply-high division).
                    const auto sample = std::uint32_t(next_sample(c, k, pool, 0x1013c158));
                    auto quotient = std::int32_t((std::int64_t(0x057619f1) * std::int32_t(sample)) >> 32) >> 4;
                    quotient += std::int32_t(std::uint32_t(quotient) >> 31);
                    c.set(5, sample);
                    k[21] = (k[21] << 1) - (sample - std::uint32_t(quotient) * 0x2ee + 0xfa);
                }
                if (std::int32_t(k[21]) == 0) k[17] = 0; else draw(21, 17, 0x1013c1cc, 0x1013c2a4);
                set_funds(k[17] + funds() + k[21]);
                const auto t = tier_of(k[24]);
                cap_by_scaled_tier(t, t > 7 ? 0xbb8 : 0x7d0);
                return;
            }
            // Otherwise: the first figure plus one over the second.
            k[21] = gap(1);
            bool strong = std::int32_t(k[21]) > 0;
            if (!strong) strong = sext16(c.u16(club + club_funds::reputation)) > sext16(std::uint32_t(tier() * 0x1f4));
            if (!strong) {
                k[18] = scaled(mul(std::int32_t(mul(sext16(k[21]), tier())), 5));
                draw(18, 17, 0x1013c89c, 0x1013c974);
                set_funds(funds() + k[17]);
            } else if (rich()) {
                k[18] = scaled(mul(std::int32_t(mul(sext16(k[21]), tier())), 10));
                draw(18, 17, 0x1013c524, 0x1013c5fc);
                set_funds(funds() + k[17]);
            } else {
                k[18] = scaled(mul(std::int32_t(mul(sext16(k[21]), tier())), 5));
                draw(18, 17, 0x1013c6e0, 0x1013c7b8);
                set_funds(funds() + k[17]);
            }
            share_block(false);
            if (tier() < 5) weak_tier_limits(tier()); else strong_tier_limits(tier(), 0x1013cb7c);
            const auto t = tier();
            if (t > 0xc) cap_by_tier(t, 0x1388);
            else if (t > 7) cap_by_tier(t, 0xbb8);
            else cap_by_tier(t, 0x7d0);
        };
        body();
        // Every path ends here: the funds at least 500, then between the floor and the ceiling (the floor wins).
        if (std::int32_t(funds()) < 0x1f4) set_funds(0x1f4);
        if (std::int32_t(funds()) < c.i32(club + club_funds::floor)) set_funds(c.u32(club + club_funds::floor));
        else if (std::int32_t(funds()) > c.i32(club + club_funds::ceiling)) set_funds(c.u32(club + club_funds::ceiling));
    }
    k.sync();
    invoke(c, callee_entry::release, 0x1013ccf0, {k[26]});
}
}
