#include "training_edit_session_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/training/edit/club.hpp"
#include "compat/training/edit/files.hpp"
#include "compat/training/edit/roster.hpp"
#include "compat/training/edit/session.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
using training::edit::FileAction;
constexpr auto owners = std::to_array<Owner>({
#define CM_TRAINING_EDIT_SESSION_ENTRY(address, function) training::edit::function,
#include "compat/training/edit_entries.inc"
#undef CM_TRAINING_EDIT_SESSION_ENTRY
});
} // namespace

bool try_modern_training_edit_session(State& s, std::uint32_t entry) {
    return compat::dispatch_family<training_edit_session::entries, owners, training_edit_session_diagnostics>(s, entry);
}
} // namespace cm::aot
