#pragma once
#include "family_trace.hpp"
#include "guest_abi.hpp"
#include "rng_core_adapter.hpp"
#include "rule_fixes.hpp"

namespace cm::checks::isolated {
// Exercise the generated route, the observed rewrite and an unobserved
// production path on three independent copies of a captured world.
enum class RandomDraws { forbidden, compare };
// In a play regression the expected results come from fixture assertions.
// Run the corrected owner with both RNG routes and with tracing off.
enum class WorldRules { equivalence, play };
// For calls through a real caller, count the nested family member.
struct ExpectedCalls {
    Word entry = 0;
    unsigned count = 1;
};
template <const auto& Entries, compat::FamilyDiagnostics<Entries.size()>& (*Diagnostics)(State&),
          RandomDraws Draws = RandomDraws::forbidden>
class DeterministicWorld {
    struct Run {
        std::unique_ptr<State> state;
        FamilyTrace trace;
        const bool observed;
        Run(const State& s, bool reference, bool watched, std::uint64_t budget, WorldRules rules)
            : state(clone(s)), trace((reference && rules == WorldRules::equivalence) || match_pc_profile_enabled()),
              observed(watched) {
            auto& d = Diagnostics(*state);
            d.original = reference && rules == WorldRules::equivalence;
            if (watched) d.observer = &trace;
            state->rng_original = reference;
            state->rng_trace = watched;

            state->budget = state->executed + budget;
        }
        Word invoke(Word root, std::initializer_list<Word> args) {
            auto& s = *state;
            guest::Cpu c(s);
            const auto top = c.sp();
            unsigned arg = 3;
            for (auto value : args) c.set(arg++, value);
            c.set_lr(return_sentinel);
            s.pc = root;
            if (observed)
                run_until(s, return_sentinel);
            else
                run_owner_until(s, return_sentinel);
            require(s.pc == return_sentinel && c.sp() == top && c.r(2) == toc && !s.dispatch_scope && !s.native_scope,
                    "Family return");
            return c.r(3);
        }
        std::uint64_t count(Word entry) const {
            const auto& d = Diagnostics(*state);
            return (d.original                   ? d.original_calls
                    : match_pc_profile_enabled() ? d.profile_original_calls
                                                 : d.returns)
                .at(compat::EntryIndex<Entries>::find(entry));
        }
        void compare(const Run& other, const std::string& label, WorldRules rules) const {
            const auto& a = Diagnostics(*state);
            const auto& b = Diagnostics(*other.state);
            if (rules == WorldRules::equivalence) compare_family(a, b, label + " routes");
            else {
                constexpr std::array<std::uint64_t, Entries.size()> zero{};
                const auto direct = [&](const auto& d) {
                    return !d.original && !d.resume && !d.original_body && d.calls == d.returns &&
                           d.exits == zero && d.original_calls == zero && d.profile_original_calls == zero;
                };
                require(direct(a) && direct(b) && a.calls == b.calls, label + " play routes");
            }
            if (observed && other.observed) {
                require(!trace.events.empty() && trace.events == other.trace.events, label + " call and return registers");
                require(state->rng_ordered_digest == other.state->rng_ordered_digest, label + " RNG order");
            }
            require(!other.state->rng_original_resume, label + " unexpected RNG resume");
            constexpr decltype(State::rng_calls) zero{};
            require(state->rng_calls == zero && other.state->rng_original_calls == zero &&
                        state->rng_original_calls == other.state->rng_calls, label + " RNG routes");
            if constexpr (Draws == RandomDraws::forbidden)
                require(state->rng_original_calls == zero, label + " unexpected RNG draw");
        }
    };

    const WorldRules rules;
    Run reference, modern, plain;

public:
    explicit DeterministicWorld(const State& initial, std::uint64_t budget = 50'000'000)
        : DeterministicWorld(initial, WorldRules::equivalence, budget) {}
    DeterministicWorld(const State& initial, WorldRules rules, std::uint64_t budget = 50'000'000)
        : rules(rules), reference(initial, true, true, budget, rules), modern(initial, false, true, budget, rules),
          plain(initial, false, false, budget, rules) {
        if (rules == WorldRules::play)
            require(rule_fixes_enabled() && !match_pc_profile_enabled(), "Expected corrected production route");
    }

    State& state() { return *modern.state; }
    Word invoke(Word root, std::initializer_list<Word> args, std::initializer_list<Word> stacked = {}) {
        return invoke_with(root, args, stacked, [](State&, auto call) { return call(); });
    }

    // A disk-backed fixture can restore its file contents at the same
    // path before each route without sharing the guest or the platform.
    Word invoke_with(Word root, std::initializer_list<Word> args, std::initializer_list<Word> stacked, auto around,
                     ExpectedCalls expected = {}) {
        const auto name = hex_address(root);
        for (auto* run : {&reference, &modern, &plain}) {
            guest::Cpu c(*run->state);
            Word at = c.sp() + 0x38;
            for (Word word : stacked) {
                c.put32(at, word);
                at += 4;
            }
        }
        if (!expected.entry) expected.entry = root;
        require(expected.count > 0, "Expected a family activation");
        const auto prior = reference.count(expected.entry);
        const auto execute = [&](Run& run) {
            return around(*run.state, [&] { return run.invoke(root, args); });
        };
        const auto result = execute(reference);
        for (auto run : {&modern, &plain}) {
            require(execute(*run) == result, name + " result");
            reference.compare(*run, name, rules);
            require(run->state->registers == reference.state->registers &&
                        run->state->unique == reference.state->unique,
                    name + " return state");
        }
        require(reference.count(expected.entry) == prior + expected.count, name + " entry");
        return result;
    }
    void compare(const std::string& phase) const {
        const Image expected(*reference.state);
        expected.compare(*modern.state, phase + " observed");
        expected.compare(*plain.state, phase + " unobserved");
    }

    std::size_t checked_calls() const {
        for (auto entry : Entries) require(reference.count(entry) > 0, "Missed " + hex_address(entry));
        return modern.trace.events.size() / 2;
    }

    // A changed result byte must fail the actual full-memory comparison.
    void check_corruption(Word address) {
        guest::Cpu c(state());
        c.put8(address, c.u8(address) ^ 1);
        try {
            compare("Corrupt");
        } catch (const std::runtime_error& e) {
            if (std::string(e.what()) == "Corrupt observed memory mismatch at " + hex_address(address)) return;
            throw;
        }
        throw std::runtime_error("Undetected change at " + hex_address(address));
    }
};
} // namespace cm::checks::isolated
