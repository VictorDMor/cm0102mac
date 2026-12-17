#include "key_nation_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/key_nation/dates.hpp"
#include "compat/key_nation/defaults.hpp"
#include "compat/key_nation/groups.hpp"
#include "compat/key_nation/index.hpp"
#include "compat/key_nation/initial.hpp"
#include "compat/key_nation/lifetime.hpp"
#include "compat/key_nation/lookup.hpp"
#include "compat/key_nation/options.hpp"
#include "compat/key_nation/order.hpp"
#include "compat/key_nation/season.hpp"
#include "compat/key_nation/setup.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_KEY_NATION_ENTRY(address, function) key_nation::function,
#include "compat/key_nation/entries.inc"
#undef CM_KEY_NATION_ENTRY
});
} // namespace
bool try_modern_key_nation(State& s, std::uint32_t entry) {
    return compat::dispatch_family<key_nation::entries, owners, key_nation_diagnostics>(s, entry);
}
} // namespace cm::aot
