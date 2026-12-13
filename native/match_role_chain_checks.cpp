#include "match_eng_adapter.hpp"
#include "match_eng_space.hpp"
#include "match_pl_adapter.hpp"
#include "native_drawing.hpp"
#include "routine_check.hpp"
#include "semantic_io_checks.hpp"

namespace {
using namespace cm::semantic_io_checks;
constexpr std::uint32_t player = fixture + 0x100, match = fixture + 0x200,
                        role_table = fixture + 0x8000, pixels = fixture + 0x8100;
constexpr std::array<std::uint32_t, 3> entries{0x10289560, 0x102895a0, 0x102895e0};

std::unique_ptr<State> seed(unsigned index, int position, int side) {
    auto s = std::make_unique<State>();
    s->budget = UINT64_MAX;
    s->registers.fill(0xa5);
    s->memory.map(fixture, 0x8200);
    s->memory.map(stack - 0x90, 0xa0);
    s->pc = entries[index];
    s->wr<4>(4, stack);
    s->wr<4>(8, toc);
    s->wr<4>(12, player);
    s->wr<4>(4128, return_sentinel);
    s->memory.write<4>(player + 0x1a4, match);
    s->memory.write<1>(player + 0x19, index == 1 ? 0xff : position);
    s->memory.write<1>(player + 0x1a, index == 1 ? position : 0xff);
    s->memory.write<1>(player + 0x27, side);
    const auto slot = match + (index == 2 ? 0x793c : 0x7934) + std::uint32_t(side) * 4;
    s->memory.write<4>(slot, role_table);
    for (unsigned n = 0; n <= 10; ++n) s->memory.write<2>(role_table + n * 2, 0x8000 + n * 5);
    return s;
}

void run_role(State& s, unsigned index) {
    require(try_modern_match_pl(s, entries[index]), "missing production role route");
}

// The role lookups are native-first (2026-12-05). Check r4 as well for the
// full-image line scan. Ignore only r0, r5-r12, volatile CR fields, XER,
// CTR and generated temporaries. Compare every memory byte, PC and r2 save.
void free_volatile(const State& original, State& native) {
    for (const unsigned n : {0u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u}) native.wr<4>(n * 4, original.r<4>(n * 4));
    for (const unsigned field : {0u, 1u, 5u, 6u, 7u}) native.registers[2304 + field] = original.registers[2304 + field];
    for (const std::size_t byte : {1024u, 1025u, 1026u, 1027u, 1028u, 1029u, 4100u, 4101u, 4102u, 4103u})
        native.registers[byte] = original.registers[byte];
    native.wr<4>(4132, original.r<4>(4132));
    native.unique = original.unique;
}

void exact_return(const State& seed_state, unsigned index, bool drawing, bool corrupt = false) {
    auto original = clone(seed_state);
    auto native = clone(seed_state);
    NativeDrawingObserver observer;
    if (drawing) observer.register_surface(*native, pixels, 1, 1, 2, 16);
    match_family_run_original(*original, entries[index]);
    run_role(*native, index);
    free_volatile(*original, *native);
    if (corrupt) native->wr<4>(12, native->r<4>(12) ^ 1);
    bool mismatch = false;
    try {
        Image(*original).compare(*native, "role entry " + hex_address(entries[index]));
    } catch (const std::runtime_error&) {
        if (!corrupt) throw;
        mismatch = true;
    }
    require(mismatch == corrupt, "corrupted role result was accepted");
}

// Move an input into a saved word. The child must see the frame's live bytes.
void frame_alias() {
    auto s = seed(0, 3, 0);
    s->memory.write<4>(match + 0x7934, stack - 0x48 - 6);
    s->wr<4>(30 * 4, 0xbeef1234);
    exact_return(*s, 0, false);
}

// Change the position between the lower bound, upper bound and index
// reads. An observer is allowed to change the value seen on each read.
void changing_slot(unsigned index) {
    const auto address = player + (index == 1 ? 0x1a : 0x19);
    for (const unsigned change : {1u, 2u, 3u}) {
        auto original = seed(index, 3, 0);
        auto native = clone(*original);
        for (auto* s : {original.get(), native.get()}) {
            Effects effects;
            effects.state = s;
            unsigned positions = 0, matches = 0;
            effects.on_read = [&](State& target, Effects&, std::uint32_t at, unsigned) {
                if (at == player + 0x1a4) ++matches;
                if (at == address && ++positions == change)
                    target.memory.write<1>(address, change == 1 ? 0xff : change == 2 ? 11 : 10);
            };
            s->memory.date_observer = &effects;
            if (s == original.get()) match_family_run_original(*s, entries[index]);
            else run_role(*s, index);
            s->memory.date_observer = nullptr;
            require(positions == change && matches == 2, "role lookup lost an observed read");
        }
        free_volatile(*original, *native);
        Image(*original).compare(*native, "changing role slot");
    }
}

void probed_child() {
    auto s = seed(0, 3, 0);
    dispatch_probe = +[](State& state) {
        if (state.pc != 0x101e3d50) return false;
        state.wr<4>(12, 0x2345);
        state.pc = std::uint32_t(state.r<4>(4128));
        return true;
    };
    run_role(*s, 0);
    dispatch_probe = nullptr;
    require(s->r<4>(12) == 0x2345, "role lookup bypassed the dispatcher probe");
}

// A frame mapped in part: the original stores the wrapper's linkage words, then faults in the child's first spill
// (r31, before r30). The native arm must make the same stores in the same order and stop with the same fault; registers at a
// fault are not part of the native contract.
void partial_frame() {
    auto seed_state = seed(0, 3, 0);
    auto make_sparse = [&] {
        auto s = std::make_unique<State>();
        s->budget = seed_state->budget;
        s->registers = seed_state->registers;
        s->pc = seed_state->pc;
        s->memory.map(fixture, 0x8200);
        s->memory.copy_in(fixture, seed_state->memory.copy_out(fixture, 0x8200));
        s->memory.map(stack - 0x90, 0x4c);
        s->memory.map(stack - 0x40, 0x50);
        return s;
    };
    auto actual = make_sparse();
    auto expected = make_sparse();
    auto fault = [](State& s, bool original) {
        try {
            if (original) match_family_run_original(s, entries[0]); else run_role(s, 0);
        } catch (const std::runtime_error& e) { return std::string(e.what()); }
        throw std::runtime_error("fragmented frame failed to fault");
    };
    require(fault(*actual, false) == fault(*expected, true), "fragmented frame fault changed");
    require(actual->memory.read<4>(stack - 0x40) == stack, "fragmented frame lost its visible partial writes");
    expected->registers = actual->registers;
    expected->unique = actual->unique;
    expected->pc = actual->pc;
    Image(*expected).compare(*actual, "fragmented frame");
}

// Make the last active player a keeper, so the last call leaves both role
// frames intact even for a distance scan. Compare the production route to
// generated bodies for both modules, independently of the observer test.
void generated_scan(const State& initial, std::uint32_t scan_sp) {
    const auto entry = initial.pc;
    auto original = clone(initial);
    auto native = clone(initial);
    for (auto* s : {original.get(), native.get()}) {
        guest::Cpu c(*s);
        c.set(6, 8); // no player stands on this cell
        for (unsigned team = 0; team < 2; ++team) {
            const auto last = match + match_eng::players_at + team * match_eng::side_size + 19 * match_eng::player_size;
            c.put8(last + 0x19, 0);
        }
    }
    match_family_run_original(*original, entry);
    require(try_modern_match_eng(*native, entry), "missing production scan");
    const auto label = "scan " + hex_address(entry);
    guest::Cpu expected(*original), actual(*native);
    require(original->pc == return_sentinel && native->pc == return_sentinel, label + " did not return");
    if (entry == 0x101e4130) require(expected.r(4) == actual.r(4), label + " returned r4");
    require(expected.lr() == actual.lr() && expected.sp() == actual.sp() && expected.r(2) == actual.r(2) &&
            original->r<4>(guest::reg::r2_save) == native->r<4>(guest::reg::r2_save), label + " linkage mismatch");
    for (unsigned n = 13; n < 32; ++n) {
        require(expected.r(n) == actual.r(n), label + " preserved r" + std::to_string(n));
        if (n >= 14) require(original->r<8>(guest::reg::fpr(n)) == native->r<8>(guest::reg::fpr(n)), label + " preserved f" + std::to_string(n));
    }
    for (unsigned n = 2; n <= 4; ++n) require(expected.cr(n) == actual.cr(n), label + " preserved condition");
    if (entry == 0x101e3f10)
        require(original->r<8>(guest::reg::fpr(1)) == native->r<8>(guest::reg::fpr(1)), label + " returned distance");
    else require(expected.r(3) == actual.r(3), label + " returned value");
    for (const auto address : {stack + 8, scan_sp, scan_sp + 8, scan_sp - 0x40, scan_sp - 0x44,
                               scan_sp - 0x48, scan_sp - 0x38, scan_sp - 0x80})
        require(expected.u32(address) == actual.u32(address), label + " saved word " + hex_address(address));
    require(original->memory.mapped_ranges() == native->memory.mapped_ranges(), label + " mappings");
    for (const auto& [at, size] : original->memory.mapped_ranges()) {
        if (at == stack - 0x200) continue;
        require(original->memory.copy_out(at, size) == native->memory.copy_out(at, size), label + " memory mismatch");
    }
}

void guarded_scan(const State& initial, std::uint32_t frame_size) {
    const auto entry = initial.pc;
    // An unmapped spill must fault after the wrapper's two linkage stores.
    auto sparse = clone(initial);
    constexpr std::uint32_t caller = 0x60000800;
    const auto sp = caller - frame_size;
    sparse->memory.map(sp - 0x40, frame_size + 0x80);
    guest::Cpu c(*sparse);
    c.set(1, caller);
    bool fault = false;
    try { try_modern_match_eng(*sparse, entry); } catch (const std::runtime_error& error) {
        fault = std::string(error.what()) == "Unmapped data access at " + hex_address(sp - 0x44);
    }
    const auto first_link = entry == 0x101e4130 ? 0x101e4170u : entry == 0x101e3f10 ? 0x101e3f84u : 0x101e408cu;
    require(fault && c.u32(sp + 8) == first_link && c.u32(sp - 0x40) == sp, "partial role save changed");

    // Compare every byte and the sequence of retained saves. A general
    // observer and a read trace both have to see the entire scan.
    auto watched = clone(initial);
    Effects effects;
    effects.state = watched.get();
    watched->memory.observer = &effects;
    std::vector<std::pair<std::uint32_t, unsigned>> reads;
    watched->memory.read_trace = &reads;
    require(try_modern_match_eng(*watched, entry), "missing observed scan");
    watched->memory.observer = nullptr;
    watched->memory.read_trace = nullptr;
    const auto base = stack - frame_size;
    const auto first = std::ranges::find(effects.log, base + 8, &Effects::Access::address);
    const std::uint32_t saves[] = {base + 8, base - 0x40, base - 0x44, base - 0x48, base - 0x38, base - 0x80};
    require(std::distance(first, effects.log.end()) >= 6, "missing observed role stores");
    for (unsigned i = 0; i < 6; ++i)
        require(first[i].kind == 2 && first[i].size == 4 && first[i].address == saves[i], "role store order");
    require(!reads.empty(), "empty scan read trace");
    auto direct = clone(initial);
    require(try_modern_match_eng(*direct, entry), "missing unobserved scan");
    Image(*watched).compare(*direct, "unobserved scan " + hex_address(entry));
}

unsigned drawing_spatial_callers() {
    constexpr auto constants = fixture + 0x8800, distances = fixture + 0x8200;
    unsigned cases = 0, faults = 0;
    for (const auto entry : {0x101e4130u, 0x101e32e0u, 0x101e3f10u, 0x101e4020u}) for (unsigned side = 0; side < 2; ++side) {
        const auto scan_sp = stack - (entry == 0x101e4130 ? 0x50 : 0x60);
        for (unsigned scenario = 0; scenario < 7; ++scenario) {
            auto initial = seed(0, 3, 0);
            initial->memory.map(stack - 0x200, 0x170);
            initial->memory.map(stack + 0x10, 0x50);
            initial->memory.map(toc - 0x8000, 0x8000);
            initial->memory.map(fixture + 0x8200, 0x1000);
            guest::Cpu c(*initial);
            c.put32(toc - 0x52c4, constants);
            c.put32(toc - 0x52c8, constants);
            c.put32(toc - 0x6424, distances);
            c.put_f64(constants + 0x50, 0);
            c.put_f64(constants + 0x1b8, 2);
            c.put_f32(constants + 0xc, -3);
            c.put_f32(constants + 0xc8, 1000);
            for (unsigned y = 0; y < 9; ++y) for (unsigned x = 0; x < 9; ++x)
                c.put_f32(distances + y * 36 + x * 4, float(x + y));
            for (unsigned team = 0; team < 2; ++team) {
                c.put32(match + 0x7934 + team * 4, role_table);
                for (unsigned n = 0; n < 20; ++n) {
                    const auto actor = match + match_eng::players_at + team * match_eng::side_size + n * match_eng::player_size;
                    c.put8(actor + 0x19, n < 11 ? n : 0xff);
                    c.put8(actor + 0x27, team);
                    c.put8(actor + 0x2c, 0);
                    c.put8(actor + 0x105, n % 12);
                    c.put8(actor + 0x106, (n + team) % 9);
                    c.put32(actor + 0x1a4, match);
                }
            }
            for (unsigned n = 0; n < 11; ++n) c.put16(role_table + n * 2, n == 0 ? 1 : 0);
            const auto actor = match + match_eng::players_at + side * match_eng::side_size + 2 * match_eng::player_size;
            if (scenario == 1) c.put8(actor + 0x19, 11);
            if (scenario == 2) c.put32(actor + 0x1a4, 0);
            if (scenario == 3) c.put32(match + 0x7934 + side * 4, scan_sp - 0x48);
            if (scenario == 4) c.put32(match + 0x7934 + side * 4, 0xffe00000);
            if (scenario == 5) c.put32(toc - 0x6424, 0xffe00000);
            c.set({{3, match}, {4, side}, {5, 3}, {6, 4}, {7, 0}});
            c.set_lr(return_sentinel);
            initial->pc = entry;
            if (entry != 0x101e32e0 && scenario <= 2) generated_scan(*initial, scan_sp);
            if (entry != 0x101e32e0 && scenario == 0) guarded_scan(*initial, stack - scan_sp);
            auto expected = clone(*initial), actual = clone(*initial);
            NativeDrawingObserver old_drawing, new_drawing;
            const auto surface = scenario == 6 ? scan_sp - 0x44 : pixels;
            old_drawing.register_surface(*expected, surface, 1, 1, 2, 16);
            new_drawing.register_surface(*actual, surface, 1, 1, 2, 16);
            // The diagnostic forces the accepted dispatch route. The other
            // state uses the normal drawing-aware direct route when eligible.
            Effects observe;
            observe.state = expected.get();
            expected->memory.date_observer = &observe;
            const auto run = [entry](State& s) {
                try {
                    if (!try_modern_match_eng(s, entry)) throw std::runtime_error("missing spatial entry");
                    return std::string{};
                } catch (const std::runtime_error& error) { return std::string(error.what()); }
            };
            const auto old_stop = run(*expected), new_stop = run(*actual);
            require(old_stop == new_stop, "drawing spatial caller fault changed");
            const auto expected_fault = scenario == 4 || (scenario == 5 && entry != 0x101e4130);
            require(old_stop.empty() != expected_fault, "unexpected drawing spatial caller outcome");
            expected->memory.date_observer = nullptr;
            Image(*expected).compare(*actual, "drawing spatial caller " + std::to_string(cases++), !old_stop.empty());
            const auto left = old_drawing.snapshot(*expected, surface), right = new_drawing.snapshot(*actual, surface);
            require(left && right && left->background == right->background, "lost observed frame write");
            faults += !old_stop.empty();
            if (!old_stop.empty()) std::cout << hex_address(entry) << " side=" << side << " scenario=" << scenario
                                             << " partial=" << old_stop << '\n';
        }
    }
    require(faults == 14, "drawing spatial caller fault scenarios " + std::to_string(faults) + "/14");
    return cases;
}
}

int main() try {
    unsigned cases = 0;
    for (unsigned index = 0; index < entries.size(); ++index) {
        changing_slot(index);
        exact_return(*seed(index, 3, 0), index, false, true);
        for (int side : {-1, 0, 1, 2}) {
            for (int position : {-128, -1, 0, 3, 10, 11, 127}) {
                auto s = seed(index, position, side);
                exact_return(*s, index, false);
                exact_return(*s, index, true);
                cases += 2;
            }
        }
        auto s = seed(index, 3, 0);
        s->memory.write<4>(player + 0x1a4, 0);
        exact_return(*s, index, false);
        ++cases;
    }
    frame_alias();
    probed_child();
    partial_frame();
    const auto drawing_cases = drawing_spatial_callers();
    std::cout << cases << " generated role comparisons, alias, probe, partial fault and negative control; "
              << "18 generated and 6 observed/fragmented scans, " << drawing_cases << " drawing cases (14 partial faults)\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
