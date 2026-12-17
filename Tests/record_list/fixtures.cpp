#include "session.hpp"
#include "fix_man_adapter.hpp"

namespace cm::checks::lists {
namespace {
// A fixture search runs out of nodes either immediately or after one
// successful copy. Both directions use the real list and record copy.
// Script only competition kind, allocation and reporting services.
constexpr Word search = 0x1048b4e0, dates = fixture + 0x200, slots = fixture + 0x600;
constexpr Word season = fixture + 0x4000, records = fixture + 0x800, strings = fixture + 0x1800;
constexpr Word message = fixture + 0x1a00, success = fixture + 0x1d00, version = strings + 0x90;
constexpr Word copied = fixture + 0x1400;
struct Report final : MemoryObserver {
    State& state;
    bool later, relocate, partial;
    unsigned step = 0, nodes = 0, buffers = 0, reloads = 0;

    Report(State& s, bool ahead, bool move, bool retain) : state(s), later(ahead), relocate(move), partial(retain) {}
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void read(Word at, const std::uint8_t*, unsigned) override {
        if (at != toc - 0x7ba8 || step < 4) return;
        guest::Cpu c(state);
        if (++reloads == 1) {
            require(step == 4 && c.r(4) == strings + (relocate ? 0x100 : 0) && c.r(5) == version,
                    "Fixture version before buffer reload");
        } else {
            require(step == 5 && c.r(3) == strings + (relocate ? 0x200 : 0) && !c.r(5),
                    "Fixture title before buffer reload");
        }
    }
    void written(Word at, const std::uint8_t* bytes, std::size_t width) override {
        if (at != success) return;
        guest::Cpu c(state);
        require(++step == 7 && width == 1 && !*bytes && !c.r(0) && c.r(3) == partial && c.r(4) == success,
                "Fixture count at failure publication");
    }
    bool handle(State& s) {
        guest::Cpu c(s);
        const Word base = stack - 0xf0;
        const Word name = base + (later ? 0x74 : 0x54), extension = base + (later ? 0x40 : 0x38);
        switch (s.pc) {
        case 0x10451800:
            require(++step == 1 && c.lr() == 0x1048b5c0 && c.r(3) == records && !c.r(4), "Competition kind");
            c.set(3, 0);
            break;
        case allocate:
            require(step == 1 && c.r(3) == 16, "Fixture node allocation");
            if (++nodes == 1 && partial) {
                c.set(3, fresh);
            } else {
                ++step;
                c.set(3, 0);
            }
            break;
        case 0x107735f0:
            require(step == 1 && partial && ++buffers == 1 && c.r(3) == 80, "Fixture payload allocation");
            c.set(3, copied);
            break;
        case 0x10739890:
            require(++step == 3 && c.lr() == (later ? 0x1048b980 : 0x1048bcf8) && c.r(3) == strings + 0x37 && !c.r(4) &&
                        !c.r(5) && c.r(6) == name && c.r(7) == extension,
                    "Fixture assertion file");
            break;
        case 0x10768810:
            require(++step == 4 && c.lr() == (later ? 0x1048b984 : 0x1048bcfc), "Fixture assertion version");
            if (relocate) {
                c.put32(toc - 0x4798, strings + 0x100);
                c.put32(toc - 0x7ba8, message + 8);
            }
            c.set(3, version);
            break;
        case 0x1077b720:
            require(++step == 5 && c.lr() == (later ? 0x1048b9a4 : 0x1048bd1c) &&
                        c.r(3) == message + (relocate ? 8 : 0) && c.r(4) == strings + (relocate ? 0x143 : 0x43) &&
                        c.r(5) == version && c.r(6) == name && c.r(7) == extension &&
                        c.r(8) == (later ? 0xa53u : 0xaf4u),
                    "Fixture assertion format");
            c.put32(c.r(3), c.r(8));
            if (relocate) {
                c.put32(toc - 0x4798, strings + 0x200);
                c.put32(toc - 0x7ba8, message + 12);
                c.put32(message + 12, c.r(8));
            }
            break;
        case 0x10769b60:
            require(++step == 6 && c.lr() == (later ? 0x1048b9b8 : 0x1048bd30) &&
                        c.r(3) == strings + (relocate ? 0x250 : 0x50) && c.r(4) == message + (relocate ? 12 : 0) &&
                        c.u32(c.r(4)) == (later ? 0xa53u : 0xaf4u) && !c.r(5) && c.u8(success) == 1,
                    "Fixture assertion display");
            break;
        default:
            return false;
        }
        require(step < 3 || c.sp() == base, "Fixture assertion stack");
        c.finish();
        return true;
    }
};
Report* observing;
bool observe(State& s) {
    return observing->handle(s);
}

void failed_copy(bool later, bool original, bool relocate, bool partial) {
    Session example(original);
    auto& s = *example.state;
    auto& c = example.cpu;
    s.memory.map(season, 0x2000);
    c.put32(toc - 0x7bbc, records - 4);
    c.put32(records - 4, records);
    c.put32(toc - 0x4798, strings);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, success);
    c.put8(success, 1);
    c.put16(season + 0x1130, 2002);
    c.put32(season + 41 * 12, slots);
    c.put32(slots, source);
    chain(c, source, 0, partial ? 2 : 1);
    c.put32(data(0), 0);
    c.put32(data(0) + 76, 0x3526a1fb);
    if (partial) {
        c.put32(node(1), data(3));
        c.put32(data(3), 0);
    }
    chain(c, list, 0, 0);
    c.put16(dates, 2002);
    c.put16(dates + 2, 41);
    c.put8(dates + 4, 0);
    c.set({{3, season},
           {4, dates},
           {5, dates + 2},
           {6, dates + 4},
           {7, later},
           {8, 0},
           {9, UINT32_MAX},
           {10, UINT32_MAX}});
    c.put32(stack + 0x38, UINT32_MAX);
    c.put32(stack + 0x3c, UINT32_MAX);
    c.put16(stack + 0x4e, 3);
    c.put32(stack + 0x50, list);
    c.put8(stack + 0x57, 2);
    c.put8(stack + 0x5b, 0xfe);
    c.put8(stack + 0x5f, 0xff);
    c.put8(stack + 0x63, 1);
    Report report{s, later, relocate, partial};
    Scope<MemoryObserver> watch(s.memory.date_observer, &report);
    Scope<Report> selected(observing, &report);
    // Force direct generated competition calls through the same probe too.
    RoutineChecker skip([](Word) { return false; }, 1, 1);
    Scope<RoutineChecker> mode(routine_checker, &skip);
    Scope<bool(State&)> probe(dispatch_probe, observe);
    s.pc = search;
    (original ? fix_man_run_original : fix_man_run_rewrite)(s, search);
    require(report.step == 7 && report.reloads == 2 && report.buffers == partial && report.nodes == 1u + partial &&
                s.pc == return_sentinel && c.sp() == stack && c.r(3) == partial && !c.u8(success) &&
                c.u16(source) == 1u + partial && !c.u32(source + 12) && c.u16(list) == partial &&
                c.u16(dates) == 2002 && c.u16(dates + 2) == 41 && !c.u8(dates + 4),
            "Fixture copy failure did not unwind");
    if (partial)
        require(c.u32(list + 4) == fresh && c.u32(list + 8) == fresh && c.u32(fresh) == copied && !c.u32(fresh + 8) &&
                    s.memory.copy_out(data(0), 80) == s.memory.copy_out(copied, 80),
                "Lost fixture before allocation failure");
}
} // namespace
void check_fixture_copy() {
    for (bool later : {false, true})
        for (bool relocate : {false, true})
            for (bool partial : {false, true})
                for (bool original : {true, false}) failed_copy(later, original, relocate, partial);
    std::cout << "Fixture queries report failed list copies in both directions\n";
}
} // namespace cm::checks::lists
