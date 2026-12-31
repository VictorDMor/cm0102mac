#pragma once
#include "launch.hpp"
#include "date_adapter.hpp"
#include "formatted_input_adapter.hpp"
#include "rng_core_adapter.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::setup_start {
// Enter the start screen with the preferences request inverted.
// A refused history push leaves the previous entry untouched.
inline void openStartScreen(State& s, Port* port) {
    Launch call(s, 0x103344c0, port);
    auto& c = call.c;
    call.save<32>();
    call.spill(31);
    const auto manager = call.manager.base = call.load(31, -0x7bb0);
    call.push(0x40);
    c.set({{3, manager}, {4, 0}, {5, c.toc(-0x4e2c)}, {6, c.toc(-0x4e30)}, {7, 0}, {8, 0}, {9, 0}});
    call.owned<try_modern_screen_manager>(0x1073e350, 0x103344f4);
    if (call.flag(c.r(3))) {
        const auto preferences = c.u32(c.toc(-0x7ac8));
        const auto request = !call.flag(c.u8(preferences + 0x12b));
        call.history(0, request, request ? 0x10334524 : 0x1033453c);
    }
    call.restore<31>(0x40);
}

struct Boot : Launch {
    using Launch::Launch;
    Word options{}, initialSeed{}, diskError{}, memoryError{}, loading{}, host{}, creating{};

    void seed(Word value, Word back) {
        auto& s = c.s;
        c.set(3, value);
        service<0x107474a0, try_modern_rng_core, rng_core_entries>(
            back, s.rng_original, s.rng_entry_original, s.rng_original_resume, s.rng_observer);
    }
    void startupOptions() {
        owned<try_modern_utils>(0x10746a30, 0x10334394);
        c.put32(initialSeed, c.r(3));
        const auto position = invoke<0x1077dda0>(0x103343a4, {options, pool + 0x2a});
        if (!present(position)) {
            seed(0, 0x103343ec);
        } else {
            auto& s = c.s;
            const auto argument = c.sp() + 0x38;
            c.set({{3, position + 5}, {4, pool + 0x30}, {5, argument}});
            service<0x1077dad0, try_modern_formatted_input, formatted_input_entries>(
                0x103343bc, s.formatted_input_original, s.formatted_input_entry_original,
                s.formatted_input_original_resume, s.formatted_input_observer);
            if (c.r(3) == 1) {
                seed(c.u32(argument), 0x103343cc);
                c.put32(initialSeed, c.u32(argument));
            } else {
                seed(0, 0x103343e0);
            }
        }
        c.put8(load(5, -0x4e1c), 0);
        if (present(invoke<0x1077dda0>(0x10334404, {options, pool + 0x33}))) c.put8(c.r(2) - 0x38b8, 0);
    }
    void initialize() {
        c.set(3, pool + 2);
        owned<try_modern_utils>(0x107460c0, 0x103342f0);
        c.set(4, c.sp() + 0x64);
        owned<try_modern_utils>(0x10746300, 0x103342f8);
        if (!flag(c.r(3))) {
            compat::source_alert(*this, pool, message, {409, 0x44, 0x3c, 0x10334318}, {13, 23, 36});
            const auto running = c.toc(-0x7bac);
            c.put8(running, 0);
            invoke<0x1076f7d0>(0x1033435c, {Word(-1), running});
        }
        c.set({{3, c.toc(-0x7b80)}, {4, 1}, {5, 0}, {6, 2001}, {7, Word(-1)}});
        owned<try_modern_date>(0x107158a0, 0x10334374);
        c.set({{4, 0xfffc0000}, {5, c.toc(-0x79ec)}, {6, 0}, {3, c.toc(-0x7b74)}});
        c.put8(c.r(5), 0);
        c.put32(c.r(3), 0xfffc1fba);
        startupOptions();
        invoke<0x102d5b30>(0x10334420, {0x80, 0});
        invoke<0x102d5b30>(0x1033442c, {0x400, 0});
    }
    void run() {
        save<22>();
        pool = load(31, -0x4e18);
        memoryError = load(23, -0x63d0);
        diskError = load(24, -0x63cc);
        manager.base = load(25, -0x7bb0);
        host = load(26, -0x62b0);
        loading = load(27, -0x62ac);
        creating = load(28, -0x743c);
        options = load(29, -0x7410);
        initialSeed = load(30, -0x7450);
        message = load(22, -0x7ba8);
        push(0x190);
        initialize();

        // A warning restarts the menu, preserving the initial date and
        // random stream. Tear down the failed world before clearing flags.
        keep(29, 0);
        for (;;) {
            c.put8(creating, 0);
            c.put8(loading, 0);
            c.put8(host, 0);
            invoke<0x103344c0>(0x10334444);
            c.set(3, manager.base);
            owned<try_modern_screen_manager>(0x1073c730, 0x1033444c);
            if (!flag(c.u8(diskError)) && !flag(c.u8(memoryError))) break;
            invoke<0x1034dea0>(0x1033446c, {1});
            c.put8(diskError, 0);
            c.put8(memoryError, 0);
        }
        c.put8(c.toc(-0x745c), 1);
        c.set({{3, manager.base}, {4, c.toc(-0x4e20)}, {5, c.toc(-0x4e24)}, {6, 0}, {7, 0},
               {8, 0}, {9, c.toc(-0x4e28)}, {10, 5}});
        owned<try_modern_screen_manager>(0x1073e990, 0x103344a8);
        finish<22>(0x190, 1);
    }
};
inline void startSetup(State& s, Port* port) { Boot(s, 0x103342b0, port).run(); }
} // namespace cm::aot::setup_start
