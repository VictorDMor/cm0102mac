#pragma once
#include "adaptive_gui.hpp"
#include "area_adapter.hpp"
#include "guio_adapter.hpp"
#include "support/return_comparison.hpp"
#include <random>

namespace cm::checks::screen {
using namespace cm::checks::isolated;
using guest::Cpu;
constexpr Word panel = fixture, cells = panel + 0x3000, cell = cells, text = fixture + 0x5000;
constexpr Word output = text + 0x400, active = output + 0x100;
constexpr Word stride = 0x17c;
inline GuiCanvas wideCanvas(const State&) { return {1440, 900}; }
inline auto input(Word pc) {
    auto state = std::make_unique<State>();
    state->memory.map(fixture, 0xa000);
    state->memory.map(toc - 0x8000, 0x8000);
    state->memory.map(stack - 0x2000, 0x2100);
    state->pc = pc;
    state->budget = 50000;
    Cpu c(*state);
    for (unsigned i = 0; i < 32; ++i) c.set(i, 0x83410000 + i * 47);
    c.set({{1, stack}, {2, toc}, {3, pc < guio::entries.front() ? panel : cell}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x5c2c, active);
    c.put32(toc - 0x5bd0, text);
    c.put32(toc - 0x5bf0, active + 4);
    c.put32(panel + 0x204, panel);
    c.put32(panel + 0x208, cells);
    c.put16(panel + 0x20e, 0xffff);
    c.put32(cell, panel);
    c.put32(cell + 4, cells);
    c.put16(cell + 0x72, 0xffff);
    c.put16(cell + 0x74, 0xffff);
    Word data = fixture + 0x6000;
    for (int slot : {0x5c18, 0x5bec, 0x3fec, 0x3f88, 0x7ba8, 0x7bac, 0x5be8, 0x5be4, 0x7bf4,
                     0x5be0, 0x740c, 0x5bdc, 0x5bd8, 0x5bd4, 0x5c34, 0x5c30, 0x7bd4, 0x7bc8, 0x7bc4, 0x7a74}) {
        c.put32(toc-slot, data);
        c.put32(data, 0x07090000 + slot);
        data += 0x40;
    }
    c.put32(toc-0x7bb0, fixture + 0x7000);
    c.put32(fixture+0x7024, active+16-0x12a940);
    c.put32(panel, 32);
    c.put32(panel+4, 55);
    c.put32(panel+8, 212);
    c.put32(panel+12, 207);
    c.put32(cell+16, 250);
    c.put32(cell+20, 200);
    c.put32(cell+24, 350);
    c.put32(cell+28, 222);
    c.put16(cell+0x68, 7);
    return state;
}

struct ServicesModel {
    Word comparison = 0, x = 32, y = 55, length = 5, width = 98, image = text+16;
    bool reset = false;
    Word operator()(State& state, Word target, unsigned n) const {
        Cpu c(state);
        switch (target) {
        case 0x1077dc90: return comparison;
        case 0x1077dbd0: return length;
        case 0x1076d1e0: return width;
        case 0x1076b2f0: case 0x1076b020: return image;
        case 0x10714c30:
            c.put32(c.r(4), x);
            c.put32(c.r(5), y);
            break;
        case 0x10714630: c.put16(c.r(3)+0xb76, 0); break;
        case 0x10714a90:
            if (reset) {
                c.put8(c.r(3)+0xbb0, 0);
                c.put8(c.r(3)+0xbb1, 0);
            }
            break;
        case 0x10745e00: {
            const Word saved = c.u32(c.r(3));
            c.put32(c.r(3), c.u32(c.r(4)));
            c.put32(c.r(4), saved);
            break;
        }
        case 0x10778300: case 0x10739ef0:
            for (Word i = 0; i < c.r(5); ++i)
                c.put8(c.r(3)+i, target == 0x10778300 ? c.r(4) : c.u8(c.r(4)+i));
            break;
        }
        return 0x31 + n;
    }
};

template<auto Reference>
void compare(Suite<Reference>& suite, const State& initial, Rewrite body, Reply reply = ServicesModel{}) {
    // Catch arguments overwritten by the next call, including stack words.
    std::vector<std::array<Word, 12>> frames;
    unsigned pass = 0;
    check_return(suite, initial, body, [&](State& state, Word target, unsigned n) -> Word {
        Cpu c(state);
        if (n == 1) ++pass;
        std::array<Word, 12> args{};
        for (unsigned i = 0; i < args.size(); ++i) args[i] = c.u32(c.sp() + 0x38 + i * 4);
        if (pass == 1) frames.push_back(args);
        else require(frames.at(n-1) == args, "Outgoing frame at " + hex_address(c.lr()));
        return reply(state, target, n);
    });
}

// Unlike a normal return, a failing division need only preserve the writes
// before the trap. The destination register is never assigned.
template<auto Reference>
void division(Suite<Reference>& suite, const State& initial, Rewrite body) {
    const auto label = hex_address(initial.pc);
    Plan plan{.reply = ServicesModel{}, .zero_divisor = true};
    auto ref = clone(initial), actual = clone(initial);
    Services old(plan), modern(plan);
    Effects before, after;
    const auto error = suite.run(*ref, old, before, nullptr);
    require(plan.accepts(error, false), label + " expected division trap, got " + error);
    require(suite.run(*actual, modern, after, body) == error, label + " division error");
    memory(*ref, *actual, label, true);
    require(writes(before) == writes(after), label + " partial writes");
    ++suite.totals[initial.pc].faults;
}

template<auto Reference>
void summary(Suite<Reference>& suite, Shape (*shape)(Word), bool (*canTake)(Word), CoverageTotals expected) {
    for (const auto& [entry, stats] : suite.totals) {
        require(stats.result_control && (stats.continuations.empty() || stats.call_control),
                "Missing mutation check at " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << ", sites " << stats.sites.size()
                  << ", calls " << stats.continuations.size() << ", traps " << stats.faults << "\n";
    }
    const auto totals = check_coverage(suite.name, suite.totals, shape, reachable, canTake);
    require(totals == expected, "Screen object coverage changed");
}
} // namespace cm::checks::screen
