#include "file_open_adapter.hpp"
#include "file_controller_fixture.hpp"
#include "file_path_adapter.hpp"
#include "routine_check.hpp"
#include "support/return_comparison.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"
#include "guest_abi.hpp"

namespace cm::checks::files {
using namespace cm::checks::isolated;
using guest::Cpu;
using file_controller_checks::FileModel;

// Keep the controller, string routines and stream close live. Only the
// platform imports operate on simulated files.
struct Disk final : FilePathBoundaryObserver {
    FileModel model;
    std::vector<std::string> imports;
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        imports.emplace_back(name);
        if (std::string_view(name) == "CarbonLib::FSpCreate") {
            Cpu c(s);
            const auto leaf = FileModel::pascal(s, c.r(3) + 6);
            require(!model.find(leaf) && c.r(6) == ~0u, "Unexpected creation");
            model.files[unsigned(model.files.size()) + 8] = {leaf, 0, c.r(5), c.r(4), true};
            c.set(3, 0);
            c.finish();
            return true;
        }
        require(model.dispatch(s, name), std::string("Unhandled file import ") + name);
        return true;
    }
};

struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    Disk disk;

    Run(const State& initial, bool original, bool observe)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()) {
        auto& s = *state;
        auto& d = file_open_diagnostics(s);
        d.original = original;
        if (observe) d.observer = &trace;
        Scope<FilePathBoundaryObserver> observer(s.file_path_observer, &disk);
        s.budget = s.executed + 3000000;
        map_world_scratch(s, world_scratch, 0x1000);
        Cpu c(s);
        c.set(2, toc);
        const auto top = c.sp();
        const auto invoke = [&](Word entry, std::initializer_list<Word> args) {
            unsigned arg = 3;
            for (Word v : args) c.set(arg++, v);
            c.set_lr(return_sentinel);
            s.pc = entry;
            if (observe) run_until(s, return_sentinel);
            else run_owner_until(s, return_sentinel);
            require(c.sp() == top && c.r(2) == toc && s.pc == return_sentinel &&
                    !s.dispatch_scope && !s.native_scope, "File return " + hex_address(entry));
            return c.r(3);
        };
        const auto put = [&](Word at, const std::string& value) {
            s.memory.copy_in(at, {value.begin(), value.end()});
            c.put8(at + value.size(), 0);
            return at;
        };
        const auto exercise = [&](const std::string& name, const std::string& mode) {
            const auto handle = invoke(0x10739de0, {put(world_scratch, name), put(world_scratch + 0x200, mode)});
            require(handle && disk.model.find(name) == disk.model.opened, "Failed to open " + name);
            require(invoke(0x107766f0, {handle}) == 0, "Failed to close " + name);
        };
        exercise("live.dat", "rb");
        exercise("news.txt", "wb");
        exercise("news.txt", "a");
        exercise("season.sav", "wb");
        const auto& text = disk.model.files.at(disk.model.find("news.txt"));
        require(text.type == 0x54455854 && text.creator == 0x43574945, "Text metadata");
        require(disk.model.files.at(disk.model.find("season.sav")).type == 0x2e736176, "Save metadata");
    }
};

void verify(const State& seed) {
    Run reference(seed, true, true), modern(seed, false, true), plain(seed, false, false);
    const auto& expected = file_open_diagnostics(*reference.state);
    require(expected.original_calls[0] == 4 && expected.original_calls[1] == 3, "Path conversions");
    for (auto* run : {&modern, &plain}) {
        compare_family(expected, file_open_diagnostics(*run->state), "File routes");
        require(reference.disk.imports == run->disk.imports && reference.disk.model == run->disk.model,
                "File operations");
        memory(*reference.state, *run->state, "World");
    }
    require(reference.trace.events.size() == modern.trace.events.size(), "Incomplete family trace");
    for (std::size_t i = 0; i < reference.trace.events.size(); ++i) {
        const auto& a = reference.trace.events[i];
        const auto& b = modern.trace.events[i];
        require(a.pc == b.pc && a.entry == b.entry && a.enter == b.enter, "Call order");
        abi(a.registers, b.registers, a.entry, a.enter, "World " + std::to_string(i) +
              (a.enter ? " enter " : " leave ") + hex_address(a.entry) + " PC " + hex_address(a.pc));
    }
    std::cout << "File open, " << reference.trace.events.size()/2
              << " calls, " << reference.disk.imports.size() << " imports\n";
}
}
int main(int argc, char** argv) try {
    using namespace cm::checks::files;
    require(argc == 2, "Expected a captured world");
    auto seed = std::make_unique<State>();
    load_match_snapshot(*seed, argv[1]);
    verify(*seed);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
