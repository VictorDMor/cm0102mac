#pragma once
#include <array>
#include <bit>
#include "match_pl_detail.hpp"
#include "native_fp.hpp"

namespace cm::aot::match_pl {

// 0x1022ba10, native-first (2026-12-06): native locals and native_fp arithmetic, the same operations in the same
// order and precision, no CR, XER, FPSCR status or volatile register images. What stays, for the game's stale-stack
// readers (ref-week's stack audit):
// - the original's 0x4f0 frame with its prologue saves of r26-r31 and f24-f31;
// - every frame slot the original writes (int-to-double words and fctiwz results): BlockMoveData (0x10bf7bbc),
//   MAIN 0x10776a40/0x107769a4 and rating_c read them stale after the routine returns;
// - r26-r31 and f31 with the original's values at each call out (the role lookups save r30/r31 where
//   BlockMoveData copies them), and f24-f30 as the composites leave them before the final attribute refresh;
// - r4-r10 at the attribute refresh as the original leaves them: a caller (0x102322b0) reads r6-r10 after the
//   routine returns, and refresh_attributes does not rewrite them on every path.
class PlayerResponse {
    guest::Cpu& c;
    guest::Frame frame;
    native_fp::Arithmetic fp;
    Player actor;
    const std::uint32_t doubles, floats, count_side;
    const double floor_31;           // f31: floats+0x34, loaded in the prologue
    std::uint32_t reputation_ = 0;   // r28
    std::array<std::uint32_t, 11> left_{};  // r4-r10 the composites and normalisation leave for the refresh

    std::uint32_t at(unsigned offset) const { return frame.at(offset); }
    double d(unsigned offset) const { return c.f64(doubles + offset); }
    double s(unsigned offset) const { return c.f32(floats + offset); }
    double rating(unsigned offset) const { return c.f32(actor.address + offset); }
    std::uint32_t profile() const { return c.u32(actor.address + 0x70); }
    std::int16_t penalty() const { return c.i16(actor.address + 0x38); }
    void set_penalty(std::uint32_t value) { c.put16(actor.address + 0x38, value); }
    // lis 0x4330 / xoris 0x8000 / stw / stw / lfd: both words go to the frame slot; the double they make.
    double staged(unsigned slot, std::uint32_t low) {
        c.put32(at(slot), 0x43300000);
        c.put32(at(slot + 4), low);
        return std::bit_cast<double>(UINT64_C(0x4330000000000000) | low);
    }
    // fctiwz / stfd / lwz: the 64 bits go to the frame slot; the low word.
    std::uint32_t converted(unsigned slot, double value) {
        const auto bits = fp.fctiwz(0, value);
        c.put64(at(slot), bits);
        return std::uint32_t(bits);
    }
    bool role_has(std::uint32_t back, unsigned mask, bool secondary = false);
    void reputation();
    void primary_position();
    void primary_specialty();
    void secondary_position();
    void secondary_specialty();
    double publish_initial_ratings();
    double publish_remaining_bytes(double power);
    void publish_reputation_composite(double carried);
    void publish_physical_composites();
    void publish_composite_attributes();
    void normalize_attributes();
    double publish_simple_rating(double carried, unsigned field, unsigned previous_field, unsigned output_slot,
        unsigned compare_slot, unsigned recalculate_slot, unsigned coefficient = 0x84);
    void subtract_scaled(unsigned field, unsigned multiplier);
    void subtract_scaled_gap(std::uint32_t biased_gap, double bias, double multiplier, std::int16_t accumulated);
    void subtract_adjacent(unsigned multiplier);
    template <std::uint32_t Site> void subtract_wide(unsigned field);
    void subtract_specialty(unsigned field);
    void subtract_hybrid_specialty(unsigned half_field);
    void increment_side_counter(unsigned amount);

public:
    PlayerResponse(guest::Cpu&, std::uint32_t player, std::uint32_t count_side);
    void run();
};
}
