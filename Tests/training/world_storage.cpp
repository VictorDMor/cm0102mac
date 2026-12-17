// Exercise the manager, schedule constructors and allocator as a unit.
// Only file transfers, folder lookup and error dialogs are controlled.
// The archive lives entirely in the checker, outside any career directory.
#include "world_trace.hpp"
#include "tape.hpp"
#include "routine_check.hpp"
#include "code_fragment_adapter.hpp"
#include "allocator_internal.hpp"

namespace cm::checks::training::world {
namespace {
constexpr Word copy = work + 0x3000, file = work + 0x1400, handle = work + 0x1410;
using Bytes = std::vector<std::uint8_t>;
struct Archive final : CodeFragmentBoundaryObserver, AllocatorBoundaryObserver {
    struct Event {
        Word target;
        decltype(State::registers) registers;
        bool operator==(const Event&) const = default;
    };
    std::vector<Event> log;
    std::vector<Bytes> blocks;
    Bytes folder;
    bool writing = true;
    Word first_address = 0, reads = 0, closed_count = 0, dialogs = 0, fail_at = 0;

    std::vector<Word> released;
    void enter(const State& s, Word entry, bool) override {
        if (entry == deallocate) {
            const auto address = s.r<4>(12), back = s.r<4>(4128);
            require(!fail_at || !first_address || address != first_address, "Failed assignment table was released");
            // The default schedules also destroy temporary objects. Count
            // the manager's two free sites separately and trace every free.
            if (back == 0x103d0030 || back == 0x103d0048) released.push_back(address);
        }
        if (entry == alloc || entry == deallocate || entry == 0x10775200) log.push_back({entry, s.registers});
    }
    void leave(State&, Word, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        if (std::string_view(name) != "CarbonLib::FSMakeFSSpec") return false;
        guest::Cpu c(s);
        require(!c.r(3) && !c.r(4) && c.lr() == 0x103cff38 && folder.empty(), "Training folder lookup");
        folder = s.memory.copy_out(c.r(5), 1 + c.u8(c.r(5)));
        log.push_back({s.pc, s.registers});
        c.set(3, 0);
        c.finish();
        return true;
    }
    Word call(State& s) {
        guest::Cpu c(s);
        log.push_back({s.pc, s.registers});
        switch (s.pc) {
        case open_section:
            require(c.r(3) == file && c.r(4) == c.toc(-0x4c78) + 0x5f && c.r(5) == writing && c.r(6) == 22 &&
                        c.r(7) == 4,
                    "Training section identity");
            return handle;
        case close_section:
            require(c.u32(c.r(3)) == handle, "Training section close");
            c.put32(c.r(3), 0);
            ++closed_count;
            return 0;
        case write_rows:
        case read_rows: {
            const auto size = c.r(4), n = c.r(5);
            require(writing == (s.pc == write_rows) && c.r(6) == handle && n && n <= 250000 && size && size <= 152,
                    "Training transfer arguments");
            if (writing)
                blocks.push_back(s.memory.copy_out(c.r(3), n * size));
            else {
                const auto& bytes = blocks.at(reads++);
                require(bytes.size() == n * size, "Mismatched training read shape");
                if (reads == 1) first_address = c.r(3);
                if (reads == fail_at) {
                    s.memory.copy_in(c.r(3), Bytes(bytes.begin(), bytes.end() - 1));
                    return n - 1;
                }
                s.memory.copy_in(c.r(3), bytes);
            }
            return n;
        }
        case 0x10768810:
            return work;
        case popup:
            ++dialogs;
            return 0;
        default:
            throw std::logic_error("Unexpected training file service");
        }
    }
};
Archive* active = nullptr;
bool route(State& s) {
    switch (s.pc) {
    case open_section:
    case close_section:
    case read_rows:
    case write_rows:
    case 0x10768810:
    case popup:
        break;
    default:
        return false;
    }
    const auto result = active->call(s);
    guest::Cpu c(s);
    c.set(3, result);
    c.finish();
    return true;
}
void execute(State& s, Archive& archive, Trace& trace, Word entry, Word self, Word source) {
    Scope<Archive> service(active, &archive);
    Scope<bool(State&)> probe(dispatch_probe, route);
    Scope<AllocatorBoundaryObserver> heap(s.allocator_observer, &archive);
    Scope<CodeFragmentBoundaryObserver> imports(s.code_fragment_observer, &archive);
    Scope<compat::RoutineObserver> observe(training_manager_diagnostics(s).observer, &trace);
    Scope<compat::RoutineObserver> schedules(training_schedule_diagnostics(s).observer, &trace);
    Scope<compat::RoutineObserver> edits(training_edit_session_diagnostics(s).observer, &trace);
    guest::Cpu c(s);
    s.pc = entry;
    s.budget = s.executed + 20'000'000;
    c.set({{3, self}, {4, source}});
    c.set_lr(return_sentinel);
    const auto top = c.sp();
    run_until(s, return_sentinel);
    require(c.sp() == top && s.pc == return_sentinel, "Training storage return");
}
struct Session {
    std::unique_ptr<State> state;
    Archive archive;
    Trace trace;
    TrainingManagerDiagnostics& d;
    explicit Session(const State& input, bool original)
        : state(clone(input)), trace(original || match_pc_profile_enabled()), d(training_manager_diagnostics(*state)) {
        d.original = original;
        training_schedule_diagnostics(*state).original = original;
        training_edit_session_diagnostics(*state).original = original;
        map_world_scratch(*state, copy, 0x7000);
    }
    void save(const World& world) {
        auto& s = *state;
        guest::Cpu c(s);
        // A partially filled position list serializes the entire allocation.
        c.put32(world.manager + 0x632c, reserved);
        c.put32(world.manager + 0x6330, 2);
        c.put32(world.manager + 0x6334, 4);
        for (Word i = 0; i < 4; ++i) {
            c.put32(reserved + 8 * i, world.index + i);
            c.put32(reserved + 8 * i + 4, 0x8000ac18 + i);
        }
        execute(s, archive, trace, write_manager, world.manager, file);
        const auto m = world.manager;
        const std::vector<Bytes> expected{s.memory.copy_out(c.u32(m + 0x6328), 8 * c.u32(c.toc(-0x74d4))),
                                          s.memory.copy_out(m + 0x67b8, 2),
                                          s.memory.copy_out(m, 0x6328),
                                          s.memory.copy_out(m + 0x6334, 4),
                                          s.memory.copy_out(reserved, 32),
                                          s.memory.copy_out(m + 0x6338, 0x480)};
        require(c.r(3) == 1 && archive.closed_count == 1 && archive.blocks == expected, "Training save layout");
    }
    void construct(Word fail_at, bool fresh) {
        auto& s = *state;
        guest::Cpu c(s);
        archive.writing = false;
        archive.fail_at = fail_at;
        execute(s, archive, trace, create_manager, copy, fresh ? 0 : file);
        require(c.r(3) == copy && c.u32(copy + 0x6328) && archive.folder.size() > 1, "Manager construction");
        if (fresh || fail_at) {
            require(!c.u16(copy + 0x67b8) && archive.closed_count == 1 && archive.reads == fail_at &&
                        archive.dialogs == unsigned(!fresh),
                    "Expected fresh manager after load failure");
            if (fail_at) {
                // A failed load does not close its handle. Default setup
                // replaces the first assignment table without releasing it.
                require(archive.first_address && archive.first_address != c.u32(copy + 0x6328) &&
                            c.u8(c.toc(-0x7bac)) == 0,
                        "Failed read lost its original effects");
            }
        } else {
            const auto& b = archive.blocks;
            require(archive.closed_count == 2 && archive.reads == 6 && !archive.dialogs && c.u32(copy + 0x6330) == 4 &&
                        c.u32(copy + 0x6334) == 4 && s.memory.copy_out(c.u32(copy + 0x6328), b[0].size()) == b[0] &&
                        s.memory.copy_out(copy + 0x67b8, 2) == b[1] && s.memory.copy_out(copy, 0x6328) == b[2] &&
                        s.memory.copy_out(c.u32(copy + 0x632c), 32) == b[4] &&
                        s.memory.copy_out(copy + 0x6338, 0x480) == b[5],
                    "Training load layout");
        }
    }
    void destroy() {
        guest::Cpu c(*state);
        std::vector<Word> live{c.u32(copy + 0x6328)};
        if (const auto positions = c.u32(copy + 0x632c)) live.push_back(positions);
        execute(*state, archive, trace, destroy_manager, copy, 0);
        require(archive.released == live, "Unexpected manager frees");
        if (archive.fail_at) {
            const auto address = archive.first_address;
            // This capture uses an arena block, whose header precedes the
            // assignment rows. It stays busy even after manager teardown.
            const auto header = c.u32(address - 8);
            require((c.u32(address - 4) & 1) && (header & allocator::in_use) &&
                        (header & allocator::size_mask) >= archive.blocks.front().size() + 8,
                    "Failed load did not retain its original assignment allocation");
        }
        require(c.r(3) == copy && !c.u32(copy + 0x6328) && !c.u32(copy + 0x632c), "Manager teardown");
    }
};

void cycle(const State& input, const World& world, Word fail_at, bool fresh = false) {
    Session a(input, true), b(input, false);
    const auto compare = [&](const std::string& label) {
        require(a.archive.log == b.archive.log && a.archive.blocks == b.archive.blocks &&
                    a.archive.folder == b.archive.folder && a.trace.events == b.trace.events,
                label + " storage trace");
        require(a.d.original_calls == (match_pc_profile_enabled() ? b.d.profile_original_calls : b.d.returns) &&
                    b.d.calls == b.d.returns,
                label + " storage counters");
        compare_children(*a.state, *b.state, label);
        Image(*a.state).compare(*b.state, label);
    };
    a.save(world);
    b.save(world);
    compare("Save");
    a.construct(fail_at, fresh);
    b.construct(fail_at, fresh);
    compare("Construct");
    require(training_schedule_diagnostics(*a.state).original_calls.at(training_schedule::Index::find(0x103d5f10)) ==
                167,
            "Missing schedule constructors");
    a.destroy();
    b.destroy();
    compare("Release");
    require(training_edit_session_diagnostics(*a.state).original_calls.at(
                training_edit_session::Index::find(0x103cf850)) == 167,
            "Missing schedule destructors");
    for (auto entry : {write_manager, create_manager, destroy_manager, fresh ? allocation : read_manager})
        require(a.d.original_calls.at(training_manager::Index::find(entry)) == 1, "Missing composed storage route");
    std::cout << "Storage fail-at=" << fail_at << " fresh=" << fresh << " boundaries=" << a.trace.events.size() / 2
              << " services=" << a.archive.log.size() << std::endl;
}
} // namespace
void storage(const State& input, const World& world) {
    cycle(input, world, 0);
    cycle(input, world, 0, true);
    for (Word block = 1; block <= 6; ++block) cycle(input, world, block);
}
} // namespace cm::checks::training::world
