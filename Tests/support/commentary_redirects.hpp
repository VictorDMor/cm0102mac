#pragma once
#include "commentary_text_cases.hpp"

namespace cm::checks::commentary::expansion {

// Continue through the shipping pages, keeping the same external services
// that the isolated reference used. A computed branch does not link.
struct RedirectProbe {
    inline static SemanticDependencyDispatch* port = nullptr;
    RoutineChecker select{[](Word) { return false; }, 0, 0};

    explicit RedirectProbe(SemanticDependencyDispatch& services) {
        require(!dispatch_probe && !port && !routine_checker, "Nested continuation probe");
        port = &services;
        routine_checker = &select;
        dispatch_probe = [](State& s) {
            if (s.pc >= live_entry && s.pc < 0x10204710) return false;
            port->call(s, s.pc, s.r<4>(4128));
            return true;
        };
    }
    ~RedirectProbe() {
        dispatch_probe = nullptr;
        routine_checker = nullptr;
        port = nullptr;
    }
};

inline void redirects(bool live) {
    constexpr auto slot = table + 4 * ('D' - 'C');
    auto swapped = prepare(live, "<D>");
    swapped->memory.write<4>(slot, swapped->memory.read<4>(table + 4 * ('T' - 'C')));
    auto changed = check(*swapped);
    require(contents(changed->memory, buffer) == "Away", "Ignored changed token destination");
    // Both a direct return and an internal continuation that calls a
    // service must use the current frame without replaying earlier calls.
    const Word epilogue = live ? 0x102036dc : 0x102046f0;
    const Word with_call = live ? 0x10203678 : 0x10203fa0;
    for (const auto pc : {epilogue, with_call}) {
        auto s = prepare(live, "<D>");
        s->memory.write<4>(slot, pc);
        bool resumed = false;
        const auto resume = [&](State& state, SemanticDependencyDispatch& services, Word start, Word stop) {
            require(!resumed && start == pc && state.r<4>(guest::reg::ctr) == pc, "Wrong token transfer");
            resumed = true;
            RedirectProbe probe(services);
            run_until(state, stop);
        };
        compare(*s, expander(live), {.reply = ReplyText{}, .mutation = true, .on_resume = resume});
        require(resumed, "Missing token transfer");
    }
}


// Move only the relevant cursor across the boundary. The next read
// or fault must stay in the native loop with its signed address.
inline void wrapping_indices(bool live) {
    const auto position = live ? 31 : 30;
    const auto output = live ? line_buffer : buffer;
    const auto suffix = live ? stack - 0x20d0 + 0x8fc : stack - 0x18f0 + 0x8f8;
    const auto verify = [live](std::string_view value, Change read, Change write, bool fault = false) {
        auto s = prepare(live, value);
        const auto unexpected = [](State&, SemanticDependencyDispatch&, Word, Word) {
            throw std::logic_error("Signed text index escaped to generated code");
        };
        auto actual = compare(*s, expander(live), {.reply = ReplyText{}, .change = read, .fault = fault,
                                                  .on_write = write, .on_resume = unexpected});
        require(actual->executed >= 0x8000, "Missing signed cursor budget poll");
    };
    const auto jump = [](unsigned reg, Word address, unsigned skip, Word index) {
        return [=](State& state, Effects& log, Word at, unsigned n) mutable {
            if (at == address && n == 1 && !log.mutated) {
                if (skip) { --skip; return; }
                log.mutated = true;
                state.wr<4>(4 * reg, index);
            }
        };
    };
    verify("a", {}, jump(position, output, 0, 0x7fff));
    for (auto value : {"<D>", "{value}"}) verify(value, jump(position, text, 1, 0x7fff), {});
    for (auto tag : {"<P1x>", "<P2x>", "<T2x>", "<C2x>", "<F2x>"}) {
        const auto base = tag[1] == 'F' ? 4 : 3;
        verify(tag, jump(base + 1, text + 3, 0, 0x7fff), {});
        verify(std::string(tag) + "{a}", {}, jump(base + 4, suffix, 1, 0x8000), true);
    }
    for (auto tag : {"<P1C>", "<P2C>", "<TC>"}) verify(tag, {}, jump(17, output, 0, 0x8000), live);
}
} // namespace cm::checks::commentary::expansion
