#include "match_attendance_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/match_attendance/demand.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_MATCH_ATTENDANCE_ENTRY(address, function) match_attendance::function,
#include "compat/match_attendance/entries.inc"
#undef CM_MATCH_ATTENDANCE_ENTRY
});
} // namespace
bool try_modern_match_attendance(State& s, std::uint32_t entry) {
    const auto dispatch = [&] {
        const unsigned result = entry == match_attendance::travel_entry ? RoutineChecker::result_f1 :
                                                                         RoutineChecker::result_r3;
        return compat::dispatch_family<match_attendance::entries, owners, match_attendance_diagnostics>(
            s, entry, result);
    };
    if (!routine_checker) return dispatch();
    // native_fp preserves the rounding mode and exception enables, not
    // sticky status. Keep the full stack and r4-r10 in the comparison.
    struct Restore {
        bool previous = routine_check_native_callees;
        ~Restore() { routine_check_native_callees = previous; }
    } restore;
    routine_check_native_callees = true;
    return dispatch();
}
} // namespace cm::aot
