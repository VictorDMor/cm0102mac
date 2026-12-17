#include "record_utils_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/record_utils/summary.hpp"
#include "compat/record_utils/scores.hpp"
#include "compat/record_utils/text.hpp"
#include "compat/record_utils/notice_io.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_RECORD_UTILS_ENTRY(address, function) record_utils::function,
#include "compat/record_utils/entries.inc"
#undef CM_RECORD_UTILS_ENTRY
});
} // namespace
bool try_modern_record_utils(State& s, std::uint32_t entry) {
    return compat::dispatch_family<record_utils::entries, owners, record_utils_diagnostics>(s, entry);
}
} // namespace cm::aot
