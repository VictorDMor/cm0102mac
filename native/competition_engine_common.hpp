#pragma once
// Machinery shared by the competition engines (the league engine, league_engine_detail.hpp, and the cup engine): the
// types that tie a profile to the shipped binary (the original's call sites and assertion reports of a routine), the
// description of knockout rounds, the guest frame a native role keeps, and the helpers that replay a call or an
// assertion report at an original site. Nothing here knows a league or a cup profile: a role's `RoleSites` and entry
// come in as arguments (league_engine::back / report are the thin Profile wrappers).
#include "guest_abi.hpp"
#include "owner_in_place.hpp"
#include <array>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <initializer_list>
#include <span>

namespace cm::aot::competition_engine {
using guest::Cpu;

// A calendar day as DATE.CPP takes it: day of month, zero-based month, whether it falls in the season's second year,
// and the weekday rule (0x107156f0's argument: the weekday the date moves to).
struct Day {
    std::uint8_t day, month;
    bool next_year;
    std::int8_t weekday;  // passed sign-extended (-1: none, the English December rounds)
};
// The format fields of a knockout round row (0x78 bytes, cup_base_detail.hpp's Round; european_cup_calendar.cpp
// `format_round` writes the same fields). Names are CUP.CPP's where it has one. With `sized_by_ties` the entrants,
// ties and field_1e come from the league's tie count (+0xec, a signed byte, read for each): twice, once, twice.
struct RoundFormat {
    std::uint16_t label, index, field_0c, flags, field_10;
    std::uint8_t byte_18;
    std::uint16_t entrants, ties, field_1e, field_20;
    std::uint8_t byte_22, leg_rule, byte_24;
    std::array<std::uint32_t, 3> prizes;
    bool sized_by_ties = false;
};
// A knockout round of a playoff stage: the draw date (0x104854f0), the fixture date with its kind and word
// (0x10485570), then the format.
struct KnockoutRound {
    Day draw, fixture;
    std::uint8_t fixture_kind;
    std::uint32_t fixture_tail;
    RoundFormat format;
};

// The original's call sites of one role (the *_sites.inc tables, from the listing): each `bl` with the
// offset of its return address from the routine's entry, sorted by target then address; and its assertion reports
// (the offset of the `bl 0x10739890`, or of the assert 0x107755c0's `bl`, the frame offsets of the two buffers and
// the source line) in listing order.
struct Site {
    std::uint32_t target;
    std::uint16_t back;
};
struct Check {
    std::uint16_t at, name, extension, line;
};
struct RoleSites {
    std::span<const Site> calls;
    std::span<const Check> checks;
    std::uint16_t frame;  // the routine's frame size (`stwu`): the assertion buffers and stack arguments sit in it
};

// The return address of the original's `nth` `bl target` in a routine that starts at `entry` (listing order; past the
// last, the last: an authored rule can make more calls than the shipped code). A logic error for a target the role
// never calls. Defined in competition_engine_common.cpp.
std::uint32_t site_back(const RoleSites& sites, std::uint32_t entry, std::uint32_t target, std::size_t nth = 0);

// The text pointers of an assertion report: the module's source file name, the format and the title (pool addresses).
struct AssertionText {
    std::uint32_t file, format, title;
};
// The original's assertion report `nth` of a routine at `entry` (its site, its buffers in the frame at `frame_base`,
// its line). It clears the success flag.
inline void report_check(Cpu& c, const RoleSites& sites, std::uint32_t entry, std::size_t nth, const AssertionText& text,
                         std::uint32_t frame_base) {
    const auto& check = sites.checks[nth];
    guest::report_assertion(c, {entry + check.at, text.file, text.format, text.title, frame_base + check.name,
                                frame_base + check.extension, check.line});
}

// The guest stack a native role still needs: room below the caller's stack pointer for the buffers and stack
// arguments its callees read through the stack pointer, the size of the original's frame (so that the assertion
// buffers and the arguments sit where the original's do). Nothing is saved in it: stack bytes are free under the
// per-reader contract except where a reader is named (describe_fixture). It writes the back chain, as `stwu` does,
// and puts the stack pointer and the link register back when the role returns (not while an exception unwinds, as
// guest::Frame).
class StackFrame {
public:
    StackFrame(Cpu& c, std::uint32_t size)
        : c_(c), caller_(c.sp()), size_(size), lr_(c.lr()), exceptions_(std::uncaught_exceptions()) {
        // The link register in the caller's save word, as the original's prologue (`stw r0,8(r1)`): the same value,
        // and the production proof's sign that the C++ ran before a still-generated callee (the engines' checkers).
        c.put32(caller_ + 8, lr_);
        c.put32(caller_ - size, caller_);
        c.set(1, caller_ - size);
    }
    ~StackFrame() {
        if (std::uncaught_exceptions() != exceptions_) return;
        c_.set(1, caller_);
        c_.set_lr(lr_);
    }
    StackFrame(const StackFrame&) = delete;
    StackFrame& operator=(const StackFrame&) = delete;
    // An address in the frame, as the original's `offset(r1)`.
    std::uint32_t at(std::uint32_t offset) const { return caller_ - size_ + offset; }

private:
    Cpu& c_;
    std::uint32_t caller_, size_, lr_;
    int exceptions_;
};

// The non-volatile registers r`first`..r31 the original's prologue saves and its epilogue restores, put back as the caller had them
// when the role returns (a role that sets them for its callees: their saved-register images reach memory a reader sees, as
// describe_fixture's text links).
class KeptRegisters {
public:
    KeptRegisters(Cpu& c, unsigned first) : c_(c), first_(first) {
        for (unsigned n = first; n < 32; ++n) saved_[n - first] = c.r(n);
    }
    ~KeptRegisters() {
        for (unsigned n = first_; n < 32; ++n) c_.set(n, saved_[n - first_]);
    }
    KeptRegisters(const KeptRegisters&) = delete;
    KeptRegisters& operator=(const KeptRegisters&) = delete;

private:
    Cpu& c_;
    unsigned first_;
    std::array<std::uint32_t, 19> saved_{};
};

// A competition's next stage (+0x30, the league engine's playoffs and the cup engine's sections: one routine shape): past the last
// stage (+0x2c less one) the assertion `report`, else the stage index (+0x30) moves on and, at stage `build_at`, `build` makes the
// stages (the original's `bl`); otherwise the original's r4 (the stage count) and r5 (the index before) stay.
template <class Report, class Build>
void advance_stage(Cpu& c, std::uint32_t object, std::int32_t build_at, Report&& report, Build&& build) {
    const auto count = c.u32(object + 0x2c);
    const auto last = std::int32_t(c.u32(object + 0x30));
    if (last >= std::int32_t(count - 1)) {
        report();
        return;
    }
    c.put32(object + 0x30, std::uint32_t(last) + 1);
    if (std::int32_t(c.u32(object + 0x30)) == build_at) {
        build();
    } else {
        c.set(4, count);
        c.set(5, std::uint32_t(last));
    }
}

// `bl target` from the original's call site whose next instruction is `back`, made as the original's page makes it:
// the target's C++ owner in place when the generator calls that entry so (owner_in_place.hpp: LEAGUE.CPP, CUP.CPP,
// CUP_STAGE.CPP, COMP.CPP, COMP_UTIL.CPP, delete[], the assert; an owner may decline, under a checker for one), else
// through the dispatcher. The callee's r3.
inline std::uint32_t call(Cpu& c, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> arguments = {}) {
    unsigned n = 3;
    for (const auto argument : arguments) c.set(n++, argument);
    c.link(back);
    c.s.pc = target;
    if (!run_owner_in_place(c.s, target)) {
        c.call(target, back);
        return c.r(3);
    }
    if (c.s.pc != back) run_until(c.s, back);
    return c.r(3);
}
}
