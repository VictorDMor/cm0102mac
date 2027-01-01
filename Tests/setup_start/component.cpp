#include "compat/setup_start/team.hpp"
#include "compat/setup_start/confirmation.hpp"
#include "compat/setup_start/control.hpp"
#include "compat/setup_start/control_events.hpp"
#include "compat/setup_start/manager_rows.hpp"
#include "compat/setup_start/manager_assignment.hpp"
#include "compat/setup_start/fame_events.hpp"
#include "compat/setup_start/fame_rows.hpp"
#include "compat/setup_start/warnings.hpp"
#include "compat/setup_start/boot.hpp"
#include "compat/setup_start/archive.hpp"
#include "compat/setup_start/regions.hpp"
#include "compat/setup_start/divisions.hpp"
#include "compat/setup_start/draw.hpp"
#include "compat/setup_start/automatic.hpp"
#include "compat/setup_start/club_defaults.hpp"
#include "compat/setup_start/release.hpp"
#include "compat/setup_start/create_world.hpp"
#include "compat/setup_start/load_world.hpp"
#include "compat/setup_start/save_world.hpp"
#include "compat/setup_start/network_host.hpp"
#include "compat/setup_start/network_games.hpp"
#include "compat/setup_start/network_session.hpp"
#include "compat/setup_start/appointment.hpp"
#include "compat/setup_start/nationality.hpp"
#include "compat/setup_start/identity_form.hpp"
#include "compat/setup_start/season.hpp"
#include "compat/setup_start/league_screen.hpp"
#include "compat/setup_start/league_events.hpp"
#include "compat/setup_start/new_game.hpp"
#include "compat/setup_start/builder.hpp"
#include "compat/setup_start/handler.hpp"
#include "compat/setup_start/preference_events.hpp"
#include "compat/setup_start/preference_screen.hpp"
#include "support/return_comparison.hpp"
#include <limits>
#include <random>

namespace cm::aot {
bool setup_start_reference(State&, std::uint32_t, bool);
void setup_start_step(State&, std::uint32_t pc) {
    cm::checks::isolated::step(pc);
}
} // namespace cm::aot
namespace cm::checks::isolated {
Shape setup_start_shape(Word);
}
namespace cm::checks::start_checks {
using namespace cm::checks::isolated;
using guest::Cpu;
Suite<setup_start_reference> suite("SETUP.CPP start screen");
constexpr Word command = 0x103417b0, manager = fixture + 0x10000, dialog = fixture + 0x20000,
               preferences = fixture + 0x9000, pool = fixture + 0xb000, path = fixture + 0xa000,
               options = fixture + 0xa200;
constexpr Word cell(int offset) {
    return fixture + 0x8000 + offset;
}
void storeText(Cpu& c, Word address, std::string_view value) {
    for (unsigned char ch : value)
        c.put8(address++, ch);
    c.put8(address, 0);
}
std::string readText(Cpu& c, Word address) {
    std::string value;
    while (const auto b = c.u8(address++)) {
        require(value.size() < 128, "Missing terminator");
        value += char(b);
    }
    return value;
}
auto input(Word entry, Word seed) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x10000);
    s->memory.map(stack - 0x2000, 0x2200);
    s->memory.map(toc - 0x8000, 0x8000);
    s->memory.map(manager, 0x3000);
    s->memory.map(manager + 0x258000, 0x1000);
    s->memory.map(dialog + 0xba000, 0x2000);
    s->budget = 100000;
    s->pc = entry;
    Cpu c(*s);
    for (Word i = 0; i < 32; ++i)
        c.set(i, seed + i * 0x11111111u);
    c.set({{1, stack}, {2, toc}, {3, Word(-1)}});
    c.set_lr(return_sentinel);
    for (int slot :
         {-0x7ac8, -0x743c, -0x745c, -0x7ba8, -0x7bac, -0x4e24, -0x4e20, -0x4ed4, -0x4ed8, -0x4edc, -0x4ee0,
          -0x63cc, -0x63d0, -0x63c0, -0x62ac, -0x63c4, -0x4e34, -0x4e38, -0x7a80, -0x7bc8, -0x7bb8})
        c.put32(toc + slot, cell(slot));
    // The Mac path splitter initializes four buffers from static zero arrays.
    for (int slot : {-0x3e78, -0x3e7c, -0x3e80, -0x3e84})
        c.put32(toc + slot, fixture + 0xe000);
    c.put32(toc - 0x7bb0, manager);
    c.put32(toc - 0x4e18, pool);
    c.put32(toc - 0x7410, options);
    c.put32(cell(-0x7ac8), preferences);
    c.put8(cell(-0x7bac), 1);
    c.put8(cell(-0x63c0), 1);
    c.put8(cell(-0x745c), seed);
    c.put16(cell(-0x7a80), seed);
    c.put16(cell(-0x7bc8), seed >> 16);
    c.put16(manager + 0x2c58, 1);
    c.put32(manager + 0x2c0 + 0x24, dialog);
    c.put32(manager + 0x2581a0, 5);
    c.put32(manager + 0x2581a4, path);
    storeText(c, pool + 0x10a5, "-load");
    storeText(c, pool + 0x142, ".sav");
    storeText(c, pool + 0x13d, ".qst");
    storeText(c, path, "Test.sav");
    return s;
}

enum class Load { complete, firstError, secondError, fatal, notReady, stop };
constexpr Word seed = 0x53435231;
void scenario(Cpu& c, Load flow) {
    c.put8(cell(-0x63cc), flow == Load::firstError);
    c.put8(cell(-0x63d0), flow == Load::secondError);
}
Word common(Cpu& c, Word target, Load flow, bool append) {
    switch (target) {
    case 0x10739890:
    case 0x1077dda0:
        // Use the game's path splitter and substring lookup on both sides.
        run_until(c.s, c.lr());
        return c.r(3);
    case 0x1013feb0:
        require(c.r(3) == preferences, "Settings pointer");
        return 0;
    case 0x10346bc0:
        require(c.u32(manager + 0x2581a0) == 0 && c.u32(manager + 0x2581a4) == 0, "Pending path not consumed");
        return flow == Load::firstError || flow == Load::secondError || flow == Load::fatal ? 0x100 : 0x1ff;
    case 0x1073e4b0:
        return append ? 0xff : 0x100;
    case 0x1073f1e0:
        require(c.r(3) == manager && c.r(4) < 5, "History target");
        return 1;
    case 0x103556e0:
        return flow == Load::notReady ? 0 : 0x100;
    case 0x10354eb0:
        return flow == Load::stop ? 0x100 : 0xff;
    // Returning here exercises the defensive continuation. Separate cases stop on exit.
    case 0x1076f7d0:
        require(c.u8(cell(-0x7bac)) == 0, "Exit before stopping");
        return 0;
    case 0x10768810:
    case 0x1077b720:
    case 0x10769b60:
    case 0x10339920:
        return 0;
    default:
        throw std::runtime_error("Unexpected call " + hex_address(target));
    }
}
void commandCase(std::string line, std::string expected, Load flow, bool append, Word mutation, unsigned stop = 0,
                 bool recognized = false) {
    auto s = input(command, mutation);
    Cpu c(*s);
    scenario(c, flow);
    storeText(c, options, line);
    unsigned attempts = 0;
    const Reply services = [=, &attempts](State& state, Word target, unsigned) -> Word {
        if (target == 0x10346bc0) ++attempts;
        Cpu cpu(state);
        if (target == 0x10739890 && cpu.r(3) != pool + 13) {
            require(readText(cpu, cpu.r(3)) == expected, "Parsed argument");
            require(cpu.u8(options + Word(line.find("-load"))) == '+', "Option consumption");
        }
        return common(cpu, target, flow, append);
    };
    try {
        check_return(suite, *s, setup_start::loadCommand, services, stop);
        require(attempts == (recognized ? 2u : 0u), "Unexpected load attempts " + std::to_string(attempts));
    } catch (const std::exception& e) {
        throw std::runtime_error(line + " " + std::to_string(unsigned(flow)) + " " + e.what());
    }
}
void commands() {
    for (auto arg : {"", "-other", "-load", "-load   ", "-load \"\""})
        commandCase(arg, "", Load::complete, false, seed);
    commandCase("-load abc.tmp next", "abc.tmp", Load::complete, true, seed);
    commandCase("-load \"bad.tmp", "bad.tmp", Load::complete, false, seed);
    std::mt19937 random(seed);
    for (bool quick : {false, true}) {
        const std::string file = quick ? "Example.qst" : "Test File.sav";
        const auto line = quick ? "-load   " + file : "cmd -load \"" + file + "\" rest";
        for (auto flow :
             {Load::complete, Load::firstError, Load::secondError, Load::fatal, Load::notReady, Load::stop})
            for (bool append : {false, true})
                commandCase(line, file, flow, append, random(), 0, true);
    }
    // The extension check is a case-sensitive substring search.
    commandCase("-load Test.SAV", "Test.SAV", Load::complete, true, seed);
    commandCase("-load Test.savx", "Test.savx", Load::complete, true, seed, 0, true);
    commandCase("-load Test.qst2", "Test.qst2", Load::complete, true, seed, 0, true);
    commandCase("-load Test.sav", "Test.sav", Load::complete, true, seed, 1);
    // Also stop on fatal_exit, which does not normally return.
    commandCase("-load Test.sav", "Test.sav", Load::fatal, true, seed, 11, true);
}
struct Event {
    int action = 0;
    Word index = Word(-1), pending = 0;
    Load flow = Load::complete;
    bool cancel = false, failed = false, connected = false;
    Word history = 0, launch = 0, menu = 0;
    unsigned config = 0;
};
void eventCase(Event e, Word mutation = seed, unsigned stop = 0) {
    auto s = input(0x10334940, mutation);
    Cpu c(*s);
    scenario(c, e.flow);
    c.set(3, e.index);
    c.put8(manager + 0x2c5f, e.pending != 0);
    c.put32(manager + 0x2581a0, e.pending);
    c.put32(manager + 0x2581a4, e.cancel ? 0 : path);
    if (std::int16_t(e.index) >= 0)
        c.put32(dialog + 0xba86c + Word(std::int16_t(e.index)) * 0x17c,
                (mutation & 0xffff0000) | std::uint16_t(e.action));
    c.put16(manager + 0x25819e, e.action);
    const Reply services = [=](State& state, Word target, unsigned) -> Word {
        Cpu cpu(state);
        switch (target) {
        case 0x1073ef70:
            return e.history;
        case 0x103417b0:
            return e.launch;
        case 0x10739d60:
            return (e.config & (cpu.r(3) == pool + 0xcd ? 1 : 2)) ? 0x1ff : 0x100;
        case 0x10341cb0:
        case 0x10341f50:
            return !e.failed;
        case 0x1076f7d0:
            if (cpu.r(3) == 0) return 0;
            break;
        case 0x10773610:
        case 0x10776690:
            require(cpu.r(3) == path && !e.cancel, "File argument");
            return target == 0x10776690 && e.failed ? Word(-1) : 0;
        case 0x1073f450:
            return e.connected;
        case 0x10340d40:
        case 0x103410b0:
            require(cpu.r(3) == (e.pending == 5), "Error mode");
            return 0;
        case 0x10355d30:
            return cpu.r(3) ? mutation : mutation >> 16;
        case 0x10727890:
        case 0x1077dbf0:
            return cpu.r(3);
        case 0x10746280:
            return path;
        case 0x100edf20:
            require(cpu.u32(cpu.sp() + 0x3c) == Word(e.action + 2) && cpu.u32(cpu.sp() + 0x4c) == 1,
                    "File dialog mode");
            require(cpu.r(5) == (e.action == 4 ? 2u : 0u) && cpu.r(8) == (e.action == 3 ? preferences + 0x10c : 0),
                    "File dialog arguments");
            return 1;
        case 0x102a54b0:
            return e.menu;
        case 0x102a83a0:
            return mutation;
        case 0x1033ce70:
        case 0x10335330:
        case 0x10337850:
        case 0x10338a90:
        case 0x1033fc60:
        case 0x105e9a40:
        case 0x1062c300:
        case 0x10355cf0:
        case 0x100f05a0:
        case 0x1073f4e0:
            return mutation;
        }
        return common(cpu, target, e.flow, true);
    };
    try {
        check_return(suite, *s, setup_start::handleEvent, services, stop);
    } catch (const std::exception& ex) {
        throw std::runtime_error("event " + std::to_string(e.action) + " index " + hex_address(e.index) +
                                 " pending " + std::to_string(e.pending) + " seed " + hex_address(mutation) + " " +
                                 ex.what());
    }
}
void events() {
    eventCase({.history = 1});
    eventCase({.launch = 0x1234fffc});
    for (unsigned mode : {1, 2, 3})
        for (bool failed : {false, true})
            eventCase({.failed = failed, .config = mode});
    for (Word pending : {4, 5}) {
        for (auto flow :
             {Load::complete, Load::firstError, Load::secondError, Load::fatal, Load::notReady, Load::stop})
            eventCase({.pending = pending, .flow = flow});
        eventCase({.pending = pending, .cancel = true});
    }
    eventCase({.pending = 6});
    eventCase({.pending = 6, .failed = true});
    eventCase({.pending = 6, .cancel = true});
    eventCase({.pending = 7});
    std::mt19937 random(seed);
    for (int choice : {-3, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10}) {
        for (Word index : {Word(-1), Word(0), Word(0x10002)})
            eventCase({.action = choice, .index = index}, random());
    }
    eventCase({.action = 5, .connected = true});
    eventCase({.menu = 0x1234});
    eventCase({}, 0);
    eventCase({}, 0x80000000);
    eventCase({}, seed, 2);
    eventCase({.config = 1}, seed, 6);
    eventCase({.pending = 5, .flow = Load::fatal}, seed, 13);
}

void appearance() {
    std::mt19937 random(seed);
    for (Word arg : {0u, 1u, 0x80u, 0xffu, 0x100u, 0x80000000u, 0xabcdef01u, Word(-1)}) {
        auto s = input(0x10355d30, random());
        Cpu c(*s);
        c.set(3, arg);
        c.put32(toc - 0x7a74, cell(-0x7a74));
        c.put16(cell(-0x7a74), random());
        check_return(suite, *s, setup_start::screenColour, {});
    }
    for (unsigned n = 0; n <= 8; ++n) {
        auto s = input(0x10355cf0, random());
        const auto buffer = fixture + 0x9000 + n * 16;
        Cpu(*s).put32(toc - 0x4efc, buffer);
        check_return(
            suite, *s, setup_start::screenBackground,
            [&](State& state, Word target, unsigned i) {
                Cpu cpu(state);
                require(i == 1 && target == 0x10727890 && cpu.r(3) == buffer && cpu.r(4) == pool + 0x2660 &&
                            cpu.sp() == stack - 0x40,
                        "Background format arguments");
                storeText(cpu, buffer, "background");
                return buffer + 10;
            },
            n == 0 ? 1 : 0);
    }
}

// The two directory lookups return status bytes. Availability of a quick
// start, a saved game and the network are independent.
void buildCase(Word mask, Word mutation, unsigned stop = 0) {
    auto s = input(0x10334550, mutation);
    Cpu c(*s);
    constexpr Word top = stack - 0x1b40, rows = top + 0x668;
    constexpr Word disabled = 0xf301, normal = 0x23;
    for (int slot : {-0x7a5c, -0x7a58, -0x7bc4})
        c.put32(toc + slot, cell(slot));
    c.put32(toc - 0x7bb8, fixture + 0x9800);
    c.put8(cell(-0x62ac), 1);
    c.put16(cell(-0x7bc4), disabled);
    c.put8(toc - 0x38b8, (mask & 4) ? 0x80 : 0);
    const Word ink = c.u16(cell(-0x7bc8)), paper = mutation & 0xffff;
    const Word high = mutation & 0xffffff00;
    const Reply services = [=](State& state, Word target, unsigned n) -> Word {
        Cpu cpu(state);
        const Word arg = cpu.r(3);
        require(cpu.sp() == top, "Builder frame");
        switch (target) {
        case 0x10773320:
            require(arg == rows && cpu.r(4) == cell(-0x7a58) && cpu.r(5) == cell(-0x7a5c) && cpu.r(6) == 212 &&
                        cpu.r(7) == 25,
                    "Choice storage");
            for (Word i = 0; i < 25; ++i) {
                cpu.put16(rows + 212 * i + 2, normal);
                cpu.put32(rows + 212 * i + 204, Word(-1));
            }
            break;
        case 0x10712d00:
            require(!cpu.u8(cell(-0x62ac)), "Load flag still set");
            break;
        case 0x10355cf0:
            return path;
        case 0x10355d30:
            return arg ? ink : paper;
        case 0x10744250:
            require(arg == manager && cpu.r(4) == paper && cpu.r(5) == ink && cpu.r(6) == path, "Menu colours");
            break;
        case 0x102a1070:
            break;
        case 0x10727890:
            // Mark each caption with its source text offset, independent of language.
            cpu.put16(arg, cpu.r(4) - pool);
            return arg;
        case 0x107442f0:
            require(cpu.u16(cpu.r(4)) == 0x3e, "Menu title");
            break;
        case 0x10746280:
            require(arg == pool + 2 || arg == preferences + 12, "Directory");
            return arg;
        case 0x10739690: {
            const bool quick = arg == pool + 2;
            require(cpu.r(4) == top + (quick ? 0x358 : 0x48) && !cpu.r(5), "Search buffer");
            cpu.put32(cpu.r(4), arg);
            return high | ((mask & (quick ? 1 : 2)) ? 0 : 0xff);
        }
        case 0x107156a0:
            require(cpu.u32(arg) == (arg == top + 0x358 ? pool + 2 : preferences + 12), "Search close");
            break;
        case 0x1074a650: {
            require(cpu.r(10) == 9 && cpu.u32(top + 0x38) == rows && !cpu.u32(top + 0x3c) && !cpu.u32(top + 0x40),
                    "Menu grid");
            constexpr Word offsets[] = {0x49, 0x58, 0x69, 0x7c, 0x8e, 0x9b, 0xa9, 0xb6, 0xc3};
            constexpr Word availability[] = {0, 1, 2, 2, 4, 0, 0, 0, 0};
            for (Word i = 0; i < 9; ++i) {
                const Word row = rows + 212 * i;
                const bool enabled = !availability[i] || (mask & availability[i]);
                require(cpu.u16(row + 4) == offsets[i] && cpu.u16(row + 2) == (enabled ? normal : disabled) &&
                            cpu.u32(row + 204) == (enabled ? i + 1 : 0),
                        "Caption, colour or action");
            }
            break;
        }
        case 0x1073eb00:
            return high | ((mask & 8) ? 0x80 : 0);
        case 0x1074b0a0:
            require(arg == !(mask & 8) && !cpu.r(4), "Navigation");
            break;
        case 0x1073ef70:
            return (mask & 16) ? 0x100 : 0;
        case 0x107198c0:
            require((mask & 16) && arg == dialog && !cpu.u32(top + 0x38) && cpu.u32(top + 0x3c) == 2 &&
                        !cpu.u32(top + 0x40) && cpu.u32(top + 0x44) == Word(-1),
                    "History overlay");
            break;
        case 0x10773420:
            require(arg == rows && cpu.r(4) == cell(-0x7a5c) && cpu.r(5) == 212 && cpu.r(6) == 25 &&
                        n == ((mask & 16) ? 30u : 29u),
                    "Choice cleanup");
            break;
        default:
            throw std::runtime_error("Unexpected builder call " + hex_address(target));
        }
        return mutation ^ n;
    };
    check_return(suite, *s, setup_start::buildScreen, services, stop);
}
void builders() {
    std::mt19937 random(seed);
    for (Word mask = 0; mask < 32; ++mask)
        buildCase(mask, random());
    for (unsigned stop : {13, 25, 30})
        buildCase(31, random(), stop);
}

constexpr Word nations = fixture + 0x30000, jumpTable = fixture + 0xf000;
auto setupInput(Word entry, Word mutation) {
    auto s = input(entry, mutation);
    Cpu c(*s);
    for (int slot : {-0x7b98, -0x7b04, -0x64c4, -0x62b8, -0x62b4, -0x6438, -0x4e3c, -0x4e40})
        c.put32(toc + slot, cell(slot));
    s->memory.map(nations, 0x4000);
    return s;
}

void nationCase(Word language, Word mutation, int count = 22, bool missing = false, Word redirect = 0,
                unsigned stop = 0) {
    auto s = setupInput(0x10343200, mutation);
    Cpu c(*s);
    c.put32(cell(-0x7b98), missing ? 0 : nations);
    c.put32(cell(-0x7b04), count);
    c.put32(toc - 0x4ee8, jumpTable);
    c.put32(cell(-0x64c4), nations + 0x128);
    c.put32(cell(-0x62b8), 4);
    c.put32(cell(-0x62b4), 3);
    for (Word i = 0; i < 22; ++i)
        c.put8(nations + i * 0x128 + 0x120, 1 + i);
    constexpr int ids[] = {-0x7a10, -0x7a10, -0x7a00, -0x7af4, -0x7a14, -0x7a18,
                           -0x750c, -0x7a28, -0x7504, -0x79fc, -0x7514};
    for (Word i = 0; i < 11; ++i) {
        c.put32(toc + ids[i], cell(ids[i]));
        c.put32(cell(ids[i]), (mutation + i) % 22);
        c.put32(jumpTable + 4 * i, 0x10343324 + 60 * i);
    }
    if (redirect) c.put32(jumpTable + 4 * language, redirect);
    const Reply service = [=](State& state, Word target, unsigned) -> Word {
        Cpu cpu(state);
        if (target == 0x10727880) {
            require(!missing && !cpu.u32(cell(-0x64c4)) && !cpu.u32(cell(-0x62b8)) && !cpu.u32(cell(-0x62b4)),
                    "Selection reset");
            for (int i = 0; i < count; ++i)
                require(!cpu.u8(nations + i * 0x128 + 0x120), "Old selection");
            return language;
        }
        if (target == 0x1077b720) require(cpu.r(8) == (missing ? 0x18e4u : 0x1955u), "Selection error");
        return common(cpu, target, Load::complete, false);
    };
    check_return(suite, *s, setup_start::selectDefaultNation, service, stop);
}

enum class Failure { none, database, selection, leagues };
void openerCase(Word mutation, bool loaded, bool append, int memory, Failure failure = Failure::none,
                unsigned stop = 0) {
    auto s = setupInput(0x10335330, mutation);
    Cpu c(*s);
    c.put32(cell(-0x7b98), loaded ? nations : 0);
    storeText(c, path, "data");
    const Word high = mutation & 0xffffff00;
    const Reply service = [=](State& state, Word target, unsigned n) -> Word {
        Cpu cpu(state);
        const Word arg = cpu.r(3);
        switch (target) {
        case 0x1073b0b0:
            require(!loaded && n == 1, "Redundant memory query");
            return Word(memory);
        case 0x103410b0:
            require(memory < 4 && !arg && cpu.u8(cell(-0x63d0)) == 1, "Low memory notice");
            return mutation;
        case 0x10746280:
            require(!loaded && memory >= 4 && arg == pool + 0x1aa && cpu.r(4) == pool + 0x130,
                    "Database location");
            return path;
        case 0x1077dbf0:
            require(cpu.r(4) == path, "Resolved database path");
            storeText(cpu, arg, readText(cpu, path));
            return arg;
        case 0x1009ef90:
            require(n == 4 && arg == stack - 0x118 && readText(cpu, arg) == "data" && cpu.r(4) == 1,
                    "Fresh database load");
            if (failure == Failure::database) return high;
            cpu.put32(cell(-0x7b98), nations);
            return high | 1;
        case 0x10343200:
            require(n == (failure == Failure::database ? 11u : 6u), "Default nation order");
            if (failure == Failure::selection) cpu.put8(cell(-0x7bac), 0);
            return failure != Failure::selection;
        case 0x10190180:
            require(n == (failure == Failure::database ? 12u : 7u) && arg == Word(failure != Failure::selection),
                    "League initialization order");
            return high | (failure == Failure::leagues ? 0 : 0x80);
        case 0x1077b720:
            require(cpu.r(8) == (failure == Failure::database ? 0x40du : 0x417u), "New Game error");
            return mutation;
        case 0x1076f7d0:
            require(arg == Word(-1) && !cpu.u8(cell(-0x7bac)), "Fatal exit");
            return 0;
        case 0x1073e4b0:
            require(arg == manager && cpu.r(4) == cell(-0x4e3c) && cpu.r(5) == cell(-0x4e40),
                    "League screen descriptors");
            return high | (append ? 1 : 0);
        case 0x1073f1e0:
            require(append && cpu.r(4) < 2 && !cpu.r(5) && !cpu.r(6) && !cpu.u8(cell(-0x6438)),
                    "Clear history first");
            break;
        }
        return common(cpu, target, Load::complete, append);
    };
    check_return(suite, *s, setup_start::openNewGame, service, stop);
}

void newGames() {
    std::mt19937 random(seed);
    for (Word i = 0; i < 11; ++i) {
        nationCase(i, random());
        nationCase(0xffffff00u | i, random());
    }
    for (Word i : {11u, 0x7fu, 0x80u, 0xffu})
        nationCase(i, random());
    nationCase(0, random(), 22, true);
    nationCase(10, random(), 0);
    nationCase(3, random(), -1);
    nationCase(2, random(), 22, false, 0x1034357c);
    // A different arm, its interior branch and the common epilogue are
    // distinct legal continuations of the writable guest jump table.
    nationCase(2, random(), 22, false, 0x1034335c);
    nationCase(2, random(), 22, false, 0x10343610);
    nationCase(2, random(), 22, false, 0, 1);
    nationCase(11, random(), 22, false, 0, 5);
    for (bool append : {true, false}) {
        openerCase(random(), true, append, 0);
        for (int memory : {-1, 0, 3, 4, 1024})
            openerCase(random(), false, append, memory);
        for (auto failure : {Failure::database, Failure::selection, Failure::leagues})
            openerCase(random(), false, append, 4, failure);
    }
    // Above, a returning exit service exercises both defensive continuations.
    // Stop at the real non-returning boundaries as well.
    openerCase(random(), false, true, 4, Failure::database, 9);
    openerCase(random(), false, true, 4, Failure::leagues, 12);
}

#include "leagues.hpp"
#include "season.hpp"
#include "identity.hpp"
#include "nationality.hpp"
#include "team.hpp"
#include "confirmation.hpp"
#include "control.hpp"
#include "managers.hpp"
#include "network.hpp"
#include "assignment.hpp"
#include "fame.hpp"
#include "warnings.hpp"
#include "boot.hpp"
#include "archive.hpp"
#include "regions.hpp"
#include "divisions.hpp"
#include "draw.hpp"
#include "quick_start.hpp"
#include "automatic.hpp"
#include "club_defaults.hpp"
#include "release.hpp"
#include "create_world.hpp"
#include "load_world.hpp"
#include "save_world.hpp"
#include "preferences.hpp"
// A signed wrapped tenfold word divided by 65535 is within [-32768, 32768].
// The second scaled sample in the inlined draw is therefore unreachable.
constexpr bool setupSite(Word pc) {
    // Both inline staff draws first sign-extend their limits from a byte.
    // Neither can enter the general 32-bit draw's large-range branch.
    return returnedSite(pc) && !(pc >= 0x10342de8 && pc < 0x10343154) &&
           !(pc >= 0x10343be0 && pc < 0x10343cb4) && !(pc >= 0x10343d4c && pc < 0x10343e20);
}
// The surname is reread only when already known empty, with no intervening writes or calls.
// Appointment rejects a null club at entry. The second null check uses
// the same pointer in a preserved register after the hire.
// Release repeats a null test on the non-null path without a new comparison.
// The second writer space check follows a successful path check. Its
// two cleanup guards test the same path kept in the preserved r15.
constexpr bool canTake(Word pc) {
    return pc != 0x1033a564 && pc != 0x103416f4 && pc != 0x1034e10c &&
           pc != 0x1034e2f0 && pc != 0x1034e314 && pc != 0x1034bc30 && pc != 0x1034bc68 &&
           pc != 0x10343bcc && pc != 0x10343d38 &&
           pc != 0x10344afc; // Match history needs 17, 34 or 68 MiB. The zero fallback is unreachable.
}
constexpr bool canFallThrough(Word pc) {
    return pc != 0x10343bdc && pc != 0x10343d48; // Both signed byte limits exceed -65535.
}
void report() {
    for (const auto& [pc, stats] : suite.totals) {
        std::cout << hex_address(pc) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << '\n';
        const bool leaf = pc == 0x10355d30 || pc == 0x10341730 || pc == 0x103557e0;
        require(stats.result_control && (leaf ? stats.continuations.empty() : stats.call_control),
                "Missing negative controls");
    }
    require(check_coverage("SETUP.CPP startup", suite.totals, setup_start_shape, setupSite, canTake, canFallThrough) ==
                CoverageTotals{84, 28286, 27957, 1912, 3776, 3143},
            "Startup coverage");
    const auto& loader = suite.totals.at(0x10346bc0);
    require(loader.returned == 217 && loader.interrupted == 289 && loader.faults == 6, "Archive loader case count");
    const auto& writer = suite.totals.at(0x1034ba30);
    require(writer.returned == 118 && writer.interrupted == 182 && writer.faults == 3, "Archive writer case count");
    const auto& release = suite.totals.at(0x1034dea0);
    const auto& defaults = suite.totals.at(0x1034e550);
    require(release.returned == 69 && release.interrupted == 53 && release.faults == 2 &&
                defaults.returned == 132 && defaults.interrupted == 6 && defaults.faults == 1,
            "World release and club defaults case count");
    for (auto [pc, returns] : {std::pair{0x10341cb0, 14}, {0x10341f50, 35}, {0x10342c80, 343}}) {
        const auto& cases = suite.totals.at(pc);
        require(cases.returned == unsigned(returns) && cases.interrupted == 2 &&
                    cases.faults == (pc == 0x10342c80 ? 7 : 0), "Automatic setup case count");
    }
    suite.report(0x10342c80, 131, {0x1077b770});
    for (auto [pc, returns] : {std::pair{0x103559a0, 37}, {0x10355c90, 6}, {0x10356180, 14}, {0x10356220, 17}}) {
        const auto& cases = suite.totals.at(pc);
        require(cases.returned == unsigned(returns) && cases.interrupted == (pc == 0x10356220 ? 2 : 1),
                "Nation and division case count");
    }
    for (Word pc : {0x10355820, 0x103558e0, 0x10355d60, 0x10355f70}) {
        const auto& cases = suite.totals.at(pc);
        const bool filter = pc < 0x10355d60;
        require(cases.returned == (filter ? 9 : 16) && cases.interrupted == (filter ? 1 : 2), "Archive case count");
    }
    require(suite.totals.at(0x103342b0).returned == 11 && suite.totals.at(0x103342b0).interrupted == 2 &&
                suite.totals.at(0x103344c0).returned == 12, "Startup loop case count");
    require(suite.totals.at(0x10340d40).returned == 14 && suite.totals.at(0x103410b0).returned == 14 &&
                suite.totals.at(0x10340db0).returned == 7 && suite.totals.at(0x10341120).returned == 7 &&
                suite.totals.at(0x10340f90).returned == 42 && suite.totals.at(0x10341340).returned == 41 &&
                suite.totals.at(0x10341340).interrupted == 1, "Setup warning case count");
    require(suite.totals.at(0x1033fc60).returned == 4 && suite.totals.at(0x1033fcf0).returned == 9 &&
                suite.totals.at(0x103408d0).returned == 58 && suite.totals.at(0x103408d0).interrupted == 2,
            "Hall of Fame case count");
    require(suite.totals.at(0x10354eb0).returned == 11 && suite.totals.at(0x10354eb0).interrupted == 1 &&
                suite.totals.at(0x103551f0).returned == 14 && suite.totals.at(0x10355450).returned == 15 &&
                suite.totals.at(0x103557e0).returned == 5, "Manager assignment case count");
    const auto networkCase = [&](Word entry, unsigned returned, unsigned stops) {
        const auto& stats = suite.totals.at(entry);
        require(stats.returned == returned && stats.interrupted == stops, "Network setup case count");
    };
    networkCase(0x10337850, 4, 0);
    networkCase(0x10337890, 4, 1);
    networkCase(0x103379f0, 24, 0);
    networkCase(0x10337c00, 4, 0);
    networkCase(0x10337ca0, 4, 1);
    networkCase(0x10337e20, 47, 2);
    networkCase(0x10338300, 4, 0);
    networkCase(0x10338370, 11, 1);
    networkCase(0x10338750, 39, 0);
    networkCase(0x10354fe0, 20, 4);
    require(suite.totals.at(0x10338a90).returned == 4 && suite.totals.at(0x10338b40).returned == 11 &&
                suite.totals.at(0x10338b40).interrupted == 1 && suite.totals.at(0x10339690).returned == 29 &&
                suite.totals.at(0x103554f0).returned == 18 && suite.totals.at(0x103554f0).interrupted == 1 &&
                suite.totals.at(0x103556e0).returned == 13 && suite.totals.at(0x103556e0).interrupted == 1,
            "Manager list case count");
    const auto& formInput = suite.totals.at(0x1033c330);
    require(suite.totals.at(0x1033c2a0).returned == 4 && formInput.returned == 3 && formInput.interrupted == 1 &&
                suite.totals.at(0x1033c5b0).returned == 30 && suite.totals.at(0x1033c900).returned == 4 &&
                suite.totals.at(0x1033c970).returned == 4 && suite.totals.at(0x1033cc20).returned == 24,
            "Manager control case count");
    const auto& confirmation = suite.totals.at(0x1033bdc0);
    require(suite.totals.at(0x1033bd50).returned == 4 && confirmation.returned == 2 && confirmation.interrupted == 1 &&
                suite.totals.at(0x1033bfd0).returned == 10 && suite.totals.at(0x103414d0).returned == 10,
            "Club confirmation case count");
    const auto& teams = suite.totals.at(0x1033b370);
    require(teams.returned == 11 && teams.interrupted == 1 && suite.totals.at(0x1033bb70).returned == 21,
            "Team selection case count");
    const auto& nationality = suite.totals.at(0x1033a780);
    require(nationality.returned == 11 && nationality.interrupted == 1 &&
                suite.totals.at(0x1033b0a0).returned == 21 && suite.totals.at(0x1033b2e0).returned == 4,
            "Nationality case count");
    const auto& identity = suite.totals.at(0x10339920);
    const auto& form = suite.totals.at(0x10339b80);
    require(identity.returned == 18 && identity.interrupted == 1 && identity.faults == 1 && form.returned == 10 &&
                form.interrupted == 1 && suite.totals.at(0x1033a2d0).returned == 36 &&
                suite.totals.at(0x1033a6e0).returned == 4,
            "Identity case count");
    const auto& seasonEvents = suite.totals.at(0x10337620);
    require(suite.totals.at(0x103373a0).returned == 8 && seasonEvents.returned == 23 &&
                seasonEvents.interrupted == 1 && suite.totals.at(0x1034e8a0).returned == 13,
            "Season case count");
    const auto& leagues = suite.totals.at(0x103366f0);
    require(suite.totals.at(0x10335500).returned == 12 && leagues.returned == 124 &&
                leagues.interrupted == 1 && leagues.faults == 4 && suite.totals.at(0x10337360).returned == 4 &&
                suite.totals.at(0x10341730).returned == 4,
            "League case count");
    const auto& opener = suite.totals.at(0x10335330);
    const auto& selection = suite.totals.at(0x10343200);
    require(opener.returned == 18 && opener.interrupted == 2 && selection.returned == 32 &&
                selection.interrupted == 2,
            "New Game case count");
    const auto& builder = suite.totals.at(0x10334550);
    const auto& background = suite.totals.at(0x10355cf0);
    const auto& colour = suite.totals.at(0x10355d30);
    require(builder.returned == 32 && builder.interrupted == 3 && background.returned == 8 &&
                background.interrupted == 1 && colour.returned == 8 && !colour.interrupted,
            "Builder case count");
    const auto& events = suite.totals.at(0x10334940);
    const auto& commands = suite.totals.at(command);
    require(events.returned == 66 && events.interrupted == 3 && commands.returned == 34 &&
                commands.interrupted == 2,
            "Startup case count");
}
} // namespace cm::checks::start_checks
int main() try {
    using namespace cm::checks::start_checks;
    commands();
    events();
    appearance();
    builders();
    newGames();
    leagueHelpers();
    leagueEvents();
    leagueScreens();
    startDates();
    seasonMenus();
    seasonEvents();
    identityScreens();
    identityEvents();
    nationalityEvents();
    nationalityScreens();
    teamEvents();
    teamScreens();
    confirmationScreens();
    confirmationEvents();
    appointments();
    controlScreens();
    controlEvents();
    managerSlots();
    managerCommands();
    managerRows();
    networkOpeners();
    networkForms();
    networkChoices();
    networkGames();
    networkGameCommands();
    networkSessions();
    hostCommands();
    restoreManagerCases();
    managerGroupOpenCases();
    managerGroupCloseCases();
    fameScreens();
    fameEvents();
    warningScreens();
    warningEvents();
    startOpeners();
    bootCases();
    archiveFilters();
    archiveTransfers();
    regionCases();
    nationalityComparisons();
    selectedDivisionCases();
    divisionCases();
    setupDraws();
    quickStartCases();
    automaticCases();
    clubDefaultCases();
    releaseCases();
    createCases();
    loadCases();
    saveCases();
    preferenceOpeningCases();
    preferenceEventCases();
    preferenceScreenCases();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
