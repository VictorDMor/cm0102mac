#include "compat/match/event_owners.hpp"
#include "routine_check.hpp"
#include "match_event_adapter.hpp"
#include "application_exit.hpp"
#include "guest_context_transfer.hpp"
#include "match_turbo.hpp"
#include <algorithm>
#include <string_view>

namespace cm::aot {
namespace {
struct OriginalBody {
    State& state; std::uint32_t previous;
    OriginalBody(State& s, std::uint32_t entry) : state(s), previous(match_event_diagnostics(s).original_body) {
        match_event_diagnostics(state).original_body = entry;
    }
    ~OriginalBody() { match_event_diagnostics(state).original_body = previous; }
};
void run_original(State& s, std::uint32_t entry) {
    OriginalBody selected(s, entry);
    const auto& entries = match_event::routes;
    const auto index = std::find(entries.begin(), entries.end(), entry) - entries.begin();
    run_original_body(s, entry, match_event_diagnostics(s).entry_original[index]);
}
void run_rewrite(State& s, std::uint32_t entry) {
    match_event::native::run(s, entry);
}
void leave(State& s, unsigned index, bool original, MatchEventOutcome outcome) {
    auto& d = match_event_diagnostics(s);
    if (!original) {
        if (outcome == MatchEventOutcome::returned) ++d.returns[index];
        else if (outcome == MatchEventOutcome::budget_stop) ++d.budget_stops[index];
        else if (outcome == MatchEventOutcome::context_transfer) ++d.transfers[index];
        else if (outcome == MatchEventOutcome::terminated) ++d.terminations[index];
        else ++d.faults[index];
    }
    if (d.observer) d.observer->leave(s, match_event::routes[index], original, outcome);
}
}
bool try_modern_match_event(State& s, std::uint32_t entry) {
    const auto found = std::find(match_event::routes.begin(), match_event::routes.end(), entry);
    if (found == match_event::routes.end()) throw std::runtime_error("Unknown match-event entry");
    const auto index = unsigned(found - match_event::routes.begin());
    if (index < match_event::first_owner) return false;
    s.pc = entry;
    if (routine_checker && !routine_checker->wants(entry)) return false;
    auto& d = match_event_diagnostics(s);
    if (d.original_body == entry) return false;
    bool original = d.original || d.entry_original[index];
    if (original) ++d.original_calls[index];
    else if (match_pc_profile_enabled()) { original = true; ++d.profile_original_calls[index]; }
    else ++d.calls[index];
    if (d.observer) d.observer->enter(s, entry, original);
    try {
        if (original) {
            run_original(s, entry);
        } else {
            if (routine_checker) [[unlikely]]
                routine_checker->check(s, entry, run_original, run_rewrite, RoutineChecker::result_r3);
            run_rewrite(s, entry);
        }
    } catch (const ApplicationExit&) { leave(s, index, original, MatchEventOutcome::terminated); throw; }
    catch (const GuestContextTransfer&) { leave(s, index, original, MatchEventOutcome::context_transfer); throw; }
    catch (const std::runtime_error& error) {
        const std::string_view message(error.what());
        if (message.starts_with("Uncompiled original address:")) ++d.dispatch_escapes;
        leave(s, index, original, message == "Native instruction budget exhausted" ? MatchEventOutcome::budget_stop : MatchEventOutcome::fault); throw;
    } catch (...) { leave(s, index, original, MatchEventOutcome::fault); throw; }
    leave(s, index, original, MatchEventOutcome::returned); return true;
}
}
