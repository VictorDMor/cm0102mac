#pragma once
#include "training_manager_adapter.hpp"
#include "training_schedule_adapter.hpp"
#include "training_edit_session_adapter.hpp"
#include "forward_copy_adapter.hpp"
#include "zipdir_adapter.hpp"
#include "record_list_adapter.hpp"
#include "virtual_staff_adapter.hpp"
#include "squad_manager_adapter.hpp"
#include <ostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace cm::aot::replay {

// Read the existing counters only after the run. Installing a dispatch probe
// would change the very calls this report needs to measure.
struct RouteCounts {
    std::string_view family;
    void (*write)(const State&, std::string_view, std::ostream&);
    void report(const State& state, std::ostream& out) const { write(state, family, out); }
};

template <const auto& Entries, const compat::FamilyDiagnostics<Entries.size()>& (*Diagnostics)(const State&)>
void write_counts(const State& state, std::string_view family, std::ostream& out) {
    const auto& d = Diagnostics(state);
    if (d.resume || d.original_body) throw std::runtime_error("Unfinished original route");
    for (std::size_t i = 0; i != Entries.size(); ++i)
        out << "route count: " << family << ' ' << hex_address(Entries[i]) << " cpp=" << d.calls[i]
            << " returned=" << d.returns[i] << " original=" << d.original_calls[i]
            << " profile=" << d.profile_original_calls[i] << " exits=" << d.exits[i] << '\n';
}

inline constexpr RouteCounts counters[] = {
    {"training_manager", write_counts<training_manager::entries, training_manager_diagnostics>},
    {"training_schedule", write_counts<training_schedule::entries, training_schedule_diagnostics>},
    {"training_edit_session", write_counts<training_edit_session::entries, training_edit_session_diagnostics>},
    {"forward_copy", write_counts<forward_copy::entries, forward_copy_diagnostics>},
    {"zipdir", write_counts<zipdir::entries, zipdir_diagnostics>},
    {"record_list", write_counts<record_list::entries, record_list_diagnostics>},
    {"virtual_staff", write_counts<virtual_staff::entries, virtual_staff_diagnostics>},
    {"squad_manager", write_counts<squad_manager::entries, squad_manager_diagnostics>},
};

inline const RouteCounts& route_counts(std::string_view family) {
    for (const auto& entry : counters)
        if (entry.family == family) return entry;
    throw std::invalid_argument("No replay route counters for " + std::string(family));
}
} // namespace cm::aot::replay
