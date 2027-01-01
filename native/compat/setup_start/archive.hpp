#pragma once
#include "launch.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::setup_start {
inline constexpr Word savedKind = 0x16, quickStartKind = 0x17;

// File browser callbacks return 1 for this type and 2 otherwise.
inline void filterArchive(State& s, Port* port, Word entry, Word expected, Word line) {
    Launch call(s, entry, port);
    auto& c = call.c;
    call.save<32>();
    call.spill(31);
    const bool supplied = call.present(c.r(3));
    call.pool = call.load(31, -0x4e18);
    call.spill(30);
    call.message = call.load(30, -0x7ba8);
    call.push(0x70);
    if (!supplied) {
        compat::source_alert(call, call.pool, call.message, {line, 0x40, 0x38, entry + 0x3c}, {13, 23, 36});
        c.put8(call.load(4, -0x7bac), 0);
        c.set(3, 2);
    } else {
        call.owned<try_modern_zipdir>(0x107481d0, entry + 0x84);
        const auto kind = call.keep(4, c.r(3) & 0xff);
        const auto matches = kind == expected;
        // Only an exact match shifts a negative mask with discarded bits.
        call.carry(matches ? Word(-1) : 0, 31);
        c.set(3, matches ? 1 : 2);
    }
    call.restore<30>(0x70);
}
inline void savedGameFilter(State& s, Port* port) { filterArchive(s, port, 0x10355820, savedKind, 0x34dd); }
inline void quickStartFilter(State& s, Port* port) { filterArchive(s, port, 0x103558e0, quickStartKind, 0x34f8); }

struct SetupFlags : Launch {
    using Launch::Launch;
    Word running{}, limited{}, years{};
    Word handle() const { return c.sp() + 0x38; }
    void close(Word back) {
        c.set(3, handle());
        owned<try_modern_zipdir>(0x10747900, back);
    }
    template<bool Writing> bool transfer(Word address, Word back) {
        c.set({{3, address}, {4, 1}, {5, 1}});
        owned<try_modern_zipdir>(Writing ? 0x10747cc0 : 0x10747a80, back);
        c.compare(0, std::int32_t(c.r(3)), 1);
        return c.r(3) == 1;
    }
    template<bool Writing> void member(bool supplied) {
        constexpr Word firstError = Writing ? 0x35a7 : 0x35d2;
        constexpr Word start = Writing ? 0x10355d60 : 0x10355f70;
        if (!supplied) {
            alert({firstError, 0xbc, 0x54, start + 0x44}, running);
            return;
        }
        c.set({{4, pool + 0x267d}, {5, Writing}, {6, savedKind}, {7, 4}});
        owned<try_modern_zipdir>(0x107475b0, start + 0x94);
        const auto file = keep(6, c.r(3));
        record(file);
        c.put32(handle(), file);
        if (!file) {
            alert({firstError + 8, 0x9c, 0x4c, start + 0xb8}, running);
            return;
        }
        if constexpr (Writing) limited = c.toc(-0x7a68);
        if (!transfer<Writing>(limited, start + 0x104)) {
            alert({firstError + 14, 0x7c, 0x44, start + 0x124}, running);
            close(start + 0x164);
            return;
        }
        if constexpr (Writing) years = c.toc(-0x7990);
        c.set(6, c.u32(handle()));
        if (!transfer<Writing>(years, start + 0x17c)) {
            alert({firstError + 20, 0x5c, 0x3c, start + 0x19c}, running);
            close(start + 0x1dc);
            return;
        }
        if constexpr (!Writing) {
            // A successful load forces the contract limit to five years
            // only when the saved switch is exactly one.
            const auto enabled = c.u8(limited);
            c.compare(0, enabled, 1);
            if (enabled == 1) c.put8(years, 5);
        }
        close(Writing ? 0x10355f48 : 0x1035616c);
    }
    template<bool Writing> void run() {
        constexpr auto frame = Writing ? 0xf0 : 0x100;
        save<Writing ? 32 : 27>();
        if constexpr (Writing) spill(31);
        const bool supplied = present(c.r(3));
        if constexpr (Writing) {
            pool = load(31, -0x4e18);
            spill(30);
            message = load(30, -0x7ba8);
            spill(29);
            running = load(29, -0x7bac);
        } else {
            years = load(27, -0x7990);
            limited = load(28, -0x7a68);
            running = load(29, -0x7bac);
            message = load(30, -0x7ba8);
            pool = load(31, -0x4e18);
        }
        push(frame);
        member<Writing>(supplied);
        restore<Writing ? 29 : 27>(frame);
    }
};
inline void writeSetupFlags(State& s, Port* port) { SetupFlags(s, 0x10355d60, port).run<true>(); }
inline void readSetupFlags(State& s, Port* port) { SetupFlags(s, 0x10355f70, port).run<false>(); }
} // namespace cm::aot::setup_start
