#include "virtual_staff_adapter.hpp"
#include "compat/virtual_staff/match_call.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/virtual_staff/assessment.hpp"
#include "compat/virtual_staff/club.hpp"
#include "compat/virtual_staff/fixture.hpp"
#include "compat/virtual_staff/fill.hpp"
#include "compat/virtual_staff/generation.hpp"
#include "compat/virtual_staff/lifetime.hpp"
#include "compat/virtual_staff/relocation.hpp"
#include "compat/virtual_staff/reservations.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_VIRTUAL_STAFF_ENTRY(address, function) virtual_staff::function,
#include "compat/virtual_staff/entries.inc"
#undef CM_VIRTUAL_STAFF_ENTRY
});
} // namespace
bool try_modern_virtual_staff(State& s, std::uint32_t entry) {
    return compat::dispatch_family<virtual_staff::entries, owners, virtual_staff_diagnostics>(s, entry);
}

namespace virtual_staff {
namespace {
template <Word Entry> void invoke(guest::Cpu& c, Word back) {
    static_assert(Index::find(Entry) < entries.size());
    auto& s = c.s;
    // Probes see the same entry on either route. Only a page may consume
    // the one-shot marker that bypasses a hook on an original resumption.
    if (dispatch_probe || routine_checker || match_pc_profile_enabled() ||
        virtual_staff_diagnostics(static_cast<const State&>(s)).resume == Entry)
        return c.call(Entry, back);
    const auto caller = c.sp();
    c.link(back);
    s.pc = Entry;
    compat::run_scoped_owner(s, back, try_modern_virtual_staff);
    if (c.sp() != caller) throw std::logic_error("Virtual staff returned on a different stack: " + hex_address(Entry));
}
} // namespace

void MatchSquads::prepare(guest::Cpu& c, Slot slot, Word back, Word retry) const {
    c.set({{3, manager}, {4, fixture}, {5, Word(slot)}, {6, retry}});
    invoke<0x10430090>(c, back);
}
void MatchSquads::release(guest::Cpu& c, Word back) const {
    c.set({{3, manager}, {4, fixture}});
    invoke<0x10430550>(c, back);
}
} // namespace virtual_staff
} // namespace cm::aot
