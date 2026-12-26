#include "contract.hpp"
#include "routine_check.hpp"
#include "match_eng_adapter.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"

namespace cm::checks::attendance {
using namespace cm::checks::isolated;
enum class Fixture { normal, statistics, special, zero };
constexpr Word setup_entry = 0x101d1760;
Word player;

// Match snapshots have no file or dialog host. As in the setup checker,
// supply the lineup and player services on both sides. Leave attendance,
// distance, the random pool and all subsequent rating calculations live.
bool services(State& s) {
    guest::Cpu c(s);
    switch (s.pc) {
    case 0x10204d70: case 0x10746280: case 0x10742740: case 0x10494d20: c.set(3, 0); break;
    case 0x100e7920:
        if (c.r(3)) return false;
        c.set(3, 0);
        break;
    case 0x10082f90: c.set(3, player); break;
    case 0x102065f0: c.set(3, 11); break;
    case 0x10769b60: break;
    default: return false;
    }
    c.finish();
    return true;
}

struct Observation final : compat::RoutineObserver {
    Word output = 0;
    bool zero = false;
    unsigned calls = 0;
    void enter(const State& s, Word entry, bool) override {
        if (entry != calculate_entry) return;
        require(s.r<4>(guest::reg::lr) == 0x101d2618 && s.r<4>(20) == output, "Wrong match setup arguments");
        ++calls;
    }
    void leave(State& s, Word entry, bool, bool returned) override {
        if (entry != calculate_entry || !returned) return;
        guest::Cpu c(s);
        require(c.u32(output) == c.r(3), "Attendance output differs from return");
        // Isolate the caller's fallback after the real calculation. Leave
        // the separate return alone so a mix-up of these sources will fail.
        if (zero) c.put32(output, 0);
    }
};

auto setup(const State& seed, Fixture mode, bool original) {
    auto state = clone(seed);
    auto& s = *state;
    guest::Cpu c(s);
    const Word match = c.u32(c.r(3)), fixture = c.u32(match + 0x3118);
    const Word output = match + 0x7c5c, returned = match + 0xe0b4;
    const bool skip = mode == Fixture::statistics || mode == Fixture::special;
    c.put8(fixture + 0x40, 1);
    c.put32(fixture, mode == Fixture::statistics ? 0xfffffffe : 7);
    const auto code = c.u32(c.u32(fixture + 0x14));
    c.put32(c.toc(-0x7aa8), mode == Fixture::special ? code : code + 1);
    player = match + 0x311c + 0x2350 + 39 * 0x1c4;
    c.set({{3, match}, {4, fixture}, {5, 0}, {6, 0}, {7, 0}});
    c.set_lr(return_sentinel);
    s.pc = setup_entry;
    s.budget = s.executed + 50000000;
    const auto sp = c.sp();
    Observation observed;
    observed.output = output;
    observed.zero = mode == Fixture::zero;
    auto& d = match_attendance_diagnostics(s);
    d.original = original;
    d.observer = &observed;
    match_eng_run_rewrite(s, setup_entry);
    d.observer = nullptr;
    require(s.pc == return_sentinel && c.sp() == sp, "Setup return");
    require(observed.calls == unsigned(!skip), "Unexpected number of attendance calls");
    if (skip || observed.zero)
        require(c.u32(output) == 100 && c.u32(output + 4) == 90 && c.u32(output + 8) == 10, "Attendance fallback");
    require(skip ? !c.u32(returned) : c.u32(returned) > 0, "Separate attendance result");
    if (mode == Fixture::normal) require(c.u32(returned) == c.u32(output), "Stored match attendance");
    return state;
}
void verify_setup(const State& seed) {
    dispatch_probe = services;
    for (auto mode : {Fixture::normal, Fixture::statistics, Fixture::special, Fixture::zero}) {
        auto original = setup(seed, mode, true), modern = setup(seed, mode, false);
        compare_family(match_attendance_diagnostics(*original), match_attendance_diagnostics(*modern), "Setup routes");
        memory(*original, *modern, "Setup");
        require(original->r<4>(guest::reg::gpr(3)) == modern->r<4>(guest::reg::gpr(3)), "Setup return value");
    }
}
} // namespace cm::checks::attendance

int main(int argc, char** argv) try {
    using namespace cm::checks::attendance;
    require(argc == 2, "Expected the play snapshot");
    auto seed = std::make_unique<State>();
    load_match_snapshot(*seed, argv[1]);
    require(seed->pc == 0x1021b860, "Expected a referee decision");
    set_match_turbo_enabled(false);
    verify_setup(*seed);
    std::cout << "Setup with both attendance routes: normal, statistics, special competition and zero output\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
