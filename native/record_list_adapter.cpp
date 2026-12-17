#include "record_list_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include "compat/record_list/append.hpp"
#include "compat/record_list/assign.hpp"
#include "compat/record_list/cursor.hpp"
#include "compat/record_list/erase.hpp"
#include "compat/record_list/traversal.hpp"
#include "list_search.hpp"

namespace cm::aot {
namespace {
using Owner = void (*)(State&, SemanticDependencyDispatch*);
constexpr auto owners = std::to_array<Owner>({
#define CM_RECORD_LIST_ENTRY(address, function) record_list::function,
#include "compat/record_list/entries.inc"
#undef CM_RECORD_LIST_ENTRY
});
} // namespace

bool try_modern_record_list(State& s, std::uint32_t entry) {
    // A failed allocation can still publish a null link. Removal can
    // stop before the node destructor. Cover both bodies and interrupted
    // writes, but don't evict the index on a simple cursor read or move.
    switch (entry) {
    case 0x10738d10:
    case 0x10738e60:
    case 0x10738f50:
    case 0x10739010:
        if (record_list_diagnostics(s).resume != entry) note_list_mutation(s);
        break;
    }
    return compat::dispatch_family<record_list::entries, owners, record_list_diagnostics>(s, entry);
}

std::uint32_t record_list::next_item(guest::Cpu& c, Word list, Word back) {
    constexpr auto index = Index::find(next_entry);
    static_assert(owners[index] == next);
    auto& s = c.s;
    c.set(3, list);
    if (s.runtime_diagnostics && !dispatch_probe && !routine_checker && !match_pc_profile_enabled() &&
        !s.memory.read_trace && !s.memory.write_observed(List{list}.current(), 4) && back != next_entry) {
        auto& d = record_list_diagnostics(s);
        if (!d.observer && !d.resume && !d.original && !d.original_body && !d.entry_original[index]) {
            c.link(back);
            ++d.calls[index];
            try {
                take<true>(s, nullptr);
            } catch (...) {
                ++d.exits[index];
                throw;
            }
            ++d.returns[index];
            return c.r(3);
        }
    }
    c.call(next_entry, back);
    return c.r(3);
}
} // namespace cm::aot
