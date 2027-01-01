#include "setup_start_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/setup_start/handler.hpp"
#include "compat/setup_start/preference_events.hpp"
#include "compat/setup_start/preference_screen.hpp"
#include "compat/setup_start/builder.hpp"
#include "compat/setup_start/new_game.hpp"
#include "compat/setup_start/league_screen.hpp"
#include "compat/setup_start/league_events.hpp"
#include "compat/setup_start/season.hpp"
#include "compat/setup_start/identity_form.hpp"
#include "compat/setup_start/nationality.hpp"
#include "compat/setup_start/team.hpp"
#include "compat/setup_start/confirmation.hpp"
#include "compat/setup_start/control.hpp"
#include "compat/setup_start/control_events.hpp"
#include "compat/setup_start/manager_rows.hpp"
#include "compat/setup_start/manager_assignment.hpp"
#include "compat/setup_start/fame_events.hpp"
#include "compat/setup_start/fame_rows.hpp"
#include "compat/setup_start/warnings.hpp"
#include "compat/setup_start/boot.hpp"
#include "compat/setup_start/archive.hpp"
#include "compat/setup_start/regions.hpp"
#include "compat/setup_start/divisions.hpp"
#include "compat/setup_start/draw.hpp"
#include "compat/setup_start/automatic.hpp"
#include "compat/setup_start/club_defaults.hpp"
#include "compat/setup_start/release.hpp"
#include "compat/setup_start/create_world.hpp"
#include "compat/setup_start/load_world.hpp"
#include "compat/setup_start/save_world.hpp"
#include "compat/setup_start/network_host.hpp"
#include "compat/setup_start/network_games.hpp"
#include "compat/setup_start/network_session.hpp"
#include "compat/setup_start/appointment.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_SETUP_START_ENTRY(address, function) setup_start::function,
#include "compat/setup_start/entries.inc"
#undef CM_SETUP_START_ENTRY
});
} // namespace
// Independent matches skip database filtering and own their service
// lifetimes. Use the same frame, dates and staff initialization as a career.
void setup_start::prepare_match_staff(State& s) {
    s.pc = 0x10343630;
    WorldBuilder builder(s, s.pc, nullptr);
    builder.c.set_lr(return_sentinel);
    builder.begin();
    builder.prepareStaff();
    builder.finish<13>(0xc90, builder.c.r(3));
}
bool try_modern_setup_start(State& s, std::uint32_t entry) {
    return compat::dispatch_family<setup_start::entries, owners, setup_start_diagnostics>(s, entry);
}
} // namespace cm::aot
