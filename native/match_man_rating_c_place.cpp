// 0x10211e70: what the place's own bits (the two words the caller passes, tested through r21's low word:
// the high word's masks are all zero) add to the modifier for the person's attributes
// (match_man_rating_c_detail.hpp).
#include "match_man_adapter.hpp"
#include "match_man_rating_c_detail.hpp"

namespace cm::aot::match_man::placement {

// trunc((value as a double) / the pool's divisor): the int-to-double words at `pair_at`, the truncated
// result stored at `result_at`.
u32 Placement::scaled_term(u32 pair_at, i32 value, u32 divisor_offset, u32 result_at, double* quotient) {
    const double divided = fp.fdiv(fp.fsub(pair(pair_at, value), conversion()), D(divisor_offset));
    if (quotient) *quotient = divided;
    return truncate(result_at, divided);
}

// The three attributes (0x2e, 0x36, 0x3c above ten) each over the pool's divisor, with the stack slots the
// original gives each pair and result.
u32 Placement::three_attributes(u32 divisor_offset, const u32 (&pairs)[3], const u32 (&results)[3]) {
    const u32 first = scaled_term(pairs[0], stat(0x2e) - 10, divisor_offset, results[0]);
    const u32 second_term = scaled_term(pairs[1], stat(0x36) - 10, divisor_offset, results[1]);
    const u32 third = scaled_term(pairs[2], stat(0x3c) - 10, divisor_offset, results[2]);
    modifier += first;
    modifier += second_term + third;
    return second_term;
}

// Each bit of the place's low word asks for an adjustment from some attributes of the player. The
// divisions are the compiler's multiply-high by a constant (exact for the signed bytes read): `/ 7`,
// `/ 14`, `/ 15`, `/ 9`, `/ 12`, `/ 3`, `/ 10` and the `(x + sign) >> 1` halving.
void Placement::place_bonuses() {
    if (!wants(bit(0x10))) return;
    // Positions of the kind 4 (or 1 with the extra bit 2), 8 and 0x10 (the extra bits 4, 8).
    if (place_has(4) || (place_has(1) && extra_has(2))) {
        const u32 term = scaled_term(0x90, stat(0x40) - 10, 0x20, 0x98);
        modifier += term + reg(stat(0x37) / 7);
    } else if (place_has(8) || (place_has(1) && extra_has(4))) {
        const u32 pairs[3] = {0x90, 0xa0, 0x88}, results[3] = {0x98, 0xa8, 0x80};
        three_attributes(0x80, pairs, results);
    } else if (place_has(0x10) || (place_has(1) && extra_has(8))) {
        const u32 pairs[3] = {0x80, 0x90, 0xa0}, results[3] = {0x88, 0x98, 0xa8};
        three_attributes(0x20, pairs, results);
    }
    if (place_has(0x8000) || (place_has(0x2000) && extra_has(0x100))) {
        // The two ratings above fifteen times 0x10775540's answer, over the pool's divisor.
        const i32 first_argument = stat(0x3c) - 0xf;
        const u32 first_answer = call(0x10775540, 0x10213ad4, {reg(first_argument)});
        modifier += scaled_term(0x80, i32(reg(first_argument) * first_answer), 0x80, 0x88);
        const i32 second_argument = stat(0x44) - 0xf;
        const u32 second_answer = call(0x10775540, 0x10213b28, {reg(second_argument)});
        const u32 second_term = scaled_term(0x90, i32(reg(second_argument) * second_answer), 0x80, 0x98);
        modifier += second_term + reg(stat(0x1e) / 10);
    } else if (role_byte_has(1)) {
        const u32 term = scaled_term(0x80, stat(0x28) - 10, 0x20, 0x88);
        modifier += reg(stat(0x43) / 12) + term + reg(stat(0x33) / 12);
    }
    if (role_byte_has(2)) modifier += reg(stat(0x39) / 7);
    else if (role_byte_has(4)) modifier += reg(stat(0x32) / 7);
    if (place_has(0x40)) modifier += scaled_term(0x80, stat(0x3b) - 0x14, 0x368, 0x88);
    else if (place_has(0x100)) modifier += scaled_term(0x80, stat(0x30) - 0x14, 0x368, 0x88);
    if (place_has(0x200000)) modifier += reg(stat(0x1a)) - 0x14 + reg(stat(0x33) / 9) + reg(stat(0x43) / 10);
    if (place_has(0x20000)) modifier += reg((stat(0x2e) - 10) / 4);
    else if (place_has(0x40000000)) modifier += reg((10 - stat(0x2e)) / 4);
    if (place_has(0x80000000)) modifier += reg((10 - stat(0x2e)) / 4);
    else if (place_has(0x80000)) modifier += reg((stat(0x2e) - 10) / 4);
    if (place_has(0x800000)) modifier += reg(half(stat(0x3c) - 10)) + reg(stat(0x43) / 15) + reg(stat(0x27) / 15);
    if (place_has(0x2000000)) modifier += reg(stat(0x26) / 7);
    if (place_has(0x8000000)) modifier += reg((stat(0x40) - 10) / 3) + reg(half(stat(0x3d) - 10));
    if (place_has(0x20000000)) modifier += reg(stat(0x31) / 14) + reg(stat(0x27) / 14) + reg((stat(0x28) - 10) / 2);
}
}
