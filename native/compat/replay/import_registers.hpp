#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cm::aot::transcript {

struct ImportContract { unsigned integer, floating; bool pure; };

// What a callee can observe at entry: its arguments, the stack, TOC and
// return address, FPSCR control bits, and the registers its caller keeps
// across the call (r13-r31, f14-f31, cr2-cr4). The replay restores every
// register from the transcript when an import returns, so a preserved
// register must be compared here or a difference in it would be erased.
// The remaining volatile registers are scratch the callee never reads; the
// single-rounding multiply-add and rewritten routines can leave them
// different (game-observable equivalence, decided 2026-10-20).
constexpr bool observed_by_import(std::size_t byte, ImportContract arguments) {
    if (byte < 128) {
        const auto r = byte / 4;
        if (r == 0 || r == 11 || r == 12) return false;
        return r < 3 || r > 10 || r - 3 < arguments.integer;
    }
    if (byte >= 16384 && byte < 16384 + 32 * 16) {
        const auto f = (byte - 16384) / 16;
        if ((byte - 16384) % 16 >= 8) return false; // VSX half; the PowerPC has none.
        if (f == 0) return false;
        return f > 13 || f - 1 < arguments.floating;
    }
    if (byte >= 1024 && byte < 1030) return false;  // XER bits
    if (byte >= 1280 && byte < 1304) return false;  // FPSCR status bits
    if (byte >= 2304 && byte < 2312) { const auto field = byte - 2304; return field >= 2 && field <= 4; }
    if (byte >= 2432 && byte < 2444) return false;  // Ghidra's tea and r2Save: P-code scratch, not the processor's
    if (byte >= 4100 && byte < 4104) return false;  // XER
    if (byte >= 4132 && byte < 4136) return false;  // CTR
    return true;
}

inline constexpr std::uint64_t digest_seed = 0xcbf29ce484222325;
inline constexpr std::uint64_t fnv_prime = 0x100000001b3;

struct InputDigests {
    std::uint64_t cumulative, current = digest_seed;

    void mix(std::uint8_t byte) {
        cumulative = (cumulative ^ byte) * fnv_prime;
        current = (current ^ byte) * fnv_prime;
    }
};

// Much of the register image is zero padding. For each zero byte FNV-1a
// simply multiplies by the prime modulo 2^64. Collapse only runs checked
// to be zero and fully observed, including by a call with no arguments.
template<std::size_t Size>
InputDigests digest_input(std::uint64_t previous, std::uint32_t pc, const std::array<std::uint8_t, Size>& registers,
                          bool masked, ImportContract contract) {
    constexpr std::size_t block = 64;
    static constexpr std::array<std::uint8_t, block> zeros{};
    static constexpr auto factor = [] {
        std::uint64_t result = 1;
        for (std::size_t i = 0; i < block; ++i) result *= fnv_prime;
        return result;
    }();
    static constexpr auto always_observed = [] {
        std::array<bool, Size / block> full{};
        for (std::size_t i = 0; i < full.size(); ++i) {
            full[i] = true;
            for (std::size_t j = 0; j < block; ++j)
                if (!observed_by_import(i * block + j, {})) { full[i] = false; break; }
        }
        return full;
    }();

    InputDigests digest{previous};
    for (unsigned shift = 0; shift < 32; shift += 8) digest.mix(std::uint8_t(pc >> shift));
    std::size_t offset = 0;
    for (bool full : always_observed) {
        if (!masked || full) {
            if (std::memcmp(registers.data() + offset, zeros.data(), block) == 0) {
                digest.cumulative *= factor;
                digest.current *= factor;
            } else {
                for (std::size_t j = 0; j < block; ++j) digest.mix(registers[offset + j]);
            }
        } else {
            for (std::size_t j = 0; j < block; ++j)
                if (observed_by_import(offset + j, contract)) digest.mix(registers[offset + j]);
        }
        offset += block;
    }
    for (; offset < Size; ++offset)
        if (!masked || observed_by_import(offset, contract)) digest.mix(registers[offset]);
    return digest;
}

} // namespace cm::aot::transcript
