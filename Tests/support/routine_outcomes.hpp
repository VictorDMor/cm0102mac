#pragma once
#include "application_exit.hpp"
#include "guest_context_transfer.hpp"
#include "routine_check.hpp"
#include "season_reference.hpp"
#include <iostream>
#include <string>
#include <string_view>
#include <utility>

namespace cm::checks {

struct RoutineOutcome {
    bool returned = false, faulted = false, timed_out = false, stopped = false;
    std::vector<std::string> differences;
    aot::RoutinePair::End end = aot::RoutinePair::End::returned;
    std::string fault;
};

// A stream can finish cleanly even if the run that produced it stopped
// early. Require the same boundary as the direct comparison. Only a
// diagnostic trace requested before comparison has no expectation.
template<class Run>
void verify_observation(const RoutineOutcome* expected, Run run) {
    using namespace aot;
    using End = RoutinePair::End;
    End end = End::returned;
    try { run(); }
    catch (const GuestContextTransfer&) { end = End::transfer; }
    catch (const ApplicationExit&) { end = End::exit; }
    catch (const SeasonReplayComplete&) { end = End::ended; }
    catch (const std::runtime_error& error) {
        if (std::string_view(error.what()).starts_with("Native instruction budget exhausted")) throw;
        if (expected && (!expected->faulted || expected->fault != error.what())) throw;
        end = End::fault;
    }
    if (expected && (expected->timed_out || !expected->differences.empty() || end != expected->end))
        throw std::runtime_error("Observation ended differently from the comparison");
}

// compare_routine_call also reports memory and import differences on a
// fault. Only the two stop messages alone can describe a matching fault.
inline std::string_view matching_fault(const std::vector<std::string>& lines) {
    constexpr std::string_view left = "the original stopped: ", right = "the rewrite stopped: ";
    if (lines.size() != 2 || !lines[0].starts_with(left) || !lines[1].starts_with(right)) return {};
    const auto reason = std::string_view(lines[0]).substr(left.size());
    if (reason.starts_with("Native instruction budget exhausted") ||
        reason != std::string_view(lines[1]).substr(right.size())) return {};
    return reason;
}

struct RoutineComparisons {
    unsigned ended_alike = 0, ended_alone = 0, slow_original = 0, incomplete = 0;
    unsigned exits = 0, transfers = 0, tape_ends = 0;
    bool corruption_detected = false;

    int control_status() const {
        std::cerr << (corruption_detected ? "Detected the injected r31 change\n" : "No injected r31 change detected\n");
        return corruption_detected && !incomplete ? 0 : 1;
    }

    template<class Run>
    RoutineOutcome compare(Run run, unsigned& seconds, std::string_view label, bool show_faults) {
        using namespace aot;
        struct Restore {
            unsigned& alarm;
            unsigned previous;
            bool record = routine_check_record_ended;
            ~Restore() { alarm = previous; routine_check_record_ended = record; }
        } restore{seconds, seconds};
        routine_check_record_ended = true;
        RoutinePair pair{};
        for (;;) {
            try {
                pair = run();
                break;
            } catch (const std::runtime_error& error) {
                if (!std::string_view(error.what()).starts_with("Routine check child ended")) throw;
                // Only SIGALRM reaches this path. Retry a slow original once.
                const int sides = routine_check_ended_sides;
                if (sides == 1 && seconds < 150) {
                    seconds = 150;
                    continue;
                }
                if (sides == 3) ++ended_alike;
                else ++ended_alone;
                ++incomplete;
                std::cerr << "Incomplete child comparison [" << label << "]: " << error.what() << '\n';
                return {.timed_out = true};
            }
        }
        auto& lines = pair.differences;
        for (const auto& line : lines) {
            if (line.starts_with("the original stopped: Native instruction budget exhausted") ||
                line.starts_with("the rewrite stopped: Native instruction budget exhausted")) {
                ++incomplete;
                std::cerr << "Incomplete comparison [" << label << "]: " << line << '\n';
                return {.timed_out = true};
            }
        }
        if (seconds != restore.previous) ++slow_original;
        if (lines.empty()) {
            if (pair.returned()) {
                corruption_detected |= pair.corruption_detected;
                return {.returned = true};
            }
            if (pair.original == RoutinePair::End::exit) ++exits;
            else if (pair.original == RoutinePair::End::transfer) ++transfers;
            else if (pair.original == RoutinePair::End::ended) ++tape_ends;
            else throw std::runtime_error("Missing child stop reason");
            return {.stopped = true, .end = pair.original};
        }
        if (const auto reason = matching_fault(lines); !reason.empty()) {
            if (show_faults) std::cerr << "Matching fault [" << label << "]: " << reason << '\n';
            return {.faulted = true, .end = pair.original, .fault = std::string(reason)};
        }
        return {.differences = std::move(lines)};
    }
};
} // namespace cm::checks
