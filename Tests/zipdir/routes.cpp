#include "fixture.hpp"
#include "support/adapter_routes.hpp"
#include "zipdir_adapter.hpp"
#include "routine_check.hpp"

namespace cm::checks::zip {
namespace {

struct Probe {
    Word target, back;
    bool handle;
    unsigned hits = 0;
};
Probe* active;

bool intercept(State& s) {
    if (s.pc != active->target) return false;
    guest::Cpu c(s);
    require(!active->hits++ && c.lr() == active->back && c.r(2) == toc, "Wrong direct call probe context");
    if (!active->handle) return false;
    c.set(3, 0x814);
    c.finish();
    return true;
}

void probed_call(Word site, Word target, bool profile) {
    const auto index = owner::Index::find(target);
    for (bool handle : {false, true}) {
        auto state = input(site);
        auto& s = *state;
        Probe probe{target, site + 4, handle};
        Scope<Probe> watch(active, &probe);
        Scope<bool(State&)> instrument(dispatch_probe, intercept);
        auto& d = zipdir_diagnostics(s);
        routes::Arrival arrival;
        Scope<compat::RoutineObserver> observer(d.observer, &arrival);
        try {
            run_until(s, site + 4);
            require(handle && s.pc == site + 4 && guest::Cpu(s).r(3) == 0x814 && !d.calls[index] &&
                        !d.profile_original_calls[index],
                    "Handled dependency ran the owner");
        } catch (const routes::Arrival::Stop&) {
            require(!handle && s.pc == target && arrival.target == target && arrival.generated == profile,
                    "Declining probe lost the selected owner");
        }
        require(probe.hits == 1, "Direct call bypassed a dependency probe");
    }
}

bool reposition(State& s) {
    if (s.pc != file_seek) return false;
    guest::Cpu c(s);
    require(c.r(3) == stream && c.r(4) == 0x70008 && !c.r(5), "Seek to start of compressed data");
    c.set(3, 0);
    c.finish();
    return true;
}

void seek_tree(bool profile) {
    constexpr auto parent = owner::Index::find(seek_member), child = owner::Index::find(read_member);
    auto start = member(seek_member);
    guest::Cpu c(*start);
    c.set({{3, handle}, {4, 1}, {5, 0}});
    c.put32(record + 4, 3);
    c.put32(available, 4);
    c.put32(window, 0x41424344);
    Scope<bool(State&)> probe(dispatch_probe, reposition);
    auto reference = clone(*start);
    zipdir_diagnostics(*reference).original = true;
    run_until(*reference, return_sentinel);
    const Image expected(*reference);
    for (const auto choice : {parent, child, owner::Index::missing}) {
        auto state = clone(*start);
        auto& s = *state;
        auto& d = zipdir_diagnostics(s);
        if (choice != owner::Index::missing) d.entry_original.at(choice) = true;
        run_owner_until(s, return_sentinel);
        expected.compare(s, "Nested compressed seek");
        require(!d.resume && !d.original_body && !s.native_scope && d.calls == d.returns &&
                    s.memory.read<4>(handle + 8) == 3 && s.memory.read<1>(stack - 0x18) == 'B',
                "Compressed seek child effects");
        for (const auto slot : {parent, child}) {
            const bool generated = profile || choice == parent || choice == slot;
            const bool profiled = profile && choice != slot;
            const auto count = slot == parent ? 1u : 3u;
            require(d.calls[slot] == (!generated ? count : 0u) &&
                        d.original_calls[slot] == (generated && !profiled ? count : 0u) &&
                        d.profile_original_calls[slot] == (profiled ? count : 0u) && !d.exits[slot],
                    "Nested selection");
        }
    }
}

struct Writers final : MemoryObserver {
    explicit Writers(State& s) : s(s) {}
    State& s;
    std::vector<std::pair<Word, Word>> writes;
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word at, const std::uint8_t*, std::size_t) override {
        if (at >= stack - 0x100 && at < stack + 0x180) writes.emplace_back(at, s.pc);
    }
};

void stack_writers() {
    for (Word entry : {open_member, read_member, write_member, close_member, tell_member}) {
        auto start = member(entry);
        guest::Cpu c(*start);
        if (entry == open_member) c.set(6, 20);
        if (entry == write_member) c.set(6, 0);
        if (entry == tell_member) c.set(3, handle);
        if (entry == read_member) {
            c.set({{3, stack + 0x101}, {5, 5}});
            c.put32(window, 0x41834243);
            c.put32(available, 4);
        }
        std::vector<std::pair<Word, Word>> original;
        for (bool forced : {true, false}) {
            auto s = clone(*start);
            zipdir_diagnostics(*s).original = forced;
            Writers log(*s);
            Scope<MemoryObserver> observe(s->memory.date_observer, &log);
            run_until(*s, return_sentinel);
            require(!log.writes.empty(), "Missing frame writes");
            if (forced)
                original = log.writes;
            else
                require(log.writes == original, "Different stack writer sites at " + hex_address(entry));
        }
        if (entry == read_member) {
            require(std::ranges::count(original, std::pair{stack + 0x101, 0x10747be0u}) == 1 &&
                        std::ranges::count(original, std::pair{stack + 0x102, 0x10747b28u}) == 1,
                    "Missing distinct literal and repeated-byte writers");
        }
    }
}

struct WatchedByte final : MemoryObserver {
    explicit WatchedByte(Word at) { restrict_write_notifications(at, at + 1); }
    std::vector<std::pair<Word, std::uint8_t>> writes;
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word at, const std::uint8_t* bytes, std::size_t size) override {
        require(observes_write(at, size), "Write outside the selected interval");
        writes.emplace_back(at, bytes[size - 1]);
    }
};

void extraction_observers() {
    auto start = member(read_member);
    guest::Cpu c(*start);
    c.set({{3, output}, {5, 8}});
    c.put32(window, 0x42874255);
    c.put32(available, 4);
    // A single observed byte, even at the end of the range, requires
    // the same writes in the same order as the scalar stream.
    for (Word at : {output + 7, cursor + 3, handle + 19, handle + 24}) {
        auto run = [&](bool original) {
            auto state = clone(*start);
            zipdir_diagnostics(*state).original = original;
            WatchedByte watch(at);
            Scope<MemoryObserver> observe(state->memory.observer, &watch);
            run_until(*state, return_sentinel);
            return watch.writes;
        };
        const auto expected = run(true);
        require(!expected.empty() && run(false) == expected, "Missed an observed extraction write");
    }
}

void checks(bool profile) {
    stack_writers();
    extraction_observers();
    probed_call(0x100a56a4, unpack, profile);
    probed_call(0x10748294, read_directory, profile);
    probed_call(0x103d0128, open_member, profile);
    seek_tree(profile);
    routes::check_routes(
        owner::entries, [](State& s) -> auto& { return zipdir_diagnostics(s); }, try_modern_zipdir, 0x10748bb0, 6, 1628,
        profile);
}
} // namespace
} // namespace cm::checks::zip

int main(int argc, char** argv) try {
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    cm::semantic_io_checks::require(argc == (profile ? 2 : 1) && profile == cm::aot::match_pc_profile_enabled(),
                                    "Unexpected profile selection");
    cm::checks::zip::checks(profile);
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
