#include "fixture.hpp"
#include "compat/runtime/byte_leaf.hpp"
#include "support/adapter_routes.hpp"
#include "routine_check.hpp"
#include "training_manager_adapter.hpp"
#include "training_schedule_adapter.hpp"

namespace cm::checks::schedule {
namespace {
struct Watch final : MemoryObserver {
    State& state;
    std::vector<std::pair<Word, unsigned>> writes;
    unsigned reads = 0;
    bool transfer = false;
    explicit Watch(State& s, Word byte) : state(s) { restrict_write_notifications(byte, byte + 1); }
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word address, const std::uint8_t*, std::size_t size) override {
        require(state.native_scope != nullptr, "missing native scope at write");
        writes.emplace_back(address, size);
        if (transfer) {
            record_context_function(state, state.pc);
            record_context_frame(state, guest::Cpu(state).sp());
            complete_context_transfer(state);
        }
    }
    void read(Word, const std::uint8_t*, unsigned) override {
        require(state.native_scope != nullptr, "missing native scope at read");
        ++reads;
    }
};
Word opened;
void see_scope(State&, Word entry) {
    opened = entry;
}

void scalar_scopes() {
    constexpr Word limits = 0x103d5d10, coaching = 0x103d4e40, copy = stack - 0x48;
    for (Word entry : {read_level, limits, coaching}) {
        auto original = input(entry);
        guest::Cpu c(*original);
        c.set({{4, entry == limits ? path : 0}, {6, buffer}, {7, buffer + 2}});
        c.put32(toc - 0x4c84, plan);
        auto reference = clone(*original);
        training_manager_diagnostics(*reference).original = true;
        training_schedule_diagnostics(*reference).original = true;
        std::vector<std::pair<Word, unsigned>> reads;
        {
            Scope trace(reference->memory.read_trace, &reads);
            run_until(*reference, return_sentinel);
        }
        const Image expected(*reference);
        auto check = [&](State& s) {
            run_owner_until(s, return_sentinel);
            require(!s.native_scope, "leaked scalar scope");
            expected.compare(s, "scalar boundary " + hex_address(entry));
        };
        {
            auto state = clone(*original);
            decltype(reads) actual;
            Scope trace(state->memory.read_trace, &actual);
            check(*state);
            require(!reads.empty() && actual == reads, "scalar read order");
        }
        {
            auto state = clone(*original);
            opened = 0;
            Scope<void(State&, Word)> hook(native_scope_probe, see_scope);
            check(*state);
            require(opened == entry, "lost native scope probe");
        }
        {
            auto state = clone(*original);
            Watch watch(*state, 0);
            Scope<MemoryObserver> hook(state->memory.date_observer, &watch);
            check(*state);
            require(watch.reads > 0, "lost read notification");
        }
        // Watch a single byte of either output, including the last byte
        // of each divisor. No other scalar store should be reported.
        const unsigned bytes = entry == coaching ? 24 : 3;
        for (unsigned i = 0; i <= bytes; ++i) {
            auto state = clone(*original);
            Watch watch(*state, (entry == coaching ? copy : buffer) + i);
            Scope<MemoryObserver> hook(state->memory.observer, &watch);
            check(*state);
            decltype(watch.writes) wanted;
            if (entry == limits && (i == 0 || i == 2)) wanted.emplace_back(buffer + i, 1);
            if (entry == coaching && i < bytes) wanted.emplace_back(copy + (i & ~3u), 4);
            require(watch.writes == wanted, "wrong scalar notification range");
        }
    }
    auto interrupted = input(limits);
    auto& s = *interrupted;
    guest::Cpu c(s);
    c.set({{4, path}, {6, buffer}, {7, buffer + 2}});
    c.put8(buffer, 0xa7);
    Watch watch(s, buffer + 2);
    watch.transfer = true;
    Scope<MemoryObserver> hook(s.memory.observer, &watch);
    GuestDispatchScope caller(s, return_sentinel);
    try {
        try_modern_training_manager(s, limits);
        throw std::logic_error("missed transfer at first limit");
    } catch (const GuestContextTransfer& change) {
        const auto& d = training_manager_diagnostics(s);
        constexpr auto slot = training_manager::Index::find(limits);
        require(caller.resumes(change) && !s.native_scope && watch.writes.size() == 1 && c.u8(buffer) == 0xa7 &&
                    d.calls[slot] == 1 && d.exits[slot] == 1 && !d.returns[slot],
                "wrong limit unwind");
    }
#if defined(__arm64__)
    // The reporter could inspect an unmapped access before process exit.
    // Inspect the scope decision without actually touching the bad address.
    auto bounded = input(limits);
    bounded->memory.use_hardware_bounds();
    for (Word read : {plan, end})
        for (Word write : {buffer, end}) {
            compat::ByteLeafScope scope(*bounded, limits, {plan + 1, read}, {buffer + 1, write});
            require(bool(bounded->native_scope) == (read == end || write == end), "hardware fault scope");
        }
    require(!bounded->native_scope, "leaked hardware scope");
#endif
}

void continuations(bool profile) {
    const auto slot = training_schedule::Index::find(preset);
    for (Word target : {0x103d5fb4, 0x103d6008, 0x103d607c, 0x103d603c, 0x102065e0}) {
        auto reference = input(preset);
        guest::Cpu c(*reference);
        c.set(5, 2);
        c.put32(table + 8, target);
        auto active = clone(*reference);
        training_schedule_diagnostics(*reference).original = true;
        run_until(*reference, return_sentinel);
        run_owner_until(*active, return_sentinel);
        const auto& d = training_schedule_diagnostics(*active);
        require(d.returns[slot] == !profile && d.profile_original_calls[slot] == profile && !d.resume &&
                    !d.original_body,
                "preset continuation lost its owner");
        Image(*reference).compare(*active, "preset continuation " + hex_address(target));
    }
}

// Only the external open is intercepted. Clearing the header, dispatching
// the nested probe and unwinding both frames use their production owners.
bool refuse_open(State& state) {
    if (state.pc != 0x10739de0) return false;
    guest::Cpu c(state);
    require(c.lr() == 0x103d6c2c && c.r(3) == path && c.r(4) == pool + 0x1ae, "filter open boundary");
    c.set(3, 0);
    c.finish();
    return true;
}
struct Trace final : compat::RoutineObserver {
    std::vector<std::pair<Word, bool>> entries, returns;
    bool interrupt = false;
    struct Stop {};
    void enter(const State&, Word entry, bool original) override { entries.emplace_back(entry, original); }
    void leave(State&, Word entry, bool, bool returned) override {
        returns.emplace_back(entry, returned);
        if (interrupt && entry == probe) throw Stop{};
    }
};

void filter_routes(bool profile) {
    constexpr auto parent = training_schedule::Index::find(filter);
    constexpr auto child = training_schedule::Index::find(probe);
    Scope<bool(State&)> dispatch(dispatch_probe, refuse_open);
    auto original = input(filter);
    guest::Cpu(*original).set(3, path);
    auto baseline = clone(*original);
    training_schedule_diagnostics(*baseline).original = true;
    run_until(*baseline, return_sentinel);
    require(baseline->r<4>(12) == 2, "filter refused file");
    const Image expected(*baseline);
    for (auto selected : {parent, child, training_schedule::Index::missing}) {
        auto active = clone(*original);
        auto& d = training_schedule_diagnostics(*active);
        if (selected != training_schedule::Index::missing) d.entry_original.at(selected) = true;
        Trace trace;
        Scope<compat::RoutineObserver> observer(d.observer, &trace);
        run_until(*active, return_sentinel);
        expected.compare(*active, "filter selection");
        require(trace.entries.size() == 2 && trace.returns.size() == 2 && !d.original_body && !d.resume,
                "unbalanced probe");
        for (auto index : {parent, child}) {
            const auto entry = training_schedule::entries[index];
            const bool forced = selected == index;
            const bool generated = profile || forced || selected == parent;
            const bool profiled = profile && !forced;
            const auto order = unsigned(index == child);
            require(trace.entries[order] == std::pair{entry, generated} &&
                        trace.returns[1 - order] == std::pair{entry, true} &&
                        d.original_calls[index] == (generated && !profiled) &&
                        d.profile_original_calls[index] == profiled && d.returns[index] == !generated &&
                        d.calls[index] == !generated && !d.exits[index],
                    "nested schedule selector " + hex_address(entry));
        }
    }
    if (profile) return;
    auto active = clone(*original);
    auto& d = training_schedule_diagnostics(*active);
    Trace trace;
    trace.interrupt = true;
    Scope<compat::RoutineObserver> observer(d.observer, &trace);
    try {
        run_until(*active, return_sentinel);
        throw std::logic_error("missed interrupted probe");
    } catch (const Trace::Stop&) {
        require(d.exits[parent] == 1 && !d.returns[parent] && d.returns[child] == 1 && !d.exits[child] && !d.resume &&
                    !d.original_body && trace.returns.size() == 2 && trace.returns.back() == std::pair{filter, false},
                "interrupted probe unwind");
    }
}
} // namespace

void check_boundaries(bool profile) {
    if (!profile) scalar_scopes();
    continuations(profile);
    filter_routes(profile);
    std::cout << "Schedule continuations, nested selectors and interrupted return passed\n";
}
} // namespace cm::checks::schedule

int main(int argc, char** argv) try {
    using namespace cm::aot;
    using cm::semantic_io_checks::require;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(), "Unexpected profile selection");
    cm::checks::schedule::check_boundaries(profile);
    cm::checks::routes::check_routes(
        training_schedule::entries, [](State& s) -> auto& { return training_schedule_diagnostics(s); },
        try_modern_training_schedule, 0x103d6cc0, 1, 43, profile, {cm::checks::schedule::filter});
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
