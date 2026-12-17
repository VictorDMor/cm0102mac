#include "ruling_body_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/ruling_body/defaults.hpp"
#include "compat/ruling_body/lifetime.hpp"
#include "compat/ruling_body/archive.hpp"
#include "compat/ruling_body/review.hpp"
#include "compat/ruling_body/reset.hpp"
#include "compat/ruling_body/fixture.hpp"
#include "compat/ruling_body/bookings.hpp"
#include "compat/ruling_body/booking_changes.hpp"
#include "compat/ruling_body/eligibility.hpp"
#include "compat/ruling_body/description.hpp"
#include "compat/ruling_body/report.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_RULING_BODY_ENTRY(address, function) ruling_body::function,
#include "compat/ruling_body/entries.inc"
#undef CM_RULING_BODY_ENTRY
});
} // namespace
bool try_modern_ruling_body(State& s, std::uint32_t entry) {
    return compat::dispatch_family<ruling_body::entries, owners, ruling_body_diagnostics>(s, entry);
}
} // namespace cm::aot
