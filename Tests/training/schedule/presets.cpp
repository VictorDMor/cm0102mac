#include "fixture.hpp"
#include "compat/training/schedule/presets.hpp"

namespace cm::checks::schedule {
namespace {
namespace owner = cm::aot::training::schedule;
void construction() {
    auto s = input(constructor);
    auto init = [](State& state, Word target, unsigned) -> Word {
        guest::Cpu c(state);
        require(target == 0x103df0a0 && c.r(3) == c.r(31) + 24, "detail constructor");
        c.put32(c.r(3), 0x89abcdef);
        c.put8(c.r(31) + 0x2d, 0x55);
        return 0;
    };
    suite.compare(*s, owner::construct, {.reply = init, .mutation = true, .repeat_unobserved = true});
    suite.compare(*s, owner::construct, {.stop_at = 1});
    for (auto offset : {0x28, 0x2c, 0x2d, 0x94, 0x95}) {
        guest::Cpu(*s).set(3, end - offset);
        suite.compare(*s, owner::construct, {.reply = reply, .fault = true});
    }
    suite.report(constructor, 23, {0x103df0a0});
}
void selection() {
    auto state = input(preset);
    guest::Cpu c(*state);
    for (int n = -128; n < 128; ++n) {
        c.set({{4, Word(0x47100 - n)}, {5, Word(0x2500 + n)}});
        auto out =
            suite.compare(*state, owner::set_preset, {.mutation = true, .repeat_unobserved = (n >= -1 && n <= 8)});
        require(out->memory.read<4>(plan) == Word(std::int8_t(-n)) &&
                    out->memory.read<1>(plan + 0x15) == std::uint8_t(n),
                "slot/type narrowing");
        if (n < 0 || n > 7)
            require(out->memory.copy_out(plan + 4, 5) == state->memory.copy_out(plan + 4, 5),
                    "unknown preset changed levels");
    }
    for (Word index = 0; index < jumps.size(); ++index) {
        c.set(5, index);
        for (auto destination : jumps) {
            c.put32(table + 4 * index, destination);
            suite.compare(*state, owner::set_preset, {.mutation = true});
        }
        c.put32(table + 4 * index, jumps[index]);
        require(suite.totals.at(preset).edges.contains({0x103d5f98, jumps[index]}), "missing preset dispatch");
    }
    // A patched jump can also resume in the middle of a generated body.
    for (auto pc : {0x103d5fb4, 0x103d6008, 0x103d607c}) {
        c.put32(table + 28, pc);
        suite.compare(*state, owner::set_preset, {.mutation = true});
    }
    suite.compare(*state, owner::set_preset, {.change = [](State& s, Effects& e, Word at, unsigned) {
        if (at == toc - 0x4c64 && !e.mutated) {
            e.mutated = true;
            guest::Cpu(s).put32(table + 28, jumps[1]);
        }
    }});
    c.put32(toc - 0x4c64, end);
    suite.compare(*state, owner::set_preset, {.fault = true});
    c.set(3, end - 0x15);
    suite.compare(*state, owner::set_preset, {.fault = true});
    c.set(3, end);
    suite.compare(*state, owner::set_preset, {.fault = true});
    suite.report(preset, 78, {});
}
void intensities() {
    for (bool write : {false, true}) {
        const Word entry = write ? write_level : read_level;
        const auto run = write ? owner::set_level : owner::get_level;
        auto s = input(entry);
        guest::Cpu c(*s);
        for (int index = -128; index < 128; ++index) {
            c.set({{4, Word(0x33100 + index)}, {5, Word(0x417f - index)}});
            c.put8(plan + 4 + index, index);
            const auto out = suite.compare(*s, run, {.mutation = true, .repeat_unobserved = index == -1});
            if (write)
                require(!out->memory.read<1>(plan + 0x94) &&
                            out->memory.read<1>(plan + 4 + index) == std::uint8_t(0x7f - index),
                        "signed write");
            else
                require(out->r<4>(12) == std::uint8_t(index), "unsigned read");
        }
        c.set({{3, end - 4}, {4, 0}});
        suite.compare(*s, run, {.fault = true});
        if (write) {
            c.set(3, end - 0x94);
            suite.compare(*s, run, {.fault = true});
        }
        suite.report(entry, write ? 6 : 4, {});
    }
}

template <bool Side> void requests() {
    constexpr auto run = owner::set_position<Side>;
    const auto entry = Side ? side : position;
    auto s = input(entry);
    guest::Cpu c(*s);
    for (auto old : {0, 1, 0x207f, 0x4a80, 0x8000, 0xb57f, 0xffff})
        for (auto request : {0, 0x7f, 0x80, 0x2000, 0x4000, 0x8000, 0x1ffff}) {
            c.set(4, request);
            c.put16(plan + 0x16, old);
            suite.compare(*s, run, {.mutation = true});
        }
    c.set(4, 0x80);
    suite.compare(*s, run, {.on_write = [](State& state, Effects& e, Word at, unsigned) {
        if (at == plan + 0x16 && !e.mutated) {
            e.mutated = true;
            guest::Cpu(state).put16(at, 0x4321);
        }
    }});
    for (auto offset : {0x16, 0x94}) {
        c.set(3, end - offset);
        suite.compare(*s, run, {.fault = true});
    }
    suite.report(entry, 12, {});
}
} // namespace

void check_presets() {
    construction();
    selection();
    intensities();
    requests<false>();
    requests<true>();
}
} // namespace cm::checks::schedule
