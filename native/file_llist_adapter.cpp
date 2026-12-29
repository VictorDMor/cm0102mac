#include "file_llist_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/file_llist/read.hpp"
#include "compat/file_llist/write.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_FILE_LLIST_ENTRY(address, function) file_llist::function,
#include "compat/file_llist/entries.inc"
#undef CM_FILE_LLIST_ENTRY
});
} // namespace
bool try_modern_file_llist(State& s, std::uint32_t entry) {
    return compat::dispatch_family<file_llist::entries, owners, file_llist_diagnostics>(s, entry);
}
} // namespace cm::aot
