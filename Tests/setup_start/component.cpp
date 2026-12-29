#include "compat/setup_start/handler.hpp"
#include "support/return_comparison.hpp"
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

void report() {
    for (const auto& [pc, stats] : suite.totals) {
        std::cout << hex_address(pc) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << '\n';
        require(stats.result_control && stats.call_control, "Missing negative controls");
    }
    require(check_coverage("SETUP.CPP startup", suite.totals, setup_start_shape) ==
                CoverageTotals{2, 948, 948, 83, 166, 118},
            "Startup coverage");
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
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
