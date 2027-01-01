#include "award_screens_adapter.hpp"
#include "match_replay.hpp"
#include "support/award_history.hpp"
#include "support/world_scratch.hpp"
#include <iostream>

namespace cm::checks::award_views {
using namespace cm::checks::isolated;
namespace owner = cm::aot::award_screens;
using World = DeterministicWorld<owner::entries, award_screens_diagnostics, RandomDraws::compare>;
using guest::Cpu;

struct Scene {
    Cpu c;
    const Word manager = c.toc(-0x7bb0), awards = c.u32(c.toc(-0x7bb4)), groups = c.u32(awards + 8);
    explicit Scene(State& state) : c(state) {}
    Word entry(Word category, Word index = 0) const {
        const auto group = c.u32(groups + 4 * category);
        require(group && index < c.u16(group + 8), "Award index");
        return c.u32(c.u32(group + 4) + 4 * index);
    }
    Word history() const { return c.u32(manager + 16); }
    Word value(Word slot) const { return c.u32(history() + 20 + 8 * slot); }
    Word callback() const { return c.u32(c.u32(history())); }
    Word voter() const { return c.u32(manager + 4); }
    Word display() const { return c.u32(manager + 36); }
    Word control(Word i) const { return display() + 0xba864 + i * 380; }
    Word find(Word action) const {
        for (Word i = 0; i < c.u16(display() + 0x129da6); ++i)
            if (c.u32(control(i) + 8) == action && !(c.u32(control(i) + 60) & 32)) return i;
        return Word(-1);
    }
    Word call(Word address, std::initializer_list<Word> args) {
        unsigned reg = 3;
        for (auto arg : args) c.set(reg++, arg);
        c.call(address, return_sentinel);
        return c.r(3);
    }
    void reset() { call(0x10719560, {display(), 1, 0}); }
};

// The original builders run against the guest canvas with fixed time
// and idle input. Omit the last blit to the recorded window.
struct Clock final : CodeFragmentBoundaryObserver {
    CodeFragmentBoundaryObserver* files;
    explicit Clock(State& s) : files(s.code_fragment_observer) {}
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        const std::string_view method(name);
        if (method == "CarbonLib::GetDateTime") s.memory.write<4>(s.r<4>(12), 3'000'000'000u);
        else if (method == "CarbonLib::Microseconds") s.memory.write<8>(s.r<4>(12), 1'000'000'000u);
        else if (method == "CarbonLib::GetMouse") s.memory.write<4>(s.r<4>(12), 0);
        else if (method == "CarbonLib::WaitNextEvent") {
            s.memory.clear(s.r<4>(16), 16);
            s.wr<4>(12, 0);
        } else if (method == "CarbonLib::GetPort") s.memory.write<4>(s.r<4>(12), 0);
        else if (method == "CarbonLib::SetPort" || method == "CarbonLib::GetWindowPort" ||
                 method == "CarbonLib::GetPortBitMapForCopyBits" || method == "CarbonLib::CopyBits" ||
                 method == "CarbonLib::QDFlushPortBuffer") s.wr<4>(12, 0);
        else return files && files->import_fixture(s, name);
        s.pc = s.r<4>(4128);
        return true;
    }
};

Word draw(State& s, auto call) {
    Clock clock(s);
    Scope<CodeFragmentBoundaryObserver> scope(s.code_fragment_observer, &clock);
    Scene(s).reset();
    return call();
}

constexpr Word candidates = world_scratch, news = candidates + 0x400, monthly = news + 0x100;

struct Election {
    Word award, vote, context, id;
    explicit Election(State& initial) {
        Scene ui(initial);
        auto& c = ui.c;
        award = ui.entry(1);
        const Word list = c.u32(award + 36);
        const Word index = c.u32(ui.voter()) - (c.u32(c.toc(-0x7be4)) - 16);
        require(list && index < 16, "Nominee list and human voter");
        context = ui.awards + 28 + index * 12;
        vote = list + 8 + index * 2;
        for (Word i = 0; i < 16; ++i) {
            c.put32(candidates + i * 16, 200 + i * 7);
            c.put32(candidates + i * 16 + 4, i * 3);
        }
        c.put32(list, candidates);
        c.put16(list + 4, 16);
        c.put8(list + 40, 6);
        c.put16(vote, 0xffff);
        const Word queue = c.u32(c.toc(-0x7bf0));
        ui.call(0x102bdf90, {news, 28, 0});
        ui.call(0x102cb4b0, {news, 0, 1});
        ui.call(0x102cb4b0, {news, 1, 0});
        ui.call(0x102cbc10, {queue, news, ui.voter(), 0});
        id = c.u32(queue + 16);
    }

    void check(World& w) const {
        Scene ui(w.state());
        const auto& c = ui.c;
        w.invoke(0x10000070, {c.u32(award + 8)});
        require(ui.callback() == 0x10000180 && ui.value(0) == award && !ui.value(1), "History link");
        w.invoke_with(0x10000180, {}, {}, [](State& s, auto call) { return draw(s, call); });
        const Word link = ui.find(3);
        require(link != Word(-1) && w.invoke(0x100020b0, {link}) == Word(-4), "Nominees from history");
        require(ui.callback() == 0x100026d0 && ui.value(0) == award && ui.value(1) == 1, "Voting is open");
        w.invoke_with(0x100026d0, {}, {}, [](State& s, auto call) { return draw(s, call); });
        const Word first = ui.find(1);
        require(first != Word(-1), "Open a nominee from the ballot");
        const Word person = c.u32(ui.control(first) + 72);
        require(person && w.invoke(0x10002c70, {first}) == Word(-4), "Inspect nominee");
        require(c.u32(context) == person && c.u32(context + 4) == 1 && !c.u32(context + 8) && c.i16(vote) == -1,
                "The profile stages the candidate without submitting the vote");
        w.invoke(0x100024d0, {ui.voter(), id});
        require(ui.callback() == 0x100026d0 && ui.value(0) == award && ui.value(1) == 1, "Ballot from news");
        w.invoke_with(0x100026d0, {}, {}, [](State& s, auto call) { return draw(s, call); });
        const auto close = ui.find(2);
        require(close != Word(-1) && w.invoke(0x10002c70, {close}) == Word(-9), "Close ballot");
        require(!c.u32(context) && c.u32(context + 4) == 1 && !c.u32(context + 8) && c.i16(vote) == -1,
                "Viewing the ballot must leave the vote open");
        w.invoke_with(0x100025b0, {award}, {}, [&](State& s, auto call) {
            Cpu(s).put16(vote, 0);
            return call();
        });
        require(ui.callback() == 0x100026d0 && !ui.value(1), "A recorded vote for the first nominee is a vote");
        w.invoke_with(0x100026d0, {}, {}, [](State& s, auto call) { return draw(s, call); });
        require(ui.find(1) == Word(-1) && ui.find(2) == Word(-1), "Read-only nominees after voting");
    }
};

void calendar(World& w, bool league) {
    Scene ui(w.state());
    const auto entry = league ? ui.entry(7, 3) : monthly;
    const Word selected = league ? entry : ui.entry(5);
    w.invoke(0x10000070, {ui.c.u32(selected + 8)});
    require(ui.callback() == 0x10000180 && ui.value(0) == selected && !ui.value(1), "Open domestic history");
    w.invoke_with(0x10000180, {}, {}, [&](State& s, auto call) {
        Scene page(s);
        auto& c = page.c;
        if (!league) {
            // This snapshot has no monthly prize. Construct one in scratch
            // for the existing competition, without altering the award table.
            const auto team = page.entry(5);
            Word address = c.sp() + 0x38;
            for (Word value : {2001, 4, 2002, 0, 1}) {
                c.put32(address, value);
                address += 4;
            }
            require(page.call(0x10442920, {monthly, 5, 0, c.u32(c.u32(team + 8)), 5000, 1500, c.u32(c.u32(team + 12)), 7}) ==
                        monthly, "Monthly award");
            c.put32(page.history() + 20, entry);
        }
        require(c.u8(entry + 4) == 2, "Monthly prize kind");
        return draw(s, call);
    });
    require(ui.value(0) == entry, "Monthly history selection");
}

void canvas(State& s) {
    Cpu c(s);
    const auto invoke = [&](const char* name, std::initializer_list<Word> values) {
        unsigned reg = 3;
        for (auto v : values) c.set(reg++, v);
        c.set_lr(return_sentinel);
        require(s.platform->dispatch(s, name), "Prepare offscreen award canvas");
        return c.r(3);
    };
    constexpr Word rect = world_scratch + 0x800, out = rect + 16;
    c.put32(rect, 0);
    c.put16(rect + 4, 600);
    c.put16(rect + 6, 800);
    require(!invoke("CarbonLib::NewGWorld", {out, 16, rect, 0, 0, 0}), "Guest canvas");
    const auto token = c.u32(out);
    c.put32(c.r(2) - 0x355c, token);
    c.put32(c.r(2) - 0x3560, invoke("CarbonLib::GetPortPixMap", {token}));
    require(s.platform->resize_gui_canvas(s, {801, 601}), "Initialize pixels");
}

// Follow the actual button through the linked list, on a disposable
// copy. A page which cannot finish must not hang the test runner.
struct Cursor : MemoryObserver {
    struct Limit {};
    Cpu c;
    Word visits = 0, exhausted = 0;
    explicit Cursor(State& s) : c(s) {}
    void mapped(Word, std::uint64_t) override {}
    void written(Word, const std::uint8_t*, std::size_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void read(Word at, const std::uint8_t* bytes, unsigned count) override {
        if (count != 4 || c.r(16) != 128 || c.r(3) != c.r(18) || at != c.r(18) + 12) return;
        require(c.s.r<4>(4128) == 0x10001618, "Expected the page walker");
        require(c.r(21) == visits && c.i16(c.r(18)) == 129, "Unexpected list walk");
        const bool empty = !bytes[0] && !bytes[1] && !bytes[2] && !bytes[3];
        require(empty == (visits >= 129), "Cursor did not follow the complete archive");
        if (empty) ++exhausted;
        if (++visits == 301) throw Limit{};
    }
};

void wrapped(State& source) {
    auto work = clone(source);
    auto& s = *work;
    s.platform = source.platform;
    s.code_fragment_observer = source.code_fragment_observer;
    award_screens_diagnostics(s).original = award_screens_diagnostics(source).original;
    Scene ui(s);
    constexpr auto top = world_scratch + 0x840;
    ui.c.put32(top, 145);
    ui.c.put32(top + 4, 535);
    Scope<MemoryObserver> drawing(s.memory.observer, nullptr);
    canvas(s);
    Cursor cursor(s);
    Clock clock(s);
    Scope<CodeFragmentBoundaryObserver> imports(s.code_fragment_observer, &clock);
    Scope<MemoryObserver> progress(s.memory.date_observer, &cursor);
    try {
        ui.call(0x10001500, {top, top + 4});
    } catch (const Cursor::Limit&) {
        require(cursor.exhausted == 172 && ui.c.r(21) == 300, "Signed page wrap");
        return;
    }
    throw std::runtime_error("Unexpectedly returned from page 128");
}

void writeTeams(State& s, Word prize, Word begin, Word end) {
    Scene page(s);
    auto& cpu = page.c;
    // The captures have no matching stats file. Start the live
    // selection window today so the archive is the only data source.
    for (Word off : {0, 4}) cpu.put32(prize + 32 + off, cpu.u32(cpu.toc(-0x7b80) + off));
    if (!begin) {
        cpu.put32(prize + 0x29c, Word(-1));
        cpu.put32(prize + 0x2a0, Word(-1));
    }
    page.call(0x1044b160, {prize});
    for (Word i = 0; i < 18; ++i) {
        const auto person = cpu.u32(cpu.toc(-0x7be0)) + (200 + i * 7) * 112;
        const auto row = prize + 84 + i * 28;
        cpu.put32(row, cpu.u32(person));
        for (Word off : {0, 4, 8}) {
            const Word name = cpu.u32(person + 40 + off);
            cpu.put32(row + 4 + off, name ? cpu.u32(name + 32) : Word(-1));
        }
        cpu.put32(row + 16, 3 * i);
        cpu.put8(row + 20, i + 1);
    }
    for (Word week = begin; week < end; ++week) {
        const auto day = 7 * (week % 52), year = 1999 + week / 52;
        for (Word off : {0u, 8u}) {
            const Word date = prize + 0x284 + off;
            cpu.put16(date, day + (off ? 6 : 0));
            cpu.put16(date + 2, year);
            cpu.put8(date + 4, year == 2000);
        }
        page.call(0x10437160, {page.awards, prize + 84, prize + 0x29c, prize + 0x2a0});
    }
    cpu.put32(page.history() + 28, 127);
    canvas(s);
}

void weekly(World& w, bool league) {
    Scene ui(w.state());
    auto& c = ui.c;
    const auto prize = league ? ui.entry(7, 2) : ui.entry(5);
    require(!c.u8(prize + 4) && c.u32(c.u32(prize + 8)) == (league ? 19u : 180u), "Team prize");
    w.invoke(0x10000070, {c.u32(prize + 8)});
    require(ui.callback() == 0x10000180 && ui.value(0) == prize, "Team link");
    AwardHistory disk;
    const auto show = [&](Word begin, Word end) {
        disk.invoke_with(w, 0x10000180, {}, AwardHistory::Access::append, [&](State& s, auto call) {
            // NewGWorld registers a memory observer owned by this
            // disposable platform. Detach it before the next file run.
            Scope<MemoryObserver> drawing(s.memory.observer, nullptr);
            writeTeams(s, prize, begin, end);
            return draw(s, call);
        });
        require(disk.size(AwardHistory::teams) == end * 584 && ui.value(1) == 127, "Team archive");
    };
    show(0, 128);
    require(ui.find(4) == Word(-1) && ui.find(5) != Word(-1), "No further team at 128 records");
    show(128, 129);
    const Word prev = ui.find(4);
    require(prev != Word(-1) && ui.find(5) != Word(-1), "Another team is available at 129 records");
    const Word result = disk.invoke_with(w, 0x100020b0, {prev}, AwardHistory::Access::read, [](State& s, auto call) {
        const auto result = call();
        require(Scene(s).value(1) == 128, "Previous team");
        wrapped(s);
        return result;
    });
    require(result == Word(-11) && ui.value(1) == 128, "Request a refresh");
}

void screens(State& initial, bool league) {
    initial.budget = initial.executed + 50'000'000;
    const Election election(initial);
    World w(initial);
    Scene scene(w.state());
    for (Word value : {0u, Word(-1), scene.manager}) {
        require(w.invoke(0x10000700, {value}) == value, "Default result");
        for (Word entry : {0x10002390, 0x100023a0})
            require(!w.invoke(entry, {value}), "Unhandled history action");
    }
    for (Word entry : {0x10002070, 0x10002570}) {
        require(!w.invoke(entry, {0, 1}), "Null receiver");
        require(w.invoke(entry, {world_scratch, 0xffff}) == world_scratch, "Non-deleting destructor");
    }
    election.check(w);
    calendar(w, league);
    weekly(w, league);
    w.compare("Award screens");
    std::cout << w.checked_calls() << " calls through all award screens\n";
    w.check_corruption(scene.history() + 28);
}
} // namespace cm::checks::award_views

int main(int argc, char** argv) try {
    using namespace cm::checks;
    using namespace cm::checks::award_views;
    const bool league = argc == 3 && std::string_view(argv[2]) == "--league";
    require(argc == (league ? 3 : 2), "Expected a recorded week");
    auto s = std::make_unique<State>();
    load_match_snapshot(*s, argv[1]);
    map_world_scratch(*s, world_scratch, 0x10000);
    Cpu c(*s);
    c.set(2, toc);
    c.put16(c.toc(-0x7bb0) + 0x2c58, 0);
    screens(*s, league);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
