#include "engine_initialization_adapter.hpp"
#include "contract_manager_adapter.hpp"
#include "screen_manager_adapter.hpp"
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
#include "preferences_actions_adapter.hpp"
#include "preferences_screen_adapter.hpp"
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
    EngineInitializationDiagnostics engine_initialization;
    ContractManagerDiagnostics contract_manager;
    ScreenManagerDiagnostics screen_manager;
    UtilityObjectDiagnostics utility_object;
    TreeMutationDiagnostics tree_mutation;
    AggregateObjectDiagnostics aggregate_object;
    RecordGroupDiagnostics record_group;
    RecordQueryDiagnostics record_query;
    RecordHistoryDiagnostics record_history;
    MatchEngineDiagnostics match_engine;
    UnderdogDebugging underdogs;
    MatchResultDebugging match_results;
    ForcedPurchases purchases;
    ForcedStaffSignings staff_signings;
    MatchActorDiagnostics match_actor;
    ActorConstructionDiagnostics actor_construction;
    SpatialRoleDiagnostics spatial_role;
    MarkingPressureDiagnostics marking_pressure;
    PlayerDecisionDiagnostics player_decision;
    ActorMotionDiagnostics actor_motion;
    PlayerMovementDiagnostics player_movement;
    BallActionDiagnostics ball_action;
    BallContactDiagnostics ball_contact;
    MatchDisciplineDiagnostics match_discipline;
    MatchRandomDiagnostics match_random;
    ActorAttributesDiagnostics actor_attributes;
    InjuryRecordDiagnostics injury_record;
    InjuryProgressionDiagnostics injury_progression;
    InjuryClubEventsDiagnostics injury_club_events;
    InjuryReadoutsDiagnostics injury_readouts;
    InjuryReportingDiagnostics injury_reporting;
    InjuryBootstrapDiagnostics injury_bootstrap;
    InjuryPersistenceDiagnostics injury_persistence;
    InjuryDailyDiagnostics injury_daily;
    AwolRecordsDiagnostics awol_records;
    ContractQueryDiagnostics contract_query;
    ContractStorageDiagnostics contract_storage;
    ContractTermsDiagnostics contract_terms;
    ContractReviewDiagnostics contract_review;
    TransferOfferDiagnostics transfer_offer;
    TransferValuationDiagnostics transfer_valuation;
    TransferSynthesisDiagnostics transfer_synthesis;
    ClubShortlistStorageDiagnostics club_shortlist_storage;
    ShortlistCategoryDiagnostics shortlist_category;
    ShortlistLinksDiagnostics shortlist_links;
    ShortlistRecruitmentDiagnostics shortlist_recruitment;
    ShortlistAssessmentDiagnostics shortlist_assessment;
    ShortlistQuotationDiagnostics shortlist_quotation;
    ShortlistPolicyDiagnostics shortlist_policy;
    ProfileQualificationDiagnostics profile_qualification;
    ContractDraftDiagnostics contract_draft;
    ContractDisplayDiagnostics contract_display;
    MoneyValueDiagnostics money_value;
    MoneyTextDiagnostics money_text;
    MoneyConfigurationDiagnostics money_configuration;
    PreferencesDiagnostics preferences;
    PreferencesActionsDiagnostics preferences_actions;
    PreferencesScreenDiagnostics preferences_screen;
    LocalizationLookupDiagnostics localization_lookup;
    LocalizationFormatDiagnostics localization_format;
    LocalizationCatalogDiagnostics localization_catalog;
    RangeSamplingDiagnostics range_sampling;
    MatchTargetDiagnostics match_target;
    MatchSelectionDiagnostics match_selection;
    MatchSelectionSupportDiagnostics match_selection_support;
    ActorEncounterDiagnostics actor_encounter;
    MatchEventDiagnostics match_event;
    TrainingManagerDiagnostics training_manager;
    TrainingScheduleDiagnostics training_schedule;
    TrainingEditSessionDiagnostics training_edit_session;
    ForwardCopyDiagnostics forward_copy;
    ZipdirDiagnostics zipdir;
    RecordListDiagnostics record_list;
    VirtualStaffDiagnostics virtual_staff;
    SquadManagerDiagnostics squad_manager;
    RulingBodyDiagnostics ruling_body;
    RecordUtilsDiagnostics record_utils;
    LinkedTextDiagnostics linked_text;
    FixtureFilterDiagnostics fixture_filter;
    KeyNationDiagnostics key_nation;
    ActorFlagsDiagnostics actor_flags;
    ActorEffectsDiagnostics actor_effects;
    TargetAcceptanceDiagnostics target_acceptance;
    ActorActionDiagnostics actor_action;
    ActorPolicyDiagnostics actor_policy;
    TransferRecordDiagnostics transfer_record;
    TeamSpatialDiagnostics team_spatial;
    PitchDistanceDiagnostics pitch_distance;
    ActorOrderDiagnostics actor_order;
    MovementChoiceDiagnostics movement_choice;
    TeamLineDiagnostics team_line;
    ListSearchIndex list_search;
};
ListSearchIndex& list_search_index(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->list_search;
}
void note_list_mutation(State& state) { ++list_search_index(state).mutations; }
TeamLineDiagnostics& team_line_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->team_line;
}
const TeamLineDiagnostics& team_line_diagnostics(const State& state) {
    static const TeamLineDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->team_line : empty;
}
MovementChoiceDiagnostics& movement_choice_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->movement_choice;
}
const MovementChoiceDiagnostics& movement_choice_diagnostics(const State& state) {
    static const MovementChoiceDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->movement_choice : empty;
}
ActorOrderDiagnostics& actor_order_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_order;
}
const ActorOrderDiagnostics& actor_order_diagnostics(const State& state) {
    static const ActorOrderDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_order : empty;
}
PitchDistanceDiagnostics& pitch_distance_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->pitch_distance;
}
const PitchDistanceDiagnostics& pitch_distance_diagnostics(const State& state) {
    static const PitchDistanceDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->pitch_distance : empty;
}
TeamSpatialDiagnostics& team_spatial_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->team_spatial;
}
const TeamSpatialDiagnostics& team_spatial_diagnostics(const State& state) {
    static const TeamSpatialDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->team_spatial : empty;
}
InjuryRecordDiagnostics& injury_record_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->injury_record;
}
const InjuryRecordDiagnostics& injury_record_diagnostics(const State& state) {
    static const InjuryRecordDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->injury_record : empty;
}
InjuryProgressionDiagnostics& injury_progression_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->injury_progression;
}
const InjuryProgressionDiagnostics& injury_progression_diagnostics(const State& state) {
    static const InjuryProgressionDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->injury_progression : empty;
}
InjuryClubEventsDiagnostics& injury_club_events_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->injury_club_events;
}
const InjuryClubEventsDiagnostics& injury_club_events_diagnostics(const State& state) {
    static const InjuryClubEventsDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->injury_club_events : empty;
}
InjuryReadoutsDiagnostics& injury_readouts_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->injury_readouts;
}
const InjuryReadoutsDiagnostics& injury_readouts_diagnostics(const State& state) {
    static const InjuryReadoutsDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->injury_readouts : empty;
}
InjuryReportingDiagnostics& injury_reporting_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->injury_reporting;
}
const InjuryReportingDiagnostics& injury_reporting_diagnostics(const State& state) {
    static const InjuryReportingDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->injury_reporting : empty;
}
InjuryBootstrapDiagnostics& injury_bootstrap_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->injury_bootstrap;
}
const InjuryBootstrapDiagnostics& injury_bootstrap_diagnostics(const State& state) {
    static const InjuryBootstrapDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->injury_bootstrap : empty;
}
InjuryPersistenceDiagnostics& injury_persistence_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->injury_persistence;
}
const InjuryPersistenceDiagnostics& injury_persistence_diagnostics(const State& state) {
    static const InjuryPersistenceDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->injury_persistence : empty;
}
InjuryDailyDiagnostics& injury_daily_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->injury_daily;
}
const InjuryDailyDiagnostics& injury_daily_diagnostics(const State& state) {
    static const InjuryDailyDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->injury_daily : empty;
}
AwolRecordsDiagnostics& awol_records_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->awol_records;
}
const AwolRecordsDiagnostics& awol_records_diagnostics(const State& state) {
    static const AwolRecordsDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->awol_records : empty;
}
ActorAttributesDiagnostics& actor_attributes_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_attributes;
}
const ActorAttributesDiagnostics& actor_attributes_diagnostics(const State& state) {
    static const ActorAttributesDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_attributes : empty;
}
MatchRandomDiagnostics& match_random_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_random;
}
const MatchRandomDiagnostics& match_random_diagnostics(const State& state) {
    static const MatchRandomDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_random : empty;
}
MatchDisciplineDiagnostics& match_discipline_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_discipline;
}
const MatchDisciplineDiagnostics& match_discipline_diagnostics(const State& state) {
    static const MatchDisciplineDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_discipline : empty;
}
BallContactDiagnostics& ball_contact_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->ball_contact;
}
const BallContactDiagnostics& ball_contact_diagnostics(const State& state) {
    static const BallContactDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->ball_contact : empty;
}
BallActionDiagnostics& ball_action_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->ball_action;
}
const BallActionDiagnostics& ball_action_diagnostics(const State& state) {
    static const BallActionDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->ball_action : empty;
}
PlayerMovementDiagnostics& player_movement_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->player_movement;
}
const PlayerMovementDiagnostics& player_movement_diagnostics(const State& state) {
    static const PlayerMovementDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->player_movement : empty;
}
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
ActorMotionDiagnostics& actor_motion_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_motion;
}
const ActorMotionDiagnostics& actor_motion_diagnostics(const State& state) {
    static const ActorMotionDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_motion : empty;
}
PlayerDecisionDiagnostics& player_decision_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->player_decision;
}
const PlayerDecisionDiagnostics& player_decision_diagnostics(const State& state) {
    static const PlayerDecisionDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->player_decision : empty;
}
MarkingPressureDiagnostics& marking_pressure_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->marking_pressure;
}
const MarkingPressureDiagnostics& marking_pressure_diagnostics(const State& state) {
    static const MarkingPressureDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->marking_pressure : empty;
}
SpatialRoleDiagnostics& spatial_role_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->spatial_role;
}
const SpatialRoleDiagnostics& spatial_role_diagnostics(const State& state) {
    static const SpatialRoleDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->spatial_role : empty;
}
ActorConstructionDiagnostics& actor_construction_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_construction;
}
const ActorConstructionDiagnostics& actor_construction_diagnostics(const State& state) {
    static const ActorConstructionDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_construction : empty;
}
EngineInitializationDiagnostics& engine_initialization_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->engine_initialization;
}
ScreenManagerDiagnostics& screen_manager_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->screen_manager;
}
const ScreenManagerDiagnostics& screen_manager_diagnostics(const State& state) {
    static const ScreenManagerDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->screen_manager : empty;
}
ContractManagerDiagnostics& contract_manager_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->contract_manager;
}
const ContractManagerDiagnostics& contract_manager_diagnostics(const State& state) {
    static const ContractManagerDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->contract_manager : empty;
}
MatchActorDiagnostics& match_actor_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_actor;
}
const MatchActorDiagnostics& match_actor_diagnostics(const State& state) {
    static const MatchActorDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_actor : empty;
}
const EngineInitializationDiagnostics& engine_initialization_diagnostics(const State& state) {
    static const EngineInitializationDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->engine_initialization : empty;
}
UtilityObjectDiagnostics& utility_object_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->utility_object;
}
const UtilityObjectDiagnostics& utility_object_diagnostics(const State& state) {
    static const UtilityObjectDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->utility_object : empty;
}
TreeMutationDiagnostics& tree_mutation_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->tree_mutation;
}
const TreeMutationDiagnostics& tree_mutation_diagnostics(const State& state) {
    static const TreeMutationDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->tree_mutation : empty;
}

AggregateObjectDiagnostics& aggregate_object_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->aggregate_object;
}
const AggregateObjectDiagnostics& aggregate_object_diagnostics(const State& state) {
    static const AggregateObjectDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->aggregate_object : empty;
}

RecordGroupDiagnostics& record_group_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->record_group;
}
const RecordGroupDiagnostics& record_group_diagnostics(const State& state) {
    static const RecordGroupDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->record_group : empty;
}

RecordQueryDiagnostics& record_query_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->record_query;
}
const RecordQueryDiagnostics& record_query_diagnostics(const State& state) {
    static const RecordQueryDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->record_query : empty;
}

RecordHistoryDiagnostics& record_history_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->record_history;
}
const RecordHistoryDiagnostics& record_history_diagnostics(const State& state) {
    static const RecordHistoryDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->record_history : empty;
}

UnderdogDebugging& underdog_debugging(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->underdogs;
}
const UnderdogDebugging& underdog_debugging(const State& state) {
    static const UnderdogDebugging empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->underdogs : empty;
}

MatchResultDebugging& match_result_debugging(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_results;
}
const MatchResultDebugging& match_result_debugging(const State& state) {
    static const MatchResultDebugging empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_results : empty;
}

void clear_match_result_debugging(State& state) {
    if (!state.runtime_diagnostics) return;
    state.runtime_diagnostics->match_results = {};
    // Both features are session choices. The shared load/new-career boundary
    // must discard old underdog plans too. An active scope still owns its
    // attribute restoration and depth; clearing plans must not reset those.
    state.runtime_diagnostics->underdogs.fixtures.clear();
}

ForcedPurchases& forced_purchases(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->purchases;
}
const ForcedPurchases& forced_purchases(const State& state) {
    static const ForcedPurchases empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->purchases : empty;
}
void clear_forced_purchases(State& state) {
    if (state.runtime_diagnostics) state.runtime_diagnostics->purchases.offers.clear();
}

ForcedStaffSignings& forced_staff_signings(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->staff_signings;
}
const ForcedStaffSignings& forced_staff_signings(const State& state) {
    static const ForcedStaffSignings empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->staff_signings : empty;
}
void clear_forced_staff_signings(State& state) {
    if (state.runtime_diagnostics) state.runtime_diagnostics->staff_signings.clear();
}

MatchEngineDiagnostics& match_engine_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_engine;
}
const MatchEngineDiagnostics& match_engine_diagnostics(const State& state) {
    static const MatchEngineDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_engine : empty;
}

}

namespace cm::aot {
ContractQueryDiagnostics& contract_query_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->contract_query;
}
const ContractQueryDiagnostics& contract_query_diagnostics(const State& state) {
    static const ContractQueryDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->contract_query : empty;
}
}

namespace cm::aot {
ContractStorageDiagnostics& contract_storage_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->contract_storage;
}
const ContractStorageDiagnostics& contract_storage_diagnostics(const State& state) {
    static const ContractStorageDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->contract_storage : empty;
}
}

namespace cm::aot {
ContractTermsDiagnostics& contract_terms_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->contract_terms;
}
const ContractTermsDiagnostics& contract_terms_diagnostics(const State& state) {
    static const ContractTermsDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->contract_terms : empty;
}
}

namespace cm::aot {
ContractReviewDiagnostics& contract_review_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->contract_review;
}
const ContractReviewDiagnostics& contract_review_diagnostics(const State& state) {
    static const ContractReviewDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->contract_review : empty;
}
}

namespace cm::aot {
TransferOfferDiagnostics& transfer_offer_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->transfer_offer;
}
const TransferOfferDiagnostics& transfer_offer_diagnostics(const State& state) {
    static const TransferOfferDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->transfer_offer : empty;
}
}

namespace cm::aot {
TransferRecordDiagnostics& transfer_record_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->transfer_record;
}
const TransferRecordDiagnostics& transfer_record_diagnostics(const State& state) {
    static const TransferRecordDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->transfer_record : empty;
}
}

namespace cm::aot {
TransferValuationDiagnostics& transfer_valuation_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->transfer_valuation;
}
const TransferValuationDiagnostics& transfer_valuation_diagnostics(const State& state) {
    static const TransferValuationDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->transfer_valuation : empty;
}
TransferSynthesisDiagnostics& transfer_synthesis_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->transfer_synthesis;
}
const TransferSynthesisDiagnostics& transfer_synthesis_diagnostics(const State& state) {
    static const TransferSynthesisDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->transfer_synthesis : empty;
}
ClubShortlistStorageDiagnostics& club_shortlist_storage_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->club_shortlist_storage;
}
const ClubShortlistStorageDiagnostics& club_shortlist_storage_diagnostics(const State& state) {
    static const ClubShortlistStorageDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->club_shortlist_storage : empty;
}
ShortlistCategoryDiagnostics& shortlist_category_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->shortlist_category;
}
const ShortlistCategoryDiagnostics& shortlist_category_diagnostics(const State& state) {
    static const ShortlistCategoryDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->shortlist_category : empty;
}
ShortlistLinksDiagnostics& shortlist_links_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->shortlist_links;
}
const ShortlistLinksDiagnostics& shortlist_links_diagnostics(const State& state) {
    static const ShortlistLinksDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->shortlist_links : empty;
}
ShortlistRecruitmentDiagnostics& shortlist_recruitment_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->shortlist_recruitment;
}
const ShortlistRecruitmentDiagnostics& shortlist_recruitment_diagnostics(const State& state) {
    static const ShortlistRecruitmentDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->shortlist_recruitment : empty;
}
ShortlistAssessmentDiagnostics& shortlist_assessment_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->shortlist_assessment;
}
const ShortlistAssessmentDiagnostics& shortlist_assessment_diagnostics(const State& state) {
    static const ShortlistAssessmentDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->shortlist_assessment : empty;
}
ShortlistQuotationDiagnostics& shortlist_quotation_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->shortlist_quotation;
}
const ShortlistQuotationDiagnostics& shortlist_quotation_diagnostics(const State& state) {
    static const ShortlistQuotationDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->shortlist_quotation : empty;
}
ShortlistPolicyDiagnostics& shortlist_policy_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->shortlist_policy;
}
const ShortlistPolicyDiagnostics& shortlist_policy_diagnostics(const State& state) {
    static const ShortlistPolicyDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->shortlist_policy : empty;
}
ProfileQualificationDiagnostics& profile_qualification_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->profile_qualification;
}
const ProfileQualificationDiagnostics& profile_qualification_diagnostics(const State& state) {
    static const ProfileQualificationDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->profile_qualification : empty;
}
ContractDraftDiagnostics& contract_draft_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->contract_draft;
}
const ContractDraftDiagnostics& contract_draft_diagnostics(const State& state) {
    static const ContractDraftDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->contract_draft : empty;
}
ContractDisplayDiagnostics& contract_display_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->contract_display;
}
const ContractDisplayDiagnostics& contract_display_diagnostics(const State& state) {
    static const ContractDisplayDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->contract_display : empty;
}
MoneyValueDiagnostics& money_value_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->money_value;
}
const MoneyValueDiagnostics& money_value_diagnostics(const State& state) {
    static const MoneyValueDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->money_value : empty;
}
MoneyTextDiagnostics& money_text_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->money_text;
}
const MoneyTextDiagnostics& money_text_diagnostics(const State& state) {
    static const MoneyTextDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->money_text : empty;
}
MoneyConfigurationDiagnostics& money_configuration_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->money_configuration;
}
const MoneyConfigurationDiagnostics& money_configuration_diagnostics(const State& state) {
    static const MoneyConfigurationDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->money_configuration : empty;
}
PreferencesDiagnostics& preferences_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->preferences;
}
const PreferencesDiagnostics& preferences_diagnostics(const State& state) {
    static const PreferencesDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->preferences : empty;
}
PreferencesActionsDiagnostics& preferences_actions_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->preferences_actions;
}
const PreferencesActionsDiagnostics& preferences_actions_diagnostics(const State& state) {
    static const PreferencesActionsDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->preferences_actions : empty;
}
PreferencesScreenDiagnostics& preferences_screen_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->preferences_screen;
}
const PreferencesScreenDiagnostics& preferences_screen_diagnostics(const State& state) {
    static const PreferencesScreenDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->preferences_screen : empty;
}
LocalizationLookupDiagnostics& localization_lookup_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->localization_lookup;
}
const LocalizationLookupDiagnostics& localization_lookup_diagnostics(const State& state) {
    static const LocalizationLookupDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->localization_lookup : empty;
}
LocalizationFormatDiagnostics& localization_format_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->localization_format;
}
const LocalizationFormatDiagnostics& localization_format_diagnostics(const State& state) {
    static const LocalizationFormatDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->localization_format : empty;
}
LocalizationCatalogDiagnostics& localization_catalog_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->localization_catalog;
}
const LocalizationCatalogDiagnostics& localization_catalog_diagnostics(const State& state) {
    static const LocalizationCatalogDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->localization_catalog : empty;
}
RangeSamplingDiagnostics& range_sampling_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->range_sampling;
}
const RangeSamplingDiagnostics& range_sampling_diagnostics(const State& state) {
    static const RangeSamplingDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->range_sampling : empty;
}
MatchTargetDiagnostics& match_target_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_target;
}
const MatchTargetDiagnostics& match_target_diagnostics(const State& state) {
    static const MatchTargetDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_target : empty;
}
MatchSelectionDiagnostics& match_selection_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_selection;
}
const MatchSelectionDiagnostics& match_selection_diagnostics(const State& state) {
    static const MatchSelectionDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_selection : empty;
}
MatchSelectionSupportDiagnostics& match_selection_support_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_selection_support;
}
const MatchSelectionSupportDiagnostics& match_selection_support_diagnostics(const State& state) {
    static const MatchSelectionSupportDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_selection_support : empty;
}
ActorEncounterDiagnostics& actor_encounter_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_encounter;
}
const ActorEncounterDiagnostics& actor_encounter_diagnostics(const State& state) {
    static const ActorEncounterDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_encounter : empty;
}
MatchEventDiagnostics& match_event_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->match_event;
}
const MatchEventDiagnostics& match_event_diagnostics(const State& state) {
    static const MatchEventDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->match_event : empty;
}
TrainingManagerDiagnostics& training_manager_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->training_manager;
}
const TrainingManagerDiagnostics& training_manager_diagnostics(const State& state) {
    static const TrainingManagerDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->training_manager : empty;
}
TrainingScheduleDiagnostics& training_schedule_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->training_schedule;
}
const TrainingScheduleDiagnostics& training_schedule_diagnostics(const State& state) {
    static const TrainingScheduleDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->training_schedule : empty;
}
TrainingEditSessionDiagnostics& training_edit_session_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->training_edit_session;
}
const TrainingEditSessionDiagnostics& training_edit_session_diagnostics(const State& state) {
    static const TrainingEditSessionDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->training_edit_session : empty;
}
ForwardCopyDiagnostics& forward_copy_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->forward_copy;
}
const ForwardCopyDiagnostics& forward_copy_diagnostics(const State& state) {
    static const ForwardCopyDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->forward_copy : empty;
}
ZipdirDiagnostics& zipdir_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->zipdir;
}
const ZipdirDiagnostics& zipdir_diagnostics(const State& state) {
    static const ZipdirDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->zipdir : empty;
}
RecordListDiagnostics& record_list_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->record_list;
}
const RecordListDiagnostics& record_list_diagnostics(const State& state) {
    static const RecordListDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->record_list : empty;
}
VirtualStaffDiagnostics& virtual_staff_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->virtual_staff;
}
const VirtualStaffDiagnostics& virtual_staff_diagnostics(const State& state) {
    static const VirtualStaffDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->virtual_staff : empty;
}
SquadManagerDiagnostics& squad_manager_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->squad_manager;
}
const SquadManagerDiagnostics& squad_manager_diagnostics(const State& state) {
    static const SquadManagerDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->squad_manager : empty;
}
RulingBodyDiagnostics& ruling_body_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->ruling_body;
}
const RulingBodyDiagnostics& ruling_body_diagnostics(const State& state) {
    static const RulingBodyDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->ruling_body : empty;
}
RecordUtilsDiagnostics& record_utils_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->record_utils;
}
const RecordUtilsDiagnostics& record_utils_diagnostics(const State& state) {
    static const RecordUtilsDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->record_utils : empty;
}
LinkedTextDiagnostics& linked_text_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->linked_text;
}
const LinkedTextDiagnostics& linked_text_diagnostics(const State& state) {
    static const LinkedTextDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->linked_text : empty;
}
FixtureFilterDiagnostics& fixture_filter_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->fixture_filter;
}
const FixtureFilterDiagnostics& fixture_filter_diagnostics(const State& state) {
    static const FixtureFilterDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->fixture_filter : empty;
}
KeyNationDiagnostics& key_nation_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->key_nation;
}
const KeyNationDiagnostics& key_nation_diagnostics(const State& state) {
    static const KeyNationDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->key_nation : empty;
}
ActorFlagsDiagnostics& actor_flags_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_flags;
}
const ActorFlagsDiagnostics& actor_flags_diagnostics(const State& state) {
    static const ActorFlagsDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_flags : empty;
}
ActorEffectsDiagnostics& actor_effects_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_effects;
}
const ActorEffectsDiagnostics& actor_effects_diagnostics(const State& state) {
    static const ActorEffectsDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_effects : empty;
}
TargetAcceptanceDiagnostics& target_acceptance_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->target_acceptance;
}
const TargetAcceptanceDiagnostics& target_acceptance_diagnostics(const State& state) {
    static const TargetAcceptanceDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->target_acceptance : empty;
}
}

namespace cm::aot {
ActorActionDiagnostics& actor_action_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_action;
}
const ActorActionDiagnostics& actor_action_diagnostics(const State& state) {
    static const ActorActionDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_action : empty;
}
}

namespace cm::aot {
ActorPolicyDiagnostics& actor_policy_diagnostics(State& state) {
    if (!state.runtime_diagnostics) state.runtime_diagnostics = std::make_unique<RuntimeDiagnostics>();
    return state.runtime_diagnostics->actor_policy;
}
const ActorPolicyDiagnostics& actor_policy_diagnostics(const State& state) {
    static const ActorPolicyDiagnostics empty;
    return state.runtime_diagnostics ? state.runtime_diagnostics->actor_policy : empty;
}
}
