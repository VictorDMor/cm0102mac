#include "file_open_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/file_open/open.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_FILE_OPEN_ENTRY(address, function) file_open::function,
#include "compat/file_open/entries.inc"
#undef CM_FILE_OPEN_ENTRY
});
} // namespace
bool try_modern_file_open(State& s, std::uint32_t entry) {
    return compat::dispatch_family<file_open::entries, owners, file_open_diagnostics>(s, entry);
}
} // namespace cm::aot
