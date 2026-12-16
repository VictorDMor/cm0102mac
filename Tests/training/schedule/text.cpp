#include "services.hpp"
#include "compat/training/schedule/text.hpp"

namespace cm::checks::schedule {
namespace {
namespace owner = cm::aot::training::schedule;
constexpr Word local = stack - 0xb0 + 0x38;
Word text(State& s, Word target, unsigned i) {
    guest::Cpu c(s);
    const auto out = c.r(3);
    switch (target) {
    case phrase:
        require(c.r(5) == pool + 0x2b, "translation selector");
        for (Word j = 0; j < 16; ++j) c.put8(out + j, 0x41 + j);
        c.put8(out + 16, 0);
        return 0;
    case length:
        require(out == local, "length input");
        return c.u8(out) ? 16 : 0;
    case clear:
        require(c.r(4) == 0 && c.r(5) == 12, "name clearing");
        for (Word j = 0; j < 12; ++j) c.put8(out + j, 0);
        return out;
    case copy_name:
        require(c.r(4) == local && c.r(5) == 11 && c.u8(out + 11) == 0, "name limit");
        for (Word j = 0; j < 11; ++j) c.put8(out + j, c.u8(local + j));
        return out;
    default:
        return dialog(s, target, i);
    }
}
void names() {
    constexpr auto run = owner::default_name;
    auto s = input(name);
    guest::Cpu c(*s);
    for (unsigned i = 0; i < 11; ++i) c.put8(local + i, 0x88 + i);
    for (int type = -128; type < 128; ++type) {
        c.put8(plan + 0x15, type);
        const std::unique_ptr<State> out = suite.compare(*s, run, {.reply = text, .mutation = true});
        if (type == 8) {
            require(out->memory.copy_out(plan + 9, 12) == s->memory.copy_out(plan + 9, 12), "custom name overwritten");
        } else {
            const Word start = type >= -1 && type <= 7 ? 0x41 : 0x88;
            require(out->memory.read<1>(plan + 9) == start && out->memory.read<1>(plan + 19) == start + 10 &&
                        !out->memory.read<1>(plan + 20),
                    "translated or stale name");
        }
        if (type >= -1 && type <= 7) interrupt_calls(*s, run, text, 4);
    }
    c.set(3, end - 0x15);
    suite.compare(*s, run, {.fault = true});
    suite.report(name, 88, {phrase, length, clear, copy_name});
}
template <bool Level> void labels() {
    constexpr auto run = owner::describe<Level>;
    constexpr Word entry = Level ? level_name : area_name;
    auto s = input(entry);
    guest::Cpu c(*s);
    c.put8(running + 1, 1);
    c.set(4, buffer);
    for (int capacity : {-1, 19, 20, 21}) {
        c.set(5, Word(capacity));
        for (int value = -128; value < 128; ++value) {
            if (capacity != 20 && value != -1 && value != 0 && value != 50) continue;
            const bool known =
                Level ? value == 0 || value == 10 || value == 25 || value == 50 : value >= 0 && value <= 4;
            const bool valid = known && capacity >= 20;
            c.set(3, Word(0x7100 + value));
            const std::unique_ptr<State> out = suite.compare(*s, run, {.reply = text, .mutation = true});
            require(out->r<4>(12) == valid && out->memory.read<1>(running) == valid &&
                        out->memory.read<1>(running + 1) == 1,
                    "description result or cached stop address");
            if (!valid) {
                const Word line = capacity < 20 ? (Level ? 0x26b : 0x235) : (Level ? 0x286 : 0x255);
                require(out->memory.read<4>(messages) == line, "description assertion");
            }
            if ((capacity == 20 && (known || value == 5)) || (capacity == 19 && value == 0))
                interrupt_calls(*s, run, text, valid ? 1 : 4);
        }
    }
    // A successful translation still has to reload its caller's frame.
    // The translation result itself does not become the status.
    c.set({{3, 0}, {4, buffer}, {5, 20}});
    const std::unique_ptr<State> restored = suite.compare(*s, run, {.reply = [](State& state, Word target, unsigned n) {
        text(state, target, n);
        guest::Cpu(state).put32(stack - 12, 0x1579aace);
        return 0x1234u;
    }});
    require(restored->r<4>(12) == 1 && restored->r<4>(29 * 4) == 0x1579aace, "description return frame");
    c.set({{3, 0}, {4, end - 5}, {5, 20}});
    suite.compare(*s, run, {.reply = text, .fault = true});
    c.set(5, 19);
    c.put32(toc - 0x7bac, end);
    suite.compare(*s, run, {.reply = text, .fault = true});
    suite.report(entry, Level ? 92 : 99, {phrase, split, source, format, alert});
}
} // namespace
void check_text() {
    names();
    labels<false>();
    labels<true>();
}
} // namespace cm::checks::schedule
