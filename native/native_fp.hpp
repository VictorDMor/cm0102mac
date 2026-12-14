#pragma once
// Floating point for native-first rewrites (Victor, 2026-12-05). The FPSCR's status bits (FX, FEX, VX and the
// sticky exceptions, FR, FI, FPRF: bits 0-23) are not part of the equivalence target for native-first code: the game
// reads the FPSCR only through setjmp's mffs (0x10773ecc), into a jmp_buf word that only longjmp's mtfsf reads back,
// and nothing branches on it. The control bits (enables, NI, rounding: 24-31) are never changed by the game (its only
// FPSCR instructions are that mffs and mtfsf) and stay as they are; checkers under the native contract compare them.
// Every value is the one the generated reference computes: the same expression per instruction as
// guest::Fpu and tendency_detail::Arithmetic, multiply-adds rounded once with the original instruction's precision
// (fused_multiply_add.hpp), and no relaxed floating point.
#include "floating_point.hpp"
#include "fused_multiply_add.hpp"
#include "guest_abi.hpp"
#include <bit>
#include <cmath>
#include <cstdint>

namespace cm::aot::native_fp {
// The interface of tendency_detail::Arithmetic without the status: publish/reload and fcmp do nothing (a native-first
// routine branches on the comparison itself; cr0 and cr1 are free under the native contract).
class Arithmetic {
    guest::Cpu& c;
public:
    explicit Arithmetic(guest::Cpu& cpu) : c(cpu) {}
    void publish() {}
    void reload() {}
    static double fadd(double a, double b) { return a + b; }
    static double fsub(double a, double b) { return a - b; }
    static double fmul(double a, double b) { return a * b; }
    static double fdiv(double a, double b) { return a / b; }
    static double fadds(double a, double b) { return double(float(a + b)); }
    static double fsubs(double a, double b) { return double(float(a - b)); }
    static double fmuls(double a, double b) { return double(float(a * b)); }
    static double fdivs(double a, double b) { return double(float(a / b)); }
    static double frsp(double a) { return double(float(a)); }
    static void fcmp(unsigned, double, double) {}
    template <std::uint32_t Site>
    static double multiply_add(double a, double c0, double b) {
        static const auto kind = fused_site_kind(Site);
        return original_multiply_add(kind, std::bit_cast<std::uint64_t>(a), std::bit_cast<std::uint64_t>(c0),
                                     std::bit_cast<std::uint64_t>(b));
    }
    // fctiwz: sign-extend the truncated integer. Use the reference conversion
    // for invalid inputs and when XE is set. An enabled inexact exception
    // writes the destination before raising, even for an in-range result.
    std::uint64_t fctiwz(unsigned n, double value) {
        constexpr unsigned inexact_enable = 1280 + 28;
        const double rounded = std::trunc(value);
        if (rounded >= -2147483648.0 && rounded < 2147483648.0 && !c.s.r<1>(inexact_enable)) [[likely]]
            return std::uint64_t(std::int64_t(std::int32_t(rounded)));
        c.s.wr<8>(guest::reg::fpr(n), std::bit_cast<std::uint64_t>(value));
        original_fctiwz(c.s, guest::reg::fpr(n), guest::reg::fpr(n));
        return c.s.r<8>(guest::reg::fpr(n));
    }
};
}  // namespace cm::aot::native_fp
