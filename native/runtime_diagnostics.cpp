#include "engine_initialization_adapter.hpp"
#include "contract_manager_adapter.hpp"
#include "screen_manager_adapter.hpp"
#include "compat/replay/session_ui.hpp"
#include "utility_object_adapter.hpp"
#include "tree_mutation_adapter.hpp"
#include "aggregate_object_adapter.hpp"
#include "record_group_adapter.hpp"
#include "record_query_adapter.hpp"
#include "record_history_adapter.hpp"
#include "match_engine_adapter.hpp"
#include "debug_underdogs.hpp"
#include "debug_match_results.hpp"
#include "debug_force_purchase.hpp"
#include "debug_force_staff_signing.hpp"
#include "match_actor_adapter.hpp"
#include "actor_construction_adapter.hpp"
#include "spatial_role_adapter.hpp"
#include "marking_pressure_adapter.hpp"
#include "player_decision_adapter.hpp"
#include "actor_motion_adapter.hpp"
#include "player_movement_adapter.hpp"
#include "ball_action_adapter.hpp"
#include "ball_contact_adapter.hpp"
#include "match_discipline_adapter.hpp"
#include "match_random_adapter.hpp"
#include "actor_attributes_adapter.hpp"
#include "injury_record_adapter.hpp"
#include "injury_progression_adapter.hpp"
#include "injury_club_events_adapter.hpp"
#include "injury_readouts_adapter.hpp"
#include "injury_reporting_adapter.hpp"
#include "injury_bootstrap_adapter.hpp"
#include "injury_persistence_adapter.hpp"
#include "injury_daily_adapter.hpp"
#include "awol_records_adapter.hpp"
#include "contract_query_adapter.hpp"
#include "contract_storage_adapter.hpp"
#include "contract_terms_adapter.hpp"
#include "contract_review_adapter.hpp"
#include "transfer_offer_adapter.hpp"
#include "transfer_valuation_adapter.hpp"
#include "transfer_synthesis_adapter.hpp"
#include "club_shortlist_storage_adapter.hpp"
#include "shortlist_category_adapter.hpp"
#include "shortlist_links_adapter.hpp"
#include "shortlist_recruitment_adapter.hpp"
#include "shortlist_assessment_adapter.hpp"
#include "shortlist_quotation_adapter.hpp"
#include "shortlist_policy_adapter.hpp"
#include "profile_qualification_adapter.hpp"
#include "contract_draft_adapter.hpp"
#include "contract_display_adapter.hpp"
#include "money_value_adapter.hpp"
#include "money_text_adapter.hpp"
#include "money_configuration_adapter.hpp"
#include "preferences_adapter.hpp"
#include "localization_lookup_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "localization_catalog_adapter.hpp"
#include "range_sampling_adapter.hpp"
#include "match_target_adapter.hpp"
#include "match_selection_adapter.hpp"
#include "match_selection_support_adapter.hpp"
#include "actor_encounter_adapter.hpp"
#include "match_event_adapter.hpp"
#include "training_manager_adapter.hpp"
#include "training_schedule_adapter.hpp"
#include "training_edit_session_adapter.hpp"
#include "forward_copy_adapter.hpp"
#include "zipdir_adapter.hpp"
#include "record_list_adapter.hpp"
#include "virtual_staff_adapter.hpp"
#include "squad_manager_adapter.hpp"
#include "ruling_body_adapter.hpp"
#include "record_utils_adapter.hpp"
#include "linked_text_adapter.hpp"
#include "officials_manager_adapter.hpp"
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
#include "file_open_adapter.hpp"
#include "host_country_adapter.hpp"
#include "stadium_adapter.hpp"
#include "match_attendance_adapter.hpp"
#include "fixture_filter_adapter.hpp"
#include "key_nation_adapter.hpp"
#include "actor_flags_adapter.hpp"
#include "actor_effects_adapter.hpp"
#include "target_acceptance_adapter.hpp"
#include "actor_action_adapter.hpp"
#include "actor_policy_adapter.hpp"
#include "transfer_record_adapter.hpp"
#include "team_spatial_adapter.hpp"
#include "pitch_distance_adapter.hpp"
#include "actor_order_adapter.hpp"
#include "movement_choice_adapter.hpp"
#include "team_line_adapter.hpp"
#include "list_search.hpp"
#include "list_search_index.hpp"

namespace cm::aot {
// Owned process-local metadata. Extending this private definition does not
// alter State or the layout seen by the 1,922 generated translation units.
struct RuntimeDiagnostics {
#define CM_DIAGNOSTICS(Type, field, accessor) Type field;
#include "compat/runtime/diagnostics.inc"
#undef CM_DIAGNOSTICS
    ListSearchIndex list_search;
};

namespace {
RuntimeDiagnostics& writable_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return *state.runtime_diagnostics;
}
} // namespace

// Reading an unused state leaves it unallocated. Each accessor keeps its
// own empty instance even when two families have the same diagnostics type.
#define CM_DIAGNOSTICS(Type, field, accessor)                                             \
    Type& accessor(State& state) { return writable_diagnostics(state).field; }            \
    const Type& accessor(const State& state) {                                            \
        static const Type empty;                                                          \
        return state.runtime_diagnostics ? state.runtime_diagnostics->field : empty;      \
    }
#include "compat/runtime/diagnostics.inc"
#undef CM_DIAGNOSTICS

ListSearchIndex& list_search_index(State& state) { return writable_diagnostics(state).list_search; }
void note_list_mutation(State& state) { ++list_search_index(state).mutations; }

State::State() = default;
State::~State() = default;
void copy_configuration(State& to, const State& from) {
    to.calendar_original = from.calendar_original; to.date_subsystem_original = from.date_subsystem_original;
    to.date_entry_original = from.date_entry_original; to.date_difference_original = from.date_difference_original;
    to.date_ordering_original = from.date_ordering_original; to.date_before_original = from.date_before_original;
    to.date_month_original = from.date_month_original;
    to.date_day_of_month_original = from.date_day_of_month_original;
    to.date_weekday_original = from.date_weekday_original; to.rng_original = from.rng_original;
    to.rng_trace = from.rng_trace; to.rng_entry_original = from.rng_entry_original;
    to.rng_observer = from.rng_observer; to.background_original = from.background_original;
    to.background_entry_original = from.background_entry_original; to.background_observer = from.background_observer;
    to.collection_original = from.collection_original; to.collection_entry_original = from.collection_entry_original;
    to.collection_observer = from.collection_observer; to.string_original = from.string_original;
    to.string_entry_original = from.string_entry_original; to.string_observer = from.string_observer;
    to.memory_primitives_original = from.memory_primitives_original;
    to.memory_primitives_entry_original = from.memory_primitives_entry_original;
    to.memory_primitives_observer = from.memory_primitives_observer;
    to.integer_parsing_original = from.integer_parsing_original;
    to.integer_parsing_entry_original = from.integer_parsing_entry_original;
    to.integer_parsing_observer = from.integer_parsing_observer;
    to.formatted_input_original = from.formatted_input_original;
    to.formatted_input_entry_original = from.formatted_input_entry_original;
    to.formatted_input_observer = from.formatted_input_observer;
    to.formatted_output_original = from.formatted_output_original;
    to.formatted_output_entry_original = from.formatted_output_entry_original;
    to.formatted_output_observer = from.formatted_output_observer;
    to.character_conversion_original = from.character_conversion_original;
    to.character_conversion_entry_original = from.character_conversion_entry_original;
    to.character_conversion_observer = from.character_conversion_observer;
    to.floating_input_original = from.floating_input_original;
    to.floating_input_observer = from.floating_input_observer; to.allocator_original = from.allocator_original;
    to.allocator_entry_original = from.allocator_entry_original; to.allocator_observer = from.allocator_observer;
    to.stream_buffer_original = from.stream_buffer_original;
    to.stream_buffer_entry_original = from.stream_buffer_entry_original;
    to.stream_buffer_observer = from.stream_buffer_observer; to.stream_io_original = from.stream_io_original;
    to.stream_io_entry_original = from.stream_io_entry_original; to.stream_io_observer = from.stream_io_observer;
    to.file_path_original = from.file_path_original; to.file_path_entry_original = from.file_path_entry_original;
    to.file_path_observer = from.file_path_observer; to.runtime_lifecycle_original = from.runtime_lifecycle_original;
    to.runtime_lifecycle_entry_original = from.runtime_lifecycle_entry_original;
    to.runtime_lifecycle_observer = from.runtime_lifecycle_observer;
    to.code_fragment_original = from.code_fragment_original;
    to.code_fragment_entry_original = from.code_fragment_entry_original;
    to.code_fragment_observer = from.code_fragment_observer;
    to.cpp_object_storage_original = from.cpp_object_storage_original;
    to.cpp_object_storage_entry_original = from.cpp_object_storage_entry_original;
    to.cpp_object_storage_observer = from.cpp_object_storage_observer;
    to.exception_runtime_original = from.exception_runtime_original;
    to.exception_runtime_entry_original = from.exception_runtime_entry_original;
    to.exception_runtime_observer = from.exception_runtime_observer;
    to.file_controller_original = from.file_controller_original;
    to.file_controller_entry_original = from.file_controller_entry_original;
    to.file_controller_observer = from.file_controller_observer;
    to.compiler_arithmetic_original = from.compiler_arithmetic_original;
    to.compiler_arithmetic_entry_original = from.compiler_arithmetic_entry_original;
    to.compiler_arithmetic_observer = from.compiler_arithmetic_observer;
    to.register_context_original = from.register_context_original;
    to.register_context_entry_original = from.register_context_entry_original;
    to.register_context_observer = from.register_context_observer;
    to.stdlib_core_original = from.stdlib_core_original;
    to.stdlib_core_entry_original = from.stdlib_core_entry_original;
    to.stdlib_core_observer = from.stdlib_core_observer; to.time_runtime_original = from.time_runtime_original;
    to.time_runtime_entry_original = from.time_runtime_entry_original;
    to.time_runtime_observer = from.time_runtime_observer;
    to.import_descriptor_original = from.import_descriptor_original;
    to.import_descriptor_entry_original = from.import_descriptor_entry_original;
    to.import_descriptor_observer = from.import_descriptor_observer;
    to.native_service_original = from.native_service_original;
    to.native_service_entry_original = from.native_service_entry_original;
    to.native_service_observer = from.native_service_observer;
    if (from.runtime_diagnostics) to.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>(*from.runtime_diagnostics);
    else to.runtime_diagnostics.reset();
}

void clear_match_result_debugging(State& state) {
    if (!state.runtime_diagnostics) return;
    state.runtime_diagnostics->match_results = {};
    // Both features are session choices. The shared load/new-career boundary
    // must discard old underdog plans too. An active scope still owns its
    // attribute restoration and depth; clearing plans must not reset those.
    state.runtime_diagnostics->underdogs.fixtures.clear();
}

void clear_forced_purchases(State& state) {
    if (state.runtime_diagnostics) state.runtime_diagnostics->purchases.offers.clear();
}

void clear_forced_staff_signings(State& state) {
    if (state.runtime_diagnostics) state.runtime_diagnostics->staff_signings.clear();
}
} // namespace cm::aot
