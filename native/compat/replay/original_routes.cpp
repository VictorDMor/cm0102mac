#include "compat/replay/original_routes.hpp"
#include "aot_runtime.hpp"
#include "engine_initialization_adapter.hpp"
#include "utility_object_adapter.hpp"
#include "tree_mutation_adapter.hpp"
#include "aggregate_object_adapter.hpp"
#include "record_group_adapter.hpp"
#include "record_query_adapter.hpp"
#include "record_history_adapter.hpp"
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
#include <cstdlib>
#include <ostream>

namespace cm::aot {
void select_original_routes(State& state, bool recording, std::ostream* report) {
    const auto original_requested = [report](const char* name) {
        if (!std::getenv(name)) return false;
        if (report) *report << "original state route: " << name << '\n';
        return true;
    };
    state.calendar_original = recording || original_requested("CM_AOT_DATE_ORIGINAL");
    state.rng_original = recording || original_requested("CM_AOT_RNG_ORIGINAL");
    state.string_original = original_requested("CM_AOT_STRING_CORE_ORIGINAL");
    state.formatted_input_original = original_requested("CM_AOT_FORMATTED_INPUT_ORIGINAL");
    state.formatted_output_original = original_requested("CM_AOT_FORMATTED_OUTPUT_ORIGINAL");
    state.character_conversion_original = original_requested("CM_AOT_CHARACTER_CONVERSION_ORIGINAL");
    state.floating_input_original = original_requested("CM_AOT_FLOATING_INPUT_ORIGINAL");
    state.allocator_original = original_requested("CM_AOT_ALLOCATOR_ORIGINAL");
    state.stream_buffer_original = original_requested("CM_AOT_STREAM_BUFFER_ORIGINAL");
    state.stream_io_original = original_requested("CM_AOT_STREAM_IO_ORIGINAL");
    state.integer_parsing_original = original_requested("CM_AOT_INTEGER_PARSING_ORIGINAL");
    state.compiler_arithmetic_original = original_requested("CM_AOT_COMPILER_ARITHMETIC_ORIGINAL");
    state.time_runtime_original = original_requested("CM_AOT_TIME_RUNTIME_ORIGINAL");
    engine_initialization_diagnostics(state).original = original_requested("CM_AOT_ENGINE_INITIALIZATION_ORIGINAL");
    record_history_diagnostics(state).original = original_requested("CM_AOT_RECORD_HISTORY_ORIGINAL");
    match_event_diagnostics(state).original = original_requested("CM_AOT_MATCH_EVENT_ORIGINAL");
    training_manager_diagnostics(state).original = original_requested("CM_AOT_TRAINING_MANAGER_ORIGINAL");
    training_schedule_diagnostics(state).original = original_requested("CM_AOT_TRAINING_SCHEDULE_ORIGINAL");
    training_edit_session_diagnostics(state).original = original_requested("CM_AOT_TRAINING_EDIT_SESSION_ORIGINAL");
    forward_copy_diagnostics(state).original = original_requested("CM_AOT_FORWARD_COPY_ORIGINAL");
    zipdir_diagnostics(state).original = original_requested("CM_AOT_ZIPDIR_ORIGINAL");
    record_list_diagnostics(state).original = original_requested("CM_AOT_RECORD_LIST_ORIGINAL");
    virtual_staff_diagnostics(state).original = original_requested("CM_AOT_VIRTUAL_STAFF_ORIGINAL");
    squad_manager_diagnostics(state).original = original_requested("CM_AOT_SQUAD_MANAGER_ORIGINAL");
    file_llist_diagnostics(state).original = original_requested("CM_AOT_FILE_LLIST_ORIGINAL");
    gui_utils_diagnostics(state).original = original_requested("CM_AOT_GUI_UTILS_ORIGINAL");
    team_award_diagnostics(state).original = original_requested("CM_AOT_TEAM_AWARD_ORIGINAL");
    award_base_diagnostics(state).original = original_requested("CM_AOT_AWARD_BASE_ORIGINAL");
    award_screens_diagnostics(state).original = original_requested("CM_AOT_AWARD_SCREENS_ORIGINAL");
    transfer_rule_base_diagnostics(state).original = original_requested("CM_AOT_TRANSFER_RULE_BASE_ORIGINAL");
    national_transfer_rules_diagnostics(state).original = original_requested("CM_AOT_NATIONAL_TRANSFER_RULES_ORIGINAL");
    player_search_diagnostics(state).original = original_requested("CM_AOT_PLAYER_SEARCH_ORIGINAL");
    menubar_diagnostics(state).original = original_requested("CM_AOT_MENUBAR_ORIGINAL");
    tournament_awards_diagnostics(state).original = original_requested("CM_AOT_TOURNAMENT_AWARDS_ORIGINAL");
    domestic_awards_diagnostics(state).original = original_requested("CM_AOT_DOMESTIC_AWARDS_ORIGINAL");
    press_news_diagnostics(state).original = original_requested("CM_AOT_PRESS_NEWS_ORIGINAL");
    staff_records_diagnostics(state).original = original_requested("CM_AOT_STAFF_RECORDS_ORIGINAL");
    year_award_diagnostics(state).original = original_requested("CM_AOT_YEAR_AWARD_ORIGINAL");
    month_award_diagnostics(state).original = original_requested("CM_AOT_MONTH_AWARD_ORIGINAL");
    month_ratings_diagnostics(state).original = original_requested("CM_AOT_MONTH_RATINGS_ORIGINAL");
    year_ratings_diagnostics(state).original = original_requested("CM_AOT_YEAR_RATINGS_ORIGINAL");
    area_diagnostics(state).original = original_requested("CM_AOT_AREA_ORIGINAL");
    guio_diagnostics(state).original = original_requested("CM_AOT_GUIO_ORIGINAL");
    const bool language = original_requested("CM_AOT_LANGLIB_ORIGINAL");
    langlib_diagnostics(state).original = language;
    localization_catalog_diagnostics(state).original = language;
    localization_format_diagnostics(state).original = language;
    localization_lookup_diagnostics(state).original = language;
    file_open_diagnostics(state).original = original_requested("CM_AOT_FILE_OPEN_ORIGINAL");
    host_country_diagnostics(state).original = original_requested("CM_AOT_HOST_COUNTRY_ORIGINAL");
    stadium_diagnostics(state).original = original_requested("CM_AOT_STADIUM_ORIGINAL");
    match_attendance_diagnostics(state).original = original_requested("CM_AOT_MATCH_ATTENDANCE_ORIGINAL");
    fixture_filter_diagnostics(state).original = original_requested("CM_AOT_FIXTURE_FILTER_ORIGINAL");
    ruling_body_diagnostics(state).original = original_requested("CM_AOT_RULING_BODY_ORIGINAL");
    record_utils_diagnostics(state).original = original_requested("CM_AOT_RECORD_UTILS_ORIGINAL");
    linked_text_diagnostics(state).original = original_requested("CM_AOT_LINKED_TEXT_ORIGINAL");
    officials_manager_diagnostics(state).original = original_requested("CM_AOT_OFFICIALS_MANAGER_ORIGINAL");
    key_nation_diagnostics(state).original = original_requested("CM_AOT_KEY_NATION_ORIGINAL");
    const bool day = original_requested("CM_AOT_MATCH_DAY_ORIGINAL");
    match_day_diagnostics(state).original = day;
    match_engine_diagnostics(state).entry_original[0] = day;
    match_engine_diagnostics(state).entry_original[1] = day;
    match_engine_diagnostics(state).original = original_requested("CM_AOT_MATCH_ENGINE_ORIGINAL");
    record_query_diagnostics(state).original = original_requested("CM_AOT_RECORD_QUERY_ORIGINAL");
    record_group_diagnostics(state).original = original_requested("CM_AOT_RECORD_GROUP_ORIGINAL");
    aggregate_object_diagnostics(state).original = original_requested("CM_AOT_AGGREGATE_OBJECT_ORIGINAL");
    tree_mutation_diagnostics(state).original = original_requested("CM_AOT_TREE_MUTATION_ORIGINAL");
    tcpip_diagnostics(state).original = original_requested("CM_AOT_TCPIP_ORIGINAL");
    setup_diagnostics(state).original = original_requested("CM_AOT_SETUP_ORIGINAL");
    setup_start_diagnostics(state).original = original_requested("CM_AOT_SETUP_START_ORIGINAL");
    const bool network = original_requested("CM_AOT_NETWORK_ORIGINAL");
    network_diagnostics(state).original = network;
    utility_object_diagnostics(state).entry_original[5] = network;
    utility_object_diagnostics(state).entry_original[6] = network;
    utility_object_diagnostics(state).original = original_requested("CM_AOT_UTILITY_OBJECT_ORIGINAL");
    state.native_service_original = original_requested("CM_AOT_NATIVE_SERVICE_ORIGINAL");
    state.import_descriptor_original = original_requested("CM_AOT_IMPORT_DESCRIPTOR_ORIGINAL");
    state.register_context_original = original_requested("CM_AOT_REGISTER_CONTEXT_ORIGINAL");
    state.memory_primitives_original = original_requested("CM_AOT_MEMORY_PRIMITIVES_ORIGINAL");
    state.collection_original = original_requested("CM_AOT_COLLECTION_LOOKUP_ORIGINAL");
}
}
