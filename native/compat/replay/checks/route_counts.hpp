#pragma once
#include "match_engine_adapter.hpp"
#include "training_manager_adapter.hpp"
#include "training_schedule_adapter.hpp"
#include "training_edit_session_adapter.hpp"
#include "forward_copy_adapter.hpp"
#include "zipdir_adapter.hpp"
#include "record_list_adapter.hpp"
#include "virtual_staff_adapter.hpp"
#include "squad_manager_adapter.hpp"
#include "file_llist_adapter.hpp"
#include "gui_utils_adapter.hpp"
#include "team_award_adapter.hpp"
#include "award_base_adapter.hpp"
#include "award_screens_adapter.hpp"
#include "transfer_rule_base_adapter.hpp"
#include "national_transfer_rules_adapter.hpp"
#include "player_search_adapter.hpp"
#include "menubar_adapter.hpp"
#include "tournament_awards_adapter.hpp"
#include "domestic_awards_adapter.hpp"
#include "press_news_adapter.hpp"
#include "staff_records_adapter.hpp"
#include "year_award_adapter.hpp"
#include "month_award_adapter.hpp"
#include "month_ratings_adapter.hpp"
#include "year_ratings_adapter.hpp"
#include "area_adapter.hpp"
#include "guio_adapter.hpp"
#include "langlib_adapter.hpp"
#include "match_day_adapter.hpp"
#include "network_adapter.hpp"
#include "tcpip_adapter.hpp"
#include "setup_adapter.hpp"
#include "setup_start_adapter.hpp"
#include "utility_object_adapter.hpp"
#include "localization_catalog_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "localization_lookup_adapter.hpp"
#include "file_open_adapter.hpp"
#include "host_country_adapter.hpp"
#include "stadium_adapter.hpp"
#include "match_attendance_adapter.hpp"
#include "fixture_filter_adapter.hpp"
#include "ruling_body_adapter.hpp"
#include "record_utils_adapter.hpp"
#include "linked_text_adapter.hpp"
#include "officials_manager_adapter.hpp"
#include "key_nation_adapter.hpp"
#include "engine_initialization_adapter.hpp"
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

// The catalogue, formatter and lookup own separate diagnostic arrays.
template <const auto& Entries, std::size_t First = 0, class Diagnostics>
void write_service_counts(const Diagnostics& d, std::string_view family, std::ostream& out) {
    if (d.original_body || d.dispatch_escapes) throw std::runtime_error("Incomplete shared service");
    for (std::size_t i = First; i != First + Entries.size(); ++i)
        out << "route count: " << family << ' ' << hex_address(Entries[i - First]) << " cpp=" << d.calls[i]
            << " returned=" << d.returns[i] << " original=" << d.original_calls[i]
            << " profile=" << d.profile_original_calls[i]
            << " exits=" << d.budget_stops[i] + d.transfers[i] + d.terminations[i] + d.faults[i] << '\n';
}
inline void write_language_counts(const State& s, std::string_view family, std::ostream& out) {
    write_counts<langlib::entries, langlib_diagnostics>(s, family, out);
    write_service_counts<localization_catalog::entries>(localization_catalog_diagnostics(s), family, out);
    write_service_counts<localization_format::entries>(localization_format_diagnostics(s), family, out);
    write_service_counts<localization_lookup::entries>(localization_lookup_diagnostics(s), family, out);
}

// KEY_NATION also contains an array constructor routed by engine startup.
// Include it in comparison runs without registering a second C++ owner.
inline void write_calendar_counts(const State& s, std::string_view family, std::ostream& out) {
    constexpr unsigned index = 6;
    static_assert(engine_initialization::entries[index] == key_nation::startup);
    const auto& d = engine_initialization_diagnostics(s);
    if (d.original_body == key_nation::startup) throw std::runtime_error("Unfinished calendar startup");
    write_counts<key_nation::entries, key_nation_diagnostics>(s, family, out);
    out << "route count: " << family << ' ' << hex_address(key_nation::startup) << " cpp=" << d.calls[index]
        << " returned=" << d.returns[index] << " original=" << d.original_calls[index]
        << " profile=" << d.profile_original_calls[index]
        << " exits=" << d.faults[index] + d.budget_stops[index] + d.transfers[index] << '\n';
}

inline constexpr std::array day_advancement{match_engine::entries[0], match_engine::entries[1]};
static_assert(day_advancement[0] == 0x101ccdb0 && day_advancement[1] == 0x101cd5c0);
inline void write_match_day_counts(const State& s, std::string_view family, std::ostream& out) {
    write_counts<match_day::entries, match_day_diagnostics>(s, family, out);
    write_service_counts<day_advancement>(match_engine_diagnostics(s), family, out);
}

inline constexpr std::array network_buffers{utility_object::entries[5], utility_object::entries[6]};
static_assert(network_buffers[0] == 0x1073ae10 && network_buffers[1] == 0x1073aee0);
inline void write_network_counts(const State& s, std::string_view family, std::ostream& out) {
    write_counts<network::entries, network_diagnostics>(s, family, out);
    write_service_counts<network_buffers, 5>(utility_object_diagnostics(s), family, out);
}

inline constexpr RouteCounts counters[] = {
    {"file_llist", write_counts<file_llist::entries, file_llist_diagnostics>},
    {"gui_utils", write_counts<gui_utils::entries, gui_utils_diagnostics>},
    {"team_award", write_counts<team_award::entries, team_award_diagnostics>},
    {"award_base", write_counts<award_base::entries, award_base_diagnostics>},
    {"award_screens", write_counts<award_screens::entries, award_screens_diagnostics>},
    {"transfer_rule_base", write_counts<transfer_rule_base::entries, transfer_rule_base_diagnostics>},
    {"national_transfer_rules", write_counts<national_transfer_rules::entries, national_transfer_rules_diagnostics>},
    {"player_search", write_counts<player_search::entries, player_search_diagnostics>},
    {"menubar", write_counts<menubar::entries, menubar_diagnostics>},
    {"tournament_awards", write_counts<tournament_awards::entries, tournament_awards_diagnostics>},
    {"domestic_awards", write_counts<domestic_awards::entries, domestic_awards_diagnostics>},
    {"press_news", write_counts<press_news::entries, press_news_diagnostics>},
    {"staff_records", write_counts<staff_records::entries, staff_records_diagnostics>},
    {"year_award", write_counts<year_award::entries, year_award_diagnostics>},
    {"month_award", write_counts<month_award::entries, month_award_diagnostics>},
    {"month_ratings", write_counts<month_ratings::entries, month_ratings_diagnostics>},
    {"year_ratings", write_counts<year_ratings::entries, year_ratings_diagnostics>},
    {"area", write_counts<area::entries, area_diagnostics>},
    {"guio", write_counts<guio::entries, guio_diagnostics>},
    {"match_day", write_match_day_counts},
    {"tcpip", write_counts<tcpip::entries, tcpip_diagnostics>},
    {"setup", write_counts<setup::entries, setup_diagnostics>},
    {"setup_start", write_counts<setup_start::entries, setup_start_diagnostics>},
    {"network", write_network_counts},
    {"langlib", write_language_counts},
    {"file_open", write_counts<file_open::entries, file_open_diagnostics>},
    {"host_country", write_counts<host_country::entries, host_country_diagnostics>},
    {"stadium", write_counts<stadium::entries, stadium_diagnostics>},
    {"match_attendance", write_counts<match_attendance::entries, match_attendance_diagnostics>},
    {"fixture_filter", write_counts<fixture_filter::entries, fixture_filter_diagnostics>},
    {"ruling_body", write_counts<ruling_body::entries, ruling_body_diagnostics>},
    {"record_utils", write_counts<record_utils::entries, record_utils_diagnostics>},
    {"linked_text", write_counts<linked_text::entries, linked_text_diagnostics>},
    {"officials_manager", write_counts<officials_manager::entries, officials_manager_diagnostics>},
    {"key_nation", write_calendar_counts},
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
