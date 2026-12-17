#pragma once
#include "call.hpp"
#include "records.hpp"
#include "engine/virtual_staff/generation.hpp"
#include "database_adapter.hpp"
#include "date_adapter.hpp"

namespace cm::aot::virtual_staff {
struct PlayerFrame {
    Call& call;
    guest::Cpu& c;
    Word team() const { return c.r(26); }
    Word person() const { return c.r(22); }
    Word player() const { return c.r(21); }
    void draw(Word back) {
        auto& s = c.s;
        call.service<0x1077b770, try_modern_rng_core, rng_core_entries>(back, s.rng_original, s.rng_entry_original,
                                                                        s.rng_original_resume, s.rng_observer);
    }
    bool national(Word back) {
        call.owned<try_modern_database>(0x100c7d00, back);
        call.byte(3);
        return c.r(0) != 0;
    }
    // Signed division of a full-width product by 32768. The high
    // word with the discarded low bits inserted supplies the sign
    // correction. The final addze replaces the shift's carry.
    struct Scaled {
        Word low, high, combined, upper, value;
    };
    Scaled scale(Word extent) {
        const auto product = std::int64_t(std::int32_t(c.r(3))) * std::int32_t(extent);
        const auto low = Word(product), high = Word(product >> 32);
        const auto combined = (high & 0xffff8000u) | (low & 0x7fffu);
        const auto upper = Word(std::int32_t(combined) >> 15);
        const auto value = Word(product / 32768);
        c.s.wr<1>(guest::reg::xer_ca, product < 0 && (low & 0x7fff) && !value);
        return {low, high, combined, upper, value};
    }
};
} // namespace cm::aot::virtual_staff
