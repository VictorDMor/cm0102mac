#include "fixture.hpp"
#include "forward_copy_adapter.hpp"
#include "support/adapter_routes.hpp"

namespace cm::checks::copy {
namespace {
struct Surface final : MemoryObserver {
    std::vector<Word> seen;
    explicit Surface(bool overlap) {
        const auto first = destination + (overlap ? 3 : 8);
        restrict_write_notifications(first, first + 2);
    }
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word at, const std::uint8_t*, std::size_t size) override {
        require(size == 1, "Merged observed stores");
        seen.push_back(at);
    }
};

std::string run(State& s, bool force, bool profile) {
    auto& d = forward_copy_diagnostics(s);
    d.original = force;
    std::string stop;
    try {
        run_owner_until(s, return_sentinel);
    } catch (const std::runtime_error& error) {
        stop = error.what();
    }
    const bool rewritten = !force && !profile;
    require(d.calls[0] == rewritten && d.returns[0] == (rewritten && stop.empty()) &&
                d.exits[0] == (rewritten && !stop.empty()) && d.original_calls[0] == force &&
                d.profile_original_calls[0] == (!force && profile) && !d.resume && !d.original_body,
            "Wrong forward copy dispatch");
    return stop;
}

void budgets(bool profile) {
    // Every partial byte, a failed load/store, the last branch and the return.
    for (const auto [to, from, count] : {std::array{destination, source, 4u},
                                         {source + 1, source, 4u},
                                         {end - 2, source, 4u},
                                         {destination, end - 2, 4u},
                                         {0u, source, 4u},
                                         {destination, end, 0u}}) {
        for (Word budget = 0; budget <= 32; ++budget) {
            auto expected = input(to, from, count);
            expected->budget = budget;
            auto active = clone(*expected);
            const auto stop = run(*expected, true, profile);
            require(stop == run(*active, false, profile), "Different interruption");
            // A conditional return finishes within its starting block. A
            // partial copy faults on its third load/store (step 18).
            const bool fault = to == end - 2 || from == end - 2;
            const Word required = !to ? 1 : !count ? 3 : fault ? 19 : 31;
            if (budget < required)
                require(stop == "Native instruction budget exhausted", "Missed budget");
            else if (fault)
                require(stop.starts_with("Unmapped data access"), "Missed fault");
            else
                require(stop.empty(), "Unexpected interruption");
            require(expected->executed == active->executed, "Different budget charge");
            Image(*expected).compare(*active, "Stopped forward copy");
        }
    }
}

void observers(bool profile) {
    for (bool overlap : {false, true}) {
        auto expected = input(destination, source, 8);
        auto active = clone(*expected);
        require(run(*expected, true, profile).empty(), "Original copy failed");
        Surface observer(overlap);
        {
            Scope<MemoryObserver> hook(active->memory.observer, &observer);
            require(run(*active, false, profile).empty(), "Observed copy failed");
        }
        require(observer.seen == (overlap ? std::vector<Word>{destination + 3, destination + 4} : std::vector<Word>{}),
                "Wrong surface writes");
        Image(*expected).compare(*active, "Observed copy");
    }
    auto s = input(destination, source, 5);
    std::vector<std::pair<Word, unsigned>> reads;
    Scope hook(s->memory.read_trace, &reads);
    require(run(*s, false, profile).empty() && reads.size() == 5, "Missing read trace");
    for (Word i = 0; i < 5; ++i) require(reads[i] == std::pair{source + i, 1u}, "Wrong read trace");
}
} // namespace
} // namespace cm::checks::copy

int main(int argc, char** argv) try {
    using namespace cm::aot;
    using cm::semantic_io_checks::require;
    const bool profile = argc == 2 && std::string_view(argv[1]) == "--profile";
    require(argc == (profile ? 2 : 1) && profile == match_pc_profile_enabled(), "Unexpected profile selection");
    cm::checks::routes::check_routes(
        forward_copy::entries, [](State& s) -> auto& { return forward_copy_diagnostics(s); }, try_modern_forward_copy,
        0x10771150, 0, 63, profile);
    cm::checks::copy::budgets(profile);
    cm::checks::copy::observers(profile);
    std::cout << "198 budget and fault comparisons, passive surfaces and read tracing passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
