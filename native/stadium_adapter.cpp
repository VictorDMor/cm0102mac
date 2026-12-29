#include "stadium_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/stadium/selection.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_STADIUM_ENTRY(address, function) stadium::function,
#include "compat/stadium/entries.inc"
#undef CM_STADIUM_ENTRY
});
} // namespace
bool try_modern_stadium(State& s, std::uint32_t entry) {
    const auto dispatch = [&] {
        return compat::dispatch_family<stadium::entries, owners, stadium_diagnostics>(
            s, entry);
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
