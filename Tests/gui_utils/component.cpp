#include <random>
#include "compat/gui_utils/choices.hpp"
#include "compat/gui_utils/controls.hpp"
#include "compat/gui_utils/panels.hpp"
#include "support/return_comparison.hpp"

namespace cm::aot {
bool gui_utils_reference(State&, std::uint32_t, bool);
void gui_utils_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape gui_utils_shape(Word);
}
namespace cm::checks::gui {
using namespace cm::checks::isolated;
using guest::Cpu;
namespace owner = cm::aot::gui_utils;
Suite<gui_utils_reference> suite("Screen builders");
constexpr Word display = fixture, document = fixture + 0x3000, text = document + 0x100;

auto input(Word entry) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0xa000);
    s->memory.map(toc - 0x8000, 0x8000);
    s->memory.map(stack - 0x1000, 0x1100);
    s->pc = entry;
    s->budget = 20000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, 0x81234000 + i * 73);
    c.set({{1, stack}, {2, toc}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x7bb0, display);
    c.put16(display + 0x2c58, 1);
    c.put32(display + 0x2c0 + 0x24, fixture + 0x5800);
    Word cell = fixture + 0x4000;
    for (int offset : {-0x7bb8, -0x740c, -0x7bdc, -0x7bc8, -0x7bc4, -0x3e28, -0x7bd0, -0x7bd8,
                       -0x7bac, -0x7ba8, -0x7a58, -0x7a5c}) {
        c.put32(toc + offset, cell);
        c.put16(cell, std::uint16_t(-offset));
        cell += 0x100;
    }
    c.put32(toc - 0x3588, 0x12345678);
    return s;
}

// An outgoing argument can be overwritten by a later call. Compare the
// stack at each boundary as well as the full final frame and registers.
void compare(const State& initial, Rewrite body, Reply reply) {
    std::vector<std::array<Word, 11>> stackWords;
    unsigned pass = 0;
    check_return(suite, initial, body, [&](State& s, Word target, unsigned n) -> Word {
        if (n == 1) ++pass;
        Cpu c(s);
        std::array<Word, 11> args{};
        for (unsigned i = 0; i < args.size(); ++i) args[i] = c.u32(c.sp() + 0x38 + i * 4);
        if (pass == 1) stackWords.push_back(args);
        else require(stackWords.at(n - 1) == args, "Outgoing stack at " + hex_address(c.lr()));
        return reply(s, target, n);
    });
}

void controls() {
    for (Word flags = 0; flags < 4; ++flags) {
        auto s = input(0x1074b0a0);
        Cpu(*s).set({{3, 0x100 | (flags & 1)}, {4, (flags & 2) * 64}});
        compare(*s, owner::navigation, [](State&, Word, unsigned n) { return n + 4; });
    }
    for (Word mode = 0; mode < 3; ++mode) {
        for (Word page : {0xffffu, 1u, 2u, 3u, 4u, 0x10002u}) {
            auto s = input(0x1074b270);
            Cpu c(*s);
            c.set({{3, 780}, {4, 135}, {5, page}, {6, 3}, {7, page == 1 ? 0u : 100u},
                   {8, 101}, {9, 102}, {10, page == 3 ? 0u : 103u}});
            c.put32(c.toc(-0x740c), mode ? ~Word{} : 4u);
            compare(*s, owner::arrows, [=](State& state, Word target, unsigned n) -> Word {
                Cpu cpu(state);
                if (mode == 2 && target == 0x10744430) cpu.put32(cpu.toc(-0x740c), 4);
                return target == 0x1076d1e0 ? 75 : n;
            });
        }
    }
}

void panels() {
    for (auto entry : {0x1074a350u, 0x1074a500u}) {
        const bool copied = entry == 0x1074a350;
        for (unsigned n = 0; n < 6; ++n) {
            auto s = input(entry);
            Cpu c(*s);
            c.set({{3, 100}, {4, 80}, {5, 210}, {6, 140}, {7, 7}, {8, 40}, {9, n}, {10, 2}});
            c.put32(stack + 0x38, 0xabcd7654);
            c.put32(stack + 0x3c, !n ? 0 : copied ? text : document);
            c.put32(document, text);
            for (unsigned i = 0; i < n / 2; ++i) {
                c.put32(stack + 0x40 + i * 12, text + 10 + i);
                c.put32(stack + 0x44 + i * 12, 4 + i);
                c.put32(stack + 0x48 + i * 12, 0xffff1234 + i);
            }
            compare(*s, copied ? owner::textPanel : owner::documentPanel,
                    [=](State&, Word target, unsigned) -> Word {
                if (target == 0x1076d1e0) return n == 3 ? 102 : 101;
                if (target == 0x1077dd10) return n == 2 ? text + 2 : 0;
                return 17;
            });
        }
    }
}

constexpr Word choices = fixture + 0x8000, scratch = fixture + 0x6000;
constexpr Word upper = fixture + 0x5100, lower = upper + 4;
void fill(Cpu& c, Word count) {
    for (Word i = 0; i < count; ++i) {
        const Word row = choices + 212 * i;
        c.put16(row, i % 2 ? 5 : 0xffff);
        c.put16(row + 2, i % 3 ? 0 : 0xabcd);
        c.put8(row + 4, 90 - i);
        c.put32(row + 200, 900 + i);
        c.put32(row + 204, i == 3 ? 0 : 41 + i / 2);
        c.put32(row + 208, 901 + i);
    }
}

struct Display {
    bool reject = false;
    Word operator()(State& s, Word target, unsigned n) const {
        Cpu c(s);
        switch (target) {
        case 0x107735f0: return reject ? 0 : scratch - 16;
        case 0x10773150: return c.r(3) + 16;
        case 0x1077dc90: return Word(c.u8(c.r(3)) - c.u8(c.r(4)));
        case 0x10745e00:
            for (Word pos = 0; pos < c.r(5); ++pos) {
                const auto a = c.u8(c.r(3) + pos);
                c.put8(c.r(3) + pos, c.u8(c.r(4) + pos));
                c.put8(c.r(4) + pos, a);
            }
            return 0;
        case 0x107198c0:
            // Each table must use the new coordinates and the active display.
            c.put16(display + 0x2c58, 1 - c.u16(display + 0x2c58));
            c.put32(upper, c.u32(upper) + 1);
            c.put32(lower, c.u32(lower) - 1);
            return n + 12;
        case 0x10719740:
            c.put32(text + n * 4, c.u32(c.sp() + 0x58));
            return 1;
        default: return 0x1234;
        }
    }
};

void grids() {
    for (Word n : {0u, 1u, 2u, 5u, 6u}) for (Word mask : {0u, 1u, 2u, 3u, 4u, 0x1fu}) {
        auto s = input(0x1074a650);
        Cpu c(*s);
        c.set({{3, 12}, {4, 65}, {5, 440}, {6, 250}, {7, 3}, {8, 2}, {9, 6}, {10, n}});
        c.put32(stack + 0x38, mask == 3 ? 0 : choices);
        c.put32(stack + 0x3c, mask);
        c.put32(stack + 0x40, mask != 1);
        fill(c, n);
        if (mask == 2) c.put8(choices + 4, 'A');
        compare(*s, owner::choiceGrid, Display{});
    }
}

void tabs() {
    for (Word count : {0u, 1u, 5u, 6u, 7u, 12u, 13u, ~Word{}}) for (unsigned mode = 0; mode < 5; ++mode) {
        auto s = input(0x1074aa90);
        Cpu c(*s);
        const Word id = mode == 3 ? 999 : mode == 2 ? 902 : 901;
        c.set({{3, mode == 4 ? 0u : choices}, {4, count}, {5, id}, {6, upper}, {7, lower}, {8, mode & 1},
               {22, mode == 3 ? 42u : 0u}});
        c.put8(toc - 0x3584, mode & 1);
        c.put16(toc - 0x3582, 0xbcde);
        c.put32(upper, 75);
        c.put32(lower, 500);
        fill(c, 12);
        compare(*s, owner::tabs, Display{count == 0 && mode == 1});
    }
    // Same three tabs and missing ID. Only the caller's r22 changes.
    for (Word incoming : {41u, 42u}) {
        auto s = input(0x1074aa90);
        Cpu c(*s);
        c.set({{3, choices}, {4, 3}, {5, 999}, {6, upper}, {7, lower}, {8, 1}, {22, incoming}});
        fill(c, 3);
        unsigned hits = 0;
        compare(*s, owner::tabs, [&](State& state, Word target, unsigned n) {
            Cpu live(state);
            if (target == 0x10719740 && live.u32(live.sp() + 0x58) == 42) {
                ++hits;
                require(live.r(4) == (incoming == 42 ? 2u : 0x4002u), "Missing tab selection");
                require(live.u32(live.sp() + 0x4c) == (incoming == 42 ? 0x7bc8u : 0x7bd8u), "Tab ink");
            }
            return Display{}(state, target, n);
        });
        require(hits == 2, "Expected action 42 once on each side");
    }
    for (unsigned missing : {6u, 7u}) {
        auto s = input(0x1074aa90);
        Cpu c(*s);
        c.set({{3, choices}, {4, 2}, {5, 901}, {6, upper}, {7, lower}, {8, 1}});
        c.set(missing, 0);
        compare(*s, owner::tabs, Display{});
    }
}

// These malformed inputs stop before returning. Compare the exact
// exception, every call and the partial guest frame separately.
void failure(const State& initial, Rewrite body, Display displayModel, const std::string& expected) {
    auto ref = clone(initial), actual = clone(initial);
    Plan plan{.reply = displayModel};
    Services before(plan), after(plan);
    Effects oldWrites, newWrites;
    const auto original = suite.run(*ref, before, oldWrites, nullptr);
    require(original == expected, "Original " + hex_address(initial.pc) + " expected " + expected
            + " actual " + original + " calls " + std::to_string(before.calls.size()));
    require(suite.run(*actual, after, newWrites, body) == expected, "Different error");
    require(before.calls.size() == after.calls.size(), "Failure call count");
    for (unsigned i = 0; i < before.calls.size(); ++i) {
        const auto& a = before.calls[i];
        const auto& b = after.calls[i];
        require(a.target == b.target && a.back == b.back, "Failure call sequence");
        abi(a.inputs, b.inputs, a.target, true, "Failure arguments");
    }
    memory(*ref, *actual, "Failure frame", true);
    require(writes(oldWrites) == writes(newWrites), "Failure write order");
}

void boundaries() {
    auto s = input(0x1074a650);
    Cpu c(*s);
    c.set({{3, Word(-5)}, {4, 65}, {5, 4}, {6, 250}, {7, 3}, {8, 1}, {9, 6}, {10, 1}});
    c.put32(stack + 0x38, choices);
    fill(c, 1);
    compare(*s, owner::choiceGrid, Display{}); // The right edge is exactly zero.
    failure(*s, owner::choiceGrid, Display{true}, "Unmapped data access at 0x00000000");
    c.set({{7, 0x100}, {10, 3}});
    fill(c, 3);
    compare(*s, owner::choiceGrid, Display{});
    c.set({{7, 4}, {10, 33}});
    c.put32(stack + 0x3c, ~Word{});
    fill(c, 33);
    compare(*s, owner::choiceGrid, Display{}); // The 33rd cell has no selection bit.
    s->pc = 0x1074aa90;
    c.set({{3, choices}, {4, 1}, {5, 901}, {6, upper}, {7, lower}, {8, 1}});
    failure(*s, owner::tabs, Display{true}, "Unmapped data access at 0x00000000");
}

// Replay each generated variation from an independent initialized frame.
void mutations() {
    std::mt19937 random(0x475549);
    for (unsigned n = 0; n < 16; ++n) {
        for (auto entry : owner::entries) {
            auto s = input(entry);
            Cpu c(*s);
            const Word count = 1 + random() % 12;
            const Word index = random() % count;
            fill(c, count);
            c.put16(choices + 212 * index, random());
            c.put16(choices + 212 * index + 2, random());
            c.put32(choices + 212 * index + 204, random());
            c.put32(stack + 0x38, random());
            c.put32(document, text);
            for (unsigned reg = 3; reg <= 10; ++reg) c.set(reg, random());
            switch (entry) {
            case 0x1074a350:
                c.put32(stack + 0x3c, text);
                compare(*s, owner::textPanel, Display{});
                break;
            case 0x1074a500:
                c.put32(stack + 0x3c, document);
                compare(*s, owner::documentPanel, Display{});
                break;
            case 0x1074a650:
                c.set(7, 1 + random() % 6);
                c.set(10, count);
                c.put32(stack + 0x38, choices);
                c.put32(stack + 0x3c, random());
                c.put32(stack + 0x40, random() & 1);
                compare(*s, owner::choiceGrid, Display{});
                break;
            case 0x1074aa90:
                c.set({{3, choices}, {4, count}, {5, 901 + index}, {6, upper}, {7, lower}});
                compare(*s, owner::tabs, Display{});
                break;
            case 0x1074b0a0:
                compare(*s, owner::navigation, Display{});
                break;
            case 0x1074b270:
                compare(*s, owner::arrows, Display{});
                break;
            }
        }
    }
}

// After a failed grid allocation count is positive. The first copy
// necessarily stores to address zero. boundaries() checks that fault.
bool returnsThrough(Word pc) { return pc != 0x1074a718; }

void run() {
    panels();
    controls();
    grids();
    tabs();
    boundaries();
    mutations();
    for (auto entry : owner::entries) {
        const auto& stats = suite.totals.at(entry);
        require(stats.returned && stats.result_control && stats.call_control, "Incomplete controls " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << ", sites " << stats.sites.size()
                  << ", calls " << stats.continuations.size() << "\n";
    }
    check_coverage("Screen builders", suite.totals, gui_utils_shape, reachable, returnsThrough);
}
}
int main() try {
    cm::checks::gui::run();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
