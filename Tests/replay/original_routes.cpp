// Exercise each switch independently of the binding and of source discovery.
#include "compat/replay/original_routes.hpp"
#include "compat/replay/session_ui.hpp"
#include "holiday_return.hpp"
#include "match_debugging.hpp"
#include "compat/replay/checks/route_counts.hpp"
#include "aot_runtime.hpp"
#include "aggregate_object_adapter.hpp"
#include "engine_initialization_adapter.hpp"
#include "match_engine_adapter.hpp"
#include "match_event_adapter.hpp"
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
#include "record_group_adapter.hpp"
#include "record_history_adapter.hpp"
#include "record_query_adapter.hpp"
#include "tree_mutation_adapter.hpp"
#include "utility_object_adapter.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string_view>

namespace {
using namespace cm::aot;
struct Route {
    const char* name;
    bool (*selected)(const State&);
};

constexpr Route routes[] = {
    {"CM_AOT_AGGREGATE_OBJECT_ORIGINAL", [](const State& s) { return aggregate_object_diagnostics(s).original; }},
    {"CM_AOT_ALLOCATOR_ORIGINAL", [](const State& s) { return s.allocator_original; }},
    {"CM_AOT_CHARACTER_CONVERSION_ORIGINAL", [](const State& s) { return s.character_conversion_original; }},
    {"CM_AOT_COLLECTION_LOOKUP_ORIGINAL", [](const State& s) { return s.collection_original; }},
    {"CM_AOT_COMPILER_ARITHMETIC_ORIGINAL", [](const State& s) { return s.compiler_arithmetic_original; }},
    {"CM_AOT_DATE_ORIGINAL", [](const State& s) { return s.calendar_original; }},
    {"CM_AOT_ENGINE_INITIALIZATION_ORIGINAL", [](const State& s) { return engine_initialization_diagnostics(s).original; }},
    {"CM_AOT_FLOATING_INPUT_ORIGINAL", [](const State& s) { return s.floating_input_original; }},
    {"CM_AOT_FORMATTED_INPUT_ORIGINAL", [](const State& s) { return s.formatted_input_original; }},
    {"CM_AOT_FORMATTED_OUTPUT_ORIGINAL", [](const State& s) { return s.formatted_output_original; }},
    {"CM_AOT_IMPORT_DESCRIPTOR_ORIGINAL", [](const State& s) { return s.import_descriptor_original; }},
    {"CM_AOT_INTEGER_PARSING_ORIGINAL", [](const State& s) { return s.integer_parsing_original; }},
    {"CM_AOT_MATCH_DAY_ORIGINAL", [](const State& s) {
        const auto& engine=match_engine_diagnostics(s);
        return match_day_diagnostics(s).original && engine.entry_original[0] && engine.entry_original[1];
    }},
    {"CM_AOT_MATCH_ENGINE_ORIGINAL", [](const State& s) { return match_engine_diagnostics(s).original; }},
    {"CM_AOT_MATCH_EVENT_ORIGINAL", [](const State& s) { return match_event_diagnostics(s).original; }},
    {"CM_AOT_TCPIP_ORIGINAL", [](const State& s) { return tcpip_diagnostics(s).original; }},
    {"CM_AOT_SETUP_ORIGINAL", [](const State& s) { return setup_diagnostics(s).original; }},
    {"CM_AOT_SETUP_START_ORIGINAL", [](const State& s) { return setup_start_diagnostics(s).original; }},
    {"CM_AOT_NETWORK_ORIGINAL", [](const State& s) {
        const auto& objects = utility_object_diagnostics(s);
        return network_diagnostics(s).original && objects.entry_original[5] && objects.entry_original[6];
    }},
    {"CM_AOT_MEMORY_PRIMITIVES_ORIGINAL", [](const State& s) { return s.memory_primitives_original; }},
    {"CM_AOT_NATIVE_SERVICE_ORIGINAL", [](const State& s) { return s.native_service_original; }},
    {"CM_AOT_RECORD_GROUP_ORIGINAL", [](const State& s) { return record_group_diagnostics(s).original; }},
    {"CM_AOT_RECORD_HISTORY_ORIGINAL", [](const State& s) { return record_history_diagnostics(s).original; }},
    {"CM_AOT_RECORD_QUERY_ORIGINAL", [](const State& s) { return record_query_diagnostics(s).original; }},
    {"CM_AOT_REGISTER_CONTEXT_ORIGINAL", [](const State& s) { return s.register_context_original; }},
    {"CM_AOT_RNG_ORIGINAL", [](const State& s) { return s.rng_original; }},
    {"CM_AOT_STREAM_BUFFER_ORIGINAL", [](const State& s) { return s.stream_buffer_original; }},
    {"CM_AOT_STREAM_IO_ORIGINAL", [](const State& s) { return s.stream_io_original; }},
    {"CM_AOT_STRING_CORE_ORIGINAL", [](const State& s) { return s.string_original; }},
    {"CM_AOT_TIME_RUNTIME_ORIGINAL", [](const State& s) { return s.time_runtime_original; }},
    {"CM_AOT_TRAINING_MANAGER_ORIGINAL", [](const State& s) { return training_manager_diagnostics(s).original; }},
    {"CM_AOT_TRAINING_SCHEDULE_ORIGINAL", [](const State& s) { return training_schedule_diagnostics(s).original; }},
    {"CM_AOT_TRAINING_EDIT_SESSION_ORIGINAL", [](const State& s) { return training_edit_session_diagnostics(s).original; }},
    {"CM_AOT_FORWARD_COPY_ORIGINAL", [](const State& s) { return forward_copy_diagnostics(s).original; }},
    {"CM_AOT_ZIPDIR_ORIGINAL", [](const State& s) { return zipdir_diagnostics(s).original; }},
    {"CM_AOT_RECORD_LIST_ORIGINAL", [](const State& s) { return record_list_diagnostics(s).original; }},
    {"CM_AOT_VIRTUAL_STAFF_ORIGINAL", [](const State& s) { return virtual_staff_diagnostics(s).original; }},
    {"CM_AOT_SQUAD_MANAGER_ORIGINAL", [](const State& s) { return squad_manager_diagnostics(s).original; }},
    {"CM_AOT_FILE_LLIST_ORIGINAL", [](const State& s) { return file_llist_diagnostics(s).original; }},
    {"CM_AOT_GUI_UTILS_ORIGINAL", [](const State& s) { return gui_utils_diagnostics(s).original; }},
    {"CM_AOT_TEAM_AWARD_ORIGINAL", [](const State& s) { return team_award_diagnostics(s).original; }},
    {"CM_AOT_AWARD_BASE_ORIGINAL", [](const State& s) { return award_base_diagnostics(s).original; }},
    {"CM_AOT_AWARD_SCREENS_ORIGINAL", [](const State& s) { return award_screens_diagnostics(s).original; }},
    {"CM_AOT_TRANSFER_RULE_BASE_ORIGINAL", [](const State& s) { return transfer_rule_base_diagnostics(s).original; }},
    {"CM_AOT_NATIONAL_TRANSFER_RULES_ORIGINAL", [](const State& s) { return national_transfer_rules_diagnostics(s).original; }},
    {"CM_AOT_PLAYER_SEARCH_ORIGINAL", [](const State& s) { return player_search_diagnostics(s).original; }},
    {"CM_AOT_MENUBAR_ORIGINAL", [](const State& s) { return menubar_diagnostics(s).original; }},
    {"CM_AOT_TOURNAMENT_AWARDS_ORIGINAL", [](const State& s) { return tournament_awards_diagnostics(s).original; }},
    {"CM_AOT_DOMESTIC_AWARDS_ORIGINAL", [](const State& s) { return domestic_awards_diagnostics(s).original; }},
    {"CM_AOT_PRESS_NEWS_ORIGINAL", [](const State& s) { return press_news_diagnostics(s).original; }},
    {"CM_AOT_STAFF_RECORDS_ORIGINAL", [](const State& s) { return staff_records_diagnostics(s).original; }},
    {"CM_AOT_YEAR_AWARD_ORIGINAL", [](const State& s) { return year_award_diagnostics(s).original; }},
    {"CM_AOT_MONTH_AWARD_ORIGINAL", [](const State& s) { return month_award_diagnostics(s).original; }},
    {"CM_AOT_MONTH_RATINGS_ORIGINAL", [](const State& s) { return month_ratings_diagnostics(s).original; }},
    {"CM_AOT_YEAR_RATINGS_ORIGINAL", [](const State& s) { return year_ratings_diagnostics(s).original; }},
    {"CM_AOT_AREA_ORIGINAL", [](const State& s) { return area_diagnostics(s).original; }},
    {"CM_AOT_GUIO_ORIGINAL", [](const State& s) { return guio_diagnostics(s).original; }},
    {"CM_AOT_LANGLIB_ORIGINAL", [](const State& s) {
        return langlib_diagnostics(s).original && localization_catalog_diagnostics(s).original &&
               localization_format_diagnostics(s).original && localization_lookup_diagnostics(s).original;
    }},
    {"CM_AOT_FILE_OPEN_ORIGINAL", [](const State& s) { return file_open_diagnostics(s).original; }},
    {"CM_AOT_HOST_COUNTRY_ORIGINAL", [](const State& s) { return host_country_diagnostics(s).original; }},
    {"CM_AOT_STADIUM_ORIGINAL", [](const State& s) { return stadium_diagnostics(s).original; }},
    {"CM_AOT_MATCH_ATTENDANCE_ORIGINAL", [](const State& s) { return match_attendance_diagnostics(s).original; }},
    {"CM_AOT_FIXTURE_FILTER_ORIGINAL", [](const State& s) { return fixture_filter_diagnostics(s).original; }},
    {"CM_AOT_RULING_BODY_ORIGINAL", [](const State& s) { return ruling_body_diagnostics(s).original; }},
    {"CM_AOT_RECORD_UTILS_ORIGINAL", [](const State& s) { return record_utils_diagnostics(s).original; }},
    {"CM_AOT_LINKED_TEXT_ORIGINAL", [](const State& s) { return linked_text_diagnostics(s).original; }},
    {"CM_AOT_OFFICIALS_MANAGER_ORIGINAL", [](const State& s) { return officials_manager_diagnostics(s).original; }},
    {"CM_AOT_KEY_NATION_ORIGINAL", [](const State& s) { return key_nation_diagnostics(s).original; }},
    {"CM_AOT_TREE_MUTATION_ORIGINAL", [](const State& s) { return tree_mutation_diagnostics(s).original; }},
    {"CM_AOT_UTILITY_OBJECT_ORIGINAL", [](const State& s) { return utility_object_diagnostics(s).original; }},
};

void check_counters() {
    auto s = std::make_unique<State>();
    auto& d = forward_copy_diagnostics(*s);
    d.calls[0] = 17;
    d.returns[0] = 15;
    d.original_calls[0] = 8;
    d.profile_original_calls[0] = 3;
    d.exits[0] = 2;
    // Report the existing startup counters exactly once, alongside the
    // 26 new entries. A fallback must never count as a successful return.
    auto& init = engine_initialization_diagnostics(*s);
    init.calls[6] = 4;
    init.returns[6] = init.faults[6] = init.budget_stops[6] = init.transfers[6] = 1;
    init.original_calls[6] = 8;
    std::ostringstream calendars;
    replay::route_counts("key_nation").report(*s, calendars);
    const auto lines = calendars.str();
    if (std::count(lines.begin(), lines.end(), '\n') != 27 ||
        !lines.ends_with("route count: key_nation 0x101935b0 cpp=4 returned=1 original=8 profile=0 exits=3\n"))
        throw std::runtime_error("Missing shared calendar constructor");
    auto& phrase = localization_format_diagnostics(*s);
    phrase.calls[0] = 7;
    phrase.returns[0] = 3;
    phrase.transfers[0] = phrase.terminations[0] = phrase.faults[0] = phrase.budget_stops[0] = 1;
    auto& objects = utility_object_diagnostics(*s);
    objects.calls[5] = 11;
    objects.returns[5] = 10;
    objects.terminations[5] = 1;
    objects.original_calls[6] = 7;
    std::ostringstream network;
    replay::route_counts("network").report(*s, network);
    const auto sessions = network.str();
    if (std::count(sessions.begin(), sessions.end(), '\n') != 10 ||
        !sessions.contains("route count: network 0x1073ae10 cpp=11 returned=10 original=0 profile=0 exits=1\n") ||
        !sessions.contains("route count: network 0x1073aee0 cpp=0 returned=0 original=7 profile=0 exits=0\n"))
        throw std::runtime_error("Incomplete network report");
    std::ostringstream language;
    replay::route_counts("langlib").report(*s, language);
    const auto report = language.str();
    if (std::count(report.begin(), report.end(), '\n') != 15 ||
        !report.contains("route count: langlib 0x10727890 cpp=7 returned=3 original=0 profile=0 exits=4\n"))
        throw std::runtime_error("Incomplete language report");
    for (bool escape : {false, true}) {
        phrase.original_body = escape ? 0 : localization_format::format_phrase_entry;
        phrase.dispatch_escapes = escape;
        try {
            replay::route_counts("langlib").report(*s, language);
        } catch (const std::runtime_error&) {
            continue;
        }
        throw std::runtime_error("Unfinished language route was reported");
    }
    const auto& counters = replay::route_counts("forward_copy");
    std::ostringstream output;
    counters.report(*s, output);
    if (output.str() != "route count: forward_copy 0x10771110 cpp=17 returned=15 original=8 profile=3 exits=2\n")
        throw std::runtime_error("Wrong per-entry report");
    for (bool resume : {false, true}) {
        d.resume = resume ? forward_copy::entries[0] : 0;
        d.original_body = !resume;
        try {
            counters.report(*s, output);
        } catch (const std::runtime_error&) {
            continue;
        }
        throw std::runtime_error("Incomplete original route was reported");
    }
    try {
        replay::route_counts("absent");
    } catch (const std::invalid_argument&) {
        return;
    }
    throw std::runtime_error("Unknown route accepted");
}

// These two adapters currently have the same diagnostics type. Their
// defaults, selected routes and counters must stay separate in worker states.
void check_worker_storage() {
    auto source = std::make_unique<State>();
    auto worker = std::make_unique<State>();
    const State& original = *source;
    const State& copy = *worker;
    const void* schedule_default = &training_schedule_diagnostics(original);
    const void* staff_default = &virtual_staff_diagnostics(original);
    if (schedule_default == staff_default || schedule_default != &training_schedule_diagnostics(copy) ||
        staff_default != &virtual_staff_diagnostics(copy) || original.runtime_diagnostics || copy.runtime_diagnostics)
        throw std::runtime_error("Const route lookup allocated storage or mixed family defaults");

    training_schedule_diagnostics(*source).calls[0] = 3;
    virtual_staff_diagnostics(*source).calls[0] = 5;
    copy_configuration(*worker, original);
    if (training_schedule_diagnostics(copy).calls[0] != 3 || virtual_staff_diagnostics(copy).calls[0] != 5)
        throw std::runtime_error("Worker lost independent diagnostic counters");

    ++training_schedule_diagnostics(*worker).calls[0];
    if (training_schedule_diagnostics(copy).calls[0] != 4 || training_schedule_diagnostics(original).calls[0] != 3 ||
        virtual_staff_diagnostics(copy).calls[0] != 5)
        throw std::runtime_error("Worker counter update was lost or reached another state or family");

    auto empty = std::make_unique<State>();
    copy_configuration(*worker, *empty);
    if (copy.runtime_diagnostics || &training_schedule_diagnostics(copy) != schedule_default ||
        &virtual_staff_diagnostics(copy) != staff_default)
        throw std::runtime_error("Worker retained diagnostic storage after an empty configuration");
}

void check_session_ui() {
    auto current = std::make_unique<State>(), legacy = std::make_unique<State>();
    if (debugging_sidebar_available(*current) || legacy_session_ui(*current) || current->runtime_diagnostics)
        throw std::runtime_error("Unrequested replay UI on a fresh state");
    replay_session_ui(*legacy).legacy = true;
    if (!debugging_sidebar_available(*legacy) || native_debugging_available() || dispatch_debugging_sidebar(*legacy))
        throw std::runtime_error("Legacy sidebar missing or debugging commands enabled");
    legacy->wr<4>(64, 0x5678);
    if (holiday_return::pause(*legacy) || legacy->r<4>(64) != 0x5678)
        throw std::runtime_error("Legacy replay intercepted the original holiday delay");
    current->wr<4>(12, 123);
    if (!holiday_return::pause(*current) || current->r<4>(64) != 123 + holiday_return::holiday_pause_ms ||
        debugging_sidebar_available(*current))
        throw std::runtime_error("Legacy UI changed a second state");
    copy_configuration(*current, *legacy);
    if (!legacy_session_ui(*current)) throw std::runtime_error("Worker lost the replay UI");
    replay_session_ui(*current).legacy = false;
    if (!legacy_session_ui(*legacy)) throw std::runtime_error("Worker changed the caller's replay UI");
}

void check(const State& state, std::string_view only, bool recording = false) {
    for (const auto& route : routes) {
        const std::string_view name = route.name;
        const bool forced = recording && (name == "CM_AOT_DATE_ORIGINAL" || name == "CM_AOT_RNG_ORIGINAL");
        if (route.selected(state) != (forced || only == name || only == "all"))
            throw std::runtime_error("Wrong state selection for " + std::string(name) + " with " + std::string(only));
    }
}
}

int main() try {
    check_session_ui();
    check_worker_storage();
    check_counters();
    auto state = std::make_unique<State>();
    auto worker = std::make_unique<State>();
    for (const auto& route : routes) if (unsetenv(route.name)) throw std::runtime_error(route.name);
    select_original_routes(*state, false);
    check(*state, "none");
    for (const auto& route : routes) {
        for (const auto* value : {"", "0", "1"}) {
            if (setenv(route.name, value, 1)) throw std::runtime_error(route.name);
            std::ostringstream report;
            select_original_routes(*state, false, &report);
            check(*state, route.name);
            if (report.str() != std::string("original state route: ") + route.name + "\n")
                throw std::runtime_error("Unexpected route report");
            copy_configuration(*worker, *state);
            check(*worker, route.name);
        }
        if (unsetenv(route.name)) throw std::runtime_error(route.name);
    }
    select_original_routes(*state, true);
    check(*state, "none", true);
    for (const auto& route : routes) if (setenv(route.name, "1", 1)) throw std::runtime_error(route.name);
    select_original_routes(*state, false);
    check(*state, "all");
    for (const auto& route : routes) if (unsetenv(route.name)) throw std::runtime_error(route.name);
    select_original_routes(*state, false);
    check(*state, "none");
    std::cout << std::size(routes) << " state selections, worker copies, recording overrides and reset passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
