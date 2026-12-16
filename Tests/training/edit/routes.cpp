#include "fixture.hpp"
#include "support/adapter_routes.hpp"
#include "training_edit_session_adapter.hpp"

namespace cm::checks::edit {
namespace {
constexpr auto parent = training_edit_session::Index::find(discard);
constexpr auto child = training_edit_session::Index::find(element);

struct FrameWrite final : MemoryObserver {
    State& state;
    bool changed = false;
    explicit FrameWrite(State& s) : state(s) { restrict_write_notifications(stack - 0x3d, stack - 0x3c); }
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word at, const std::uint8_t*, std::size_t size) override {
        require(!changed && at == stack - 0x40 && size == 4, "destructor frame store");
        changed = true;
        guest::Cpu(state).put32(stack - 4, 0x177ee34);
    }
};

void frame_accesses() {
    auto initial = input(element);
    guest::Cpu(*initial).set(4, 0xffffffff);
    for (bool original : {true, false}) {
        auto s = clone(*initial);
        training_edit_session_diagnostics(*s).original = original;
        FrameWrite watch(*s);
        {
            Scope<MemoryObserver> observer(s->memory.observer, &watch);
            run_owner_until(*s, return_sentinel);
        }
        require(watch.changed && guest::Cpu(*s).r(31) == 0x177ee34, "lost write observer or stale register");
        s = clone(*initial);
        training_edit_session_diagnostics(*s).original = original;
        std::vector<std::pair<Word, unsigned>> reads;
        Scope trace(s->memory.read_trace, &reads);
        run_owner_until(*s, return_sentinel);
        require(reads == decltype(reads){{stack + 8, 4}, {stack - 4, 4}}, "lost frame restores");
    }
}

struct Cleanup final : compat::RoutineObserver {
    struct Stop {};
    std::vector<std::pair<Word, bool>> entries, returns;
    unsigned stop = 0;
    void enter(const State& s, Word entry, bool original) override {
        if (entry == element) {
            require(!entries.empty() && entries.size() <= 11 &&
                        s.r<4>(12) == draft + 0x190 + (11 - entries.size()) * 152 && s.r<4>(16) == 0xffffffff &&
                        s.r<4>(8) == toc,
                    "array callback order or arguments");
        }
        entries.emplace_back(entry, original);
    }
    void leave(State&, Word entry, bool, bool returned) override {
        returns.emplace_back(entry, returned);
        if (entry == element && returns.size() == stop) throw Stop{};
    }
};

void cleanup_routes(bool profile) {
    auto initial = input(discard);
    guest::Cpu c(*initial);
    c.set(4, 0);
    c.put32(0x108b930c, element);
    c.put32(0x108b9310, toc);
    auto baseline = clone(*initial);
    training_edit_session_diagnostics(*baseline).original = true;
    run_until(*baseline, return_sentinel);
    const Image expected(*baseline);
    for (const auto selected : {parent, child, training_edit_session::Index::missing}) {
        for (const bool storage : {false, true}) {
            auto active = clone(*initial);
            auto& d = training_edit_session_diagnostics(*active);
            active->cpp_object_storage_entry_original[3] = storage;
            if (selected != training_edit_session::Index::missing) d.entry_original.at(selected) = true;
            Cleanup trace;
            Scope<compat::RoutineObserver> observer(d.observer, &trace);
            run_owner_until(*active, return_sentinel);
            expected.compare(*active, "array cleanup selector");
            require(trace.entries.size() == 12 && trace.returns.size() == 12 && !d.original_body && !d.resume &&
                        active->cpp_object_storage_original_calls[3] == storage &&
                        active->cpp_object_storage_returns[3] == !storage,
                    "array route counters");
            for (unsigned i = 0; i < 12; ++i) {
                const auto slot = i ? child : parent;
                const auto entry = i ? element : discard;
                const bool generated = profile || selected == parent || selected == slot;
                const bool profiled = profile && selected != slot;
                const auto count = i ? 11u : 1u;
                require(trace.entries[i] == std::pair{entry, generated} &&
                            trace.returns[11 - i] == std::pair{entry, true} &&
                            d.original_calls[slot] == (generated && !profiled ? count : 0) &&
                            d.profile_original_calls[slot] == (profiled ? count : 0) &&
                            d.returns[slot] == (generated ? 0 : count) && d.calls[slot] == d.returns[slot] &&
                            !d.exits[slot],
                        "incorrect destructor selection");
            }
        }
    }
    for (bool force : {false, true}) {
        auto active = clone(*initial);
        auto& d = training_edit_session_diagnostics(*active);
        d.entry_original[parent] = force;
        Cleanup trace;
        trace.stop = 3;
        Scope<compat::RoutineObserver> observer(d.observer, &trace);
        try {
            run_until(*active, return_sentinel);
            throw std::logic_error("missed interrupted array cleanup");
        } catch (const Cleanup::Stop&) {
            require(trace.entries.size() == 4 && trace.returns.size() == 4 &&
                        trace.returns.back() == std::pair{discard, false} && !d.returns[parent] &&
                        d.exits[parent] == (!force && !profile) && !d.resume && !d.original_body &&
                        !active->native_scope,
                    "interrupted destructor unwind");
        }
    }
    std::cout << "Array order, nested selectors and interrupted cleanup passed\n";
}
} // namespace
} // namespace cm::checks::edit

int main(int argc, char** argv) try {
    using namespace cm::aot;
    using cm::semantic_io_checks::require;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(), "Unexpected profile selection");
    cm::checks::edit::frame_accesses();
    cm::checks::edit::cleanup_routes(profile);
    cm::checks::routes::check_routes(training_edit_session::entries,
                                     [](State& s) -> auto& { return training_edit_session_diagnostics(s); },
                                     try_modern_training_edit_session, 0x103cfe50, 0, 23, profile,
                                     {cm::checks::edit::discard, cm::checks::edit::element});
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
