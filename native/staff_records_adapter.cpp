#include "staff_records_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/staff_records/files.hpp"
#include "compat/staff_records/standings.hpp"
#include "compat/staff_records/manager.hpp"
#include "compat/staff_records/reset.hpp"
#include "compat/staff_records/result.hpp"
#include "compat/staff_records/calendar.hpp"
#include "compat/staff_records/draw.hpp"
#include "compat/staff_records/event.hpp"
#include "compat/staff_records/supporters.hpp"
#include "compat/staff_records/transfer.hpp"
#include "compat/staff_records/honours.hpp"
#include "compat/staff_records/rounds.hpp"
#include "compat/staff_records/jobs.hpp"
#include "compat/staff_records/finals.hpp"
#include "compat/staff_records/division.hpp"
#include "compat/staff_records/champions.hpp"
#include "compat/staff_records/lifecycle.hpp"
#include "compat/staff_records/archive.hpp"
#include "compat/staff_records/description.hpp"
#include "compat/staff_records/staff_text.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_STAFF_RECORDS_ENTRY(address, function) staff_records::function,
#include "compat/staff_records/entries.inc"
#undef CM_STAFF_RECORDS_ENTRY
});
} // namespace
bool try_modern_staff_records(State& s, std::uint32_t entry) {
    return compat::dispatch_family<staff_records::entries, owners, staff_records_diagnostics>(s, entry);
}
} // namespace cm::aot
