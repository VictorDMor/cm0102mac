#include "zipdir_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/zipdir/catalog.hpp"
#include "compat/zipdir/close.hpp"
#include "compat/zipdir/directory.hpp"
#include "compat/zipdir/names.hpp"
#include "compat/zipdir/open.hpp"
#include "compat/zipdir/position.hpp"
#include "compat/zipdir/read.hpp"
#include "compat/zipdir/transfer.hpp"
#include "compat/zipdir/write.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_ZIPDIR_ENTRY(address, function) zipdir::function,
#include "compat/zipdir/entries.inc"
#undef CM_ZIPDIR_ENTRY
});
} // namespace

bool try_modern_zipdir(State& s, std::uint32_t entry) {
    return compat::dispatch_family<zipdir::entries, owners, zipdir_diagnostics>(s, entry);
}
} // namespace cm::aot
