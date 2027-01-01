cmake_minimum_required(VERSION 3.28)
project(CM0102AheadOfTime LANGUAGES CXX OBJCXX)
if(NOT APPLE OR NOT CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
    message(FATAL_ERROR "The native port experiment requires Apple Silicon")
endif()
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_OBJCXX_STANDARD 23)
set(CMAKE_OBJCXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_ARCHITECTURES arm64)
set(CM_GENERATED_DIR "" CACHE PATH "Output of tools/compile_recomp.py")
if(NOT EXISTS "${CM_GENERATED_DIR}/compilation.json")
    message(FATAL_ERROR "Set CM_GENERATED_DIR to a completed AOT compilation")
endif()
file(GLOB CM_GENERATED_SOURCES CONFIGURE_DEPENDS "${CM_GENERATED_DIR}/*.cpp")
# Only the form-layout translation unit sees Yoga. Its flags and headers do
# not propagate into the original simulation or generated PowerPC pages.
file(GLOB_RECURSE CM_YOGA_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/vendor/yoga/*.cpp")
add_library(cm_yoga STATIC ${CM_YOGA_SOURCES})
target_include_directories(cm_yoga SYSTEM PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/vendor")
set_target_properties(cm_yoga PROPERTIES CXX_STANDARD 20 POSITION_INDEPENDENT_CODE ON)
add_library(cm_form_layout STATIC form_layout.cpp ui_kit.cpp club_squad_layout.cpp)
target_link_libraries(cm_form_layout PRIVATE cm_yoga)
target_compile_options(cm_form_layout PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_library(cm_audio STATIC audio_bridge.mm audio_samples.cpp)
target_include_directories(cm_audio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm_audio PRIVATE -Wall -Wextra -Werror -Wpedantic "$<$<COMPILE_LANGUAGE:OBJCXX>:-fobjc-arc>")
target_link_libraries(cm_audio PUBLIC "-framework AVFAudio" "-framework Foundation")
add_library(cm_ui STATIC presentation_frame.cpp ui_bridge.mm ui_event_queue.cpp main_thread.mm native_drawing_view.mm print_panels.mm presentation.cpp menu_resource.cpp dialog_resource.cpp regions.cpp cursor_resource.cpp)
target_compile_options(cm_ui PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc)
target_link_libraries(cm_ui PUBLIC "-framework AppKit" "-framework Carbon" "-framework CoreText")
add_library(cm_aot STATIC cpp_object_storage_adapter.cpp cpp_object_storage_arrays.cpp cpp_object_storage_allocation.cpp code_fragment_adapter.cpp code_fragment_registration.cpp code_fragment_lookup.cpp code_fragment_metadata.cpp runtime_lifecycle_adapter.cpp runtime_lifecycle_objects.cpp runtime_lifecycle_exit.cpp runtime_lifecycle_signal.cpp file_path_adapter.cpp file_path_names.cpp file_path_specs.cpp file_path_resolution.cpp file_controller_adapter.cpp file_controller_state.cpp file_controller_streams.cpp file_controller_paths.cpp file_controller_forks.cpp file_reference_bridge.cpp unicode_bridge.cpp fork_io_bridge.cpp stream_io_adapter.cpp stream_io_characters.cpp stream_io_read.cpp stream_io_write.cpp stream_buffer_adapter.cpp stream_buffer_storage.cpp stream_buffer_transfer.cpp stream_buffer_lifecycle.cpp allocator_adapter.cpp allocator_arenas.cpp allocator_pools.cpp allocator_facades.cpp formatted_output_adapter.cpp formatted_output_format.cpp formatted_output_numbers.cpp formatted_output_float.cpp formatted_output_descriptor.cpp formatted_output_facades.cpp floating_input_adapter.cpp decimal_input_bridge.cpp character_conversion_adapter.cpp formatted_input_adapter.cpp integer_parsing_adapter.cpp memory_primitives_adapter.cpp string_core_adapter.cpp collection_lookup_adapter.cpp background_selection_adapter.cpp rng_core_adapter.cpp date_subsystem_adapter.cpp date_subsystem_audit.cpp calendar_adapter.cpp aot_runtime.cpp aot_integrity.cpp performance_trace.cpp directory_catalog.cpp floating_point.cpp decimal_bridge.cpp carbon_bridge.cpp platform.cpp native_drawing.cpp direct_commands.cpp automation.cpp guest_profiler.cpp list_search.cpp sound_bridge.cpp text_bridge.cpp process_bridge.cpp resource_bridge.cpp filesystem_bridge.cpp printing_bridge.cpp callbacks.cpp apple_events.cpp speech_bridge.cpp data_forks.cpp match_replay.cpp season_reference.cpp ${CM_GENERATED_SOURCES})
find_package(zstd 1.4 CONFIG REQUIRED)
add_library(cm_snapshot_stream STATIC snapshot_stream.cpp)
target_link_libraries(cm_snapshot_stream PRIVATE zstd::libzstd_static)
target_compile_options(cm_snapshot_stream PRIVATE -Wall -Wextra -Werror -Wpedantic)
target_link_libraries(cm_aot PRIVATE cm_snapshot_stream)
target_sources(cm_aot PRIVATE vector_context.cpp)
target_sources(cm_aot PRIVATE compat/replay/original_routes.cpp)
target_sources(cm_aot PRIVATE database_seasons.cpp database_season_screen.cpp database_season_compatibility.cpp
    croatia_country.cpp croatia_second.cpp croatia_second_calendar.cpp croatia_super_cup.cpp
    croatia_first.cpp croatia_first_calendar.cpp croatia_first_split.cpp croatia_first_rollover.cpp
    competition_rules.cpp career_rules.cpp eng_fa_trophy_2000.cpp eng_conference_cup.cpp league_selection_layout.cpp)
target_sources(cm_aot PRIVATE competition_values.cpp competition_overrides.cpp competition_defaults.cpp competition_editor_document.cpp competition_editor_text.cpp competition_editor_screen.cpp)
target_sources(cm_aot PRIVATE club_squad_screen.cpp club_squad_binding.cpp)
target_sources(cm_aot PRIVATE adaptive_gui.cpp screen_layout.cpp search_filter_layout.cpp transfer_proposal_layout.cpp contract_negotiation_layout.cpp negotiation_dialog_layout.cpp news_inbox_layout.cpp)
target_sources(cm_aot PRIVATE club_information_layout.cpp next_match_layout.cpp)
target_sources(cm_aot PRIVATE league_standings_layout.cpp competition_fixtures_layout.cpp match_report_layout.cpp)
target_sources(cm_aot PRIVATE daily_fixtures_layout.cpp latest_scores_layout.cpp)
target_sources(cm_aot PRIVATE nations_and_clubs_layout.cpp training_layout.cpp training_dialog_layout.cpp staff_profile_layout.cpp)
target_sources(cm_aot PRIVATE startup_layout.cpp setup_layout.cpp start_screen.cpp)
target_sources(cm_aot PRIVATE load_browser_layout.cpp)
target_sources(cm_aot PRIVATE transfer_status_layout.cpp message_screen_layout.cpp board_confidence_layout.cpp manager_statistics_layout.cpp world_rankings_layout.cpp uefa_coefficients_layout.cpp hall_of_fame_layout.cpp manager_status_layout.cpp job_information_layout.cpp holiday_layout.cpp ui_kit_screen.cpp bid_rejection_layout.cpp friendly_layout.cpp info_pages_layout.cpp text_entry_layout.cpp disciplinary_layout.cpp head_to_head_layout.cpp paged_table_layout.cpp tabbed_page_layout.cpp centered_dialog_layout.cpp squad_numbers_layout.cpp)
target_sources(cm_aot PRIVATE proposal_players_layout.cpp)
target_link_libraries(cm_aot PRIVATE cm_form_layout "-framework Accelerate")
target_sources(cm_aot PRIVATE new_screens.cpp settings_toggle.cpp save_catalog.cpp save_browser.cpp)
target_sources(cm_aot PRIVATE quick_save_transaction.cpp)
target_sources(cm_aot PRIVATE match_speed.cpp)
target_sources(cm_aot PRIVATE match_debugging.cpp national_callup.cpp debug_underdogs.cpp debug_match_results.cpp debug_club_results_storage.cpp
    debug_club_picker.cpp debug_club_picker_layout.cpp debug_move_player.cpp)
target_sources(cm_aot PRIVATE debug_localization.cpp debug_options_layout.cpp)
target_sources(cm_aot PRIVATE guest_context_transfer.cpp)
target_sources(cm_aot PRIVATE exception_runtime_adapter.cpp exception_runtime_context.cpp exception_runtime_frames.cpp exception_runtime_cleanup.cpp exception_runtime_matching.cpp exception_runtime_search.cpp exception_runtime_capture.cpp exception_runtime_handlers.cpp exception_runtime_unexpected.cpp)
target_sources(cm_aot PRIVATE compiler_arithmetic_adapter.cpp compiler_arithmetic_integer.cpp compiler_arithmetic_conversion.cpp)
target_sources(cm_aot PRIVATE register_context.cpp register_context_adapter.cpp)
target_sources(cm_aot PRIVATE stdlib_core.cpp stdlib_core_adapter.cpp)
target_sources(cm_aot PRIVATE time_runtime.cpp time_runtime_adapter.cpp)
target_sources(cm_aot PRIVATE import_descriptor.cpp import_descriptor_adapter.cpp comparator_glue.cpp)
target_sources(cm_aot PRIVATE native_service.cpp native_service_adapter.cpp)
target_sources(cm_aot PRIVATE engine_initialization.cpp engine_initialization_adapter.cpp runtime_diagnostics.cpp)
target_sources(cm_aot PRIVATE utility_object.cpp utility_object_adapter.cpp)
target_sources(cm_aot PRIVATE tree_mutation.cpp tree_mutation_adapter.cpp)
target_sources(cm_aot PRIVATE aggregate_object.cpp aggregate_object_adapter.cpp)
target_sources(cm_aot PRIVATE record_group.cpp record_group_adapter.cpp)
target_sources(cm_aot PRIVATE record_query.cpp record_query_adapter.cpp)
target_sources(cm_aot PRIVATE record_history.cpp record_history_adapter.cpp)
target_sources(cm_aot PRIVATE contract_queries.cpp contract_query_adapter.cpp contract_storage.cpp
    contract_storage_adapter.cpp)
target_sources(cm_aot PRIVATE contract_terms.cpp contract_terms_sampling.cpp contract_terms_presentation.cpp
    contract_terms_expiry.cpp contract_terms_adapter.cpp)
set(CM_STAFF_CONTRACTS_SOURCES staff_contracts_expiry.cpp staff_contracts_terms.cpp staff_contracts_dates.cpp
    staff_contracts_value.cpp staff_contracts_labels.cpp staff_contracts_window.cpp
    staff_contracts_sampling.cpp staff_contracts_display.cpp staff_contracts_clause.cpp
    staff_contracts_release.cpp staff_contracts_review_state.cpp staff_contracts_prepare.cpp
    staff_contracts_expiry_text.cpp staff_contracts_quote.cpp staff_contracts_wage_quotes.cpp staff_contracts_renewal.cpp
    staff_contracts_initialize.cpp staff_contracts_proposal.cpp
    staff_contracts_terms_valuation.cpp
    staff_contracts_review_refresh.cpp staff_contracts_review_status.cpp staff_contracts_review_trigger.cpp
    staff_contracts_review_consequences.cpp
    staff_contracts_adapter.cpp)
target_sources(cm_aot PRIVATE ${CM_STAFF_CONTRACTS_SOURCES})
target_sources(cm_aot PRIVATE simulated_stats.cpp)
target_sources(cm_aot PRIVATE match_day_driver.cpp match_play.cpp play_stretch.cpp)
target_sources(cm_aot PRIVATE restart_game.cpp parallel_matches.cpp rule_fixes.cpp new_game_defaults.cpp shortlist_manager_candidates_parallel.cpp)
target_sources(cm_aot PRIVATE holiday_return.cpp holiday_digest.cpp holiday_article.cpp
    holiday_digest_store.cpp holiday_match_report.cpp holiday_status.cpp holiday_transfers.cpp)
target_sources(cm_aot PRIVATE por_second.cpp)
target_sources(cm_aot PRIVATE ger_first.cpp)
target_sources(cm_aot PRIVATE african_nations.cpp)
target_sources(cm_aot PRIVATE bra_nat_second.cpp rb_greece.cpp hall_of_fame.cpp national_teams.cpp)
target_sources(cm_aot PRIVATE contract_review.cpp contract_review_scoring.cpp contract_review_consequences.cpp
    contract_review_presentation.cpp contract_review_adapter.cpp)
target_sources(cm_aot PRIVATE transfer_offer_membership.cpp transfer_offer_policy.cpp transfer_offer_collections.cpp
    transfer_offer_selection.cpp transfer_offer_adapter.cpp)
target_sources(cm_aot PRIVATE transfer_record_lifecycle.cpp transfer_record_initialization.cpp
    transfer_record_persistence.cpp transfer_record_value.cpp transfer_record_adapter.cpp
    transfer_valuation_sampling.cpp transfer_valuation_amounts.cpp transfer_valuation_comparison.cpp
    transfer_valuation_exchange.cpp transfer_valuation_rebalance.cpp transfer_valuation_adapter.cpp)
target_sources(cm_aot PRIVATE transfer_synthesis.cpp transfer_synthesis_preparation.cpp
    transfer_synthesis_base.cpp transfer_synthesis_terms.cpp transfer_synthesis_distribution.cpp
    transfer_synthesis_refinement.cpp transfer_synthesis_finalization.cpp transfer_synthesis_adapter.cpp)
target_sources(cm_aot PRIVATE club_shortlist_storage_lifecycle.cpp club_shortlist_storage_reset.cpp
    club_shortlist_storage_sampling.cpp club_shortlist_storage_load.cpp
    club_shortlist_storage_save.cpp club_shortlist_storage_adapter.cpp)
target_sources(cm_aot PRIVATE shortlist_category_membership.cpp shortlist_category_queries.cpp shortlist_category_adapter.cpp)
target_sources(cm_aot PRIVATE shortlist_links_queries.cpp shortlist_links_storage.cpp
    shortlist_links_transition.cpp shortlist_links_markers.cpp shortlist_links_adapter.cpp)
# The tactics system in C++ (tactics_routines.inc): every formation*.cpp and tactics_*.cpp.
file(GLOB CM_TACTICS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/formation*.cpp"
     "${CMAKE_CURRENT_SOURCE_DIR}/tactics_*.cpp")
target_sources(cm_aot PRIVATE routine_check.cpp ${CM_TACTICS_SOURCES})
# The original's MAIN.CPP in C++ (main_program_routines.inc): every main_program*.cpp.
file(GLOB CM_MAIN_PROGRAM_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/main_program*.cpp")
list(FILTER CM_MAIN_PROGRAM_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_MAIN_PROGRAM_SOURCES})
file(GLOB CM_CLUB_HISTORY_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/club_history*.cpp")
list(FILTER CM_CLUB_HISTORY_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_CLUB_HISTORY_SOURCES})
file(GLOB CM_SCREEN_MANAGER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/screen_manager*.cpp")
list(FILTER CM_SCREEN_MANAGER_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_SCREEN_MANAGER_SOURCES})
file(GLOB CM_POL_CUP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/pol_cup*.cpp")
list(FILTER CM_POL_CUP_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_POL_CUP_SOURCES})
add_executable(cm-pol-cup-checks pol_cup_checks.cpp)
target_link_libraries(cm-pol-cup-checks PRIVATE cm_aot)
target_compile_options(cm-pol-cup-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
option(CM_POL_CUP_COVERAGE "Instrument POL_CUP.CPP rewrite for coverage" OFF)
if(CM_POL_CUP_COVERAGE)
    # Compile the same owned sources into the checker; the static library's
    # definitions are not extracted when these symbols are already supplied.
    # Coverage never adds a runtime dependency to the app or world replay.
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pol-cup-coverage")
    set(CM_POL_CUP_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/pol-cup-coverage/check-%p.profraw")
    target_sources(cm-pol-cup-checks PRIVATE ${CM_POL_CUP_SOURCES})
    target_compile_options(cm-pol-cup-checks PRIVATE "-fprofile-instr-generate=${CM_POL_CUP_PROFILE}" -fcoverage-mapping)
    target_compile_definitions(cm-pol-cup-checks PRIVATE CM_POL_CUP_COVERAGE=1)
    target_link_options(cm-pol-cup-checks PRIVATE "-fprofile-instr-generate=${CM_POL_CUP_PROFILE}")
endif()
file(GLOB CM_CONTRACT_MANAGER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager*.cpp")
list(FILTER CM_CONTRACT_MANAGER_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_CONTRACT_MANAGER_SOURCES})
# The original's PLAYER_STATS.CPP in C++ (player_stats_routines.inc): every player_stats*.cpp.
file(GLOB CM_PLAYER_STATS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/player_stats*.cpp")
list(FILTER CM_PLAYER_STATS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_PLAYER_STATS_SOURCES})
# The original's SHORTLIST_MANAGER.CPP in C++ (shortlist_manager_routines.inc): every shortlist_manager*.cpp.
file(GLOB CM_SHORTLIST_MANAGER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shortlist_manager*.cpp")
list(FILTER CM_SHORTLIST_MANAGER_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_SHORTLIST_MANAGER_SOURCES})
# Source-based coverage of the SHORTLIST_MANAGER.CPP C++ alone, to find the
# original's paths no check reaches (LLVM_PROFILE_FILE names the output;
# checker children flush theirs, routine_check.cpp). Off in normal builds.
option(CM_SHORTLIST_COVERAGE "Instrument shortlist_manager*.cpp for coverage" OFF)
if(CM_SHORTLIST_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/shortlist-coverage")
    set(CM_SHORTLIST_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/shortlist-coverage/check-%p.profraw")
    set_source_files_properties(${CM_SHORTLIST_MANAGER_SOURCES} PROPERTIES COMPILE_OPTIONS "-fprofile-instr-generate=${CM_SHORTLIST_PROFILE};-fcoverage-mapping")
    set_source_files_properties(routine_check.cpp PROPERTIES COMPILE_DEFINITIONS CM_SHORTLIST_COVERAGE=1)
    target_link_options(cm_aot INTERFACE "-fprofile-instr-generate=${CM_SHORTLIST_PROFILE}")
endif()
target_sources(cm_aot PRIVATE club_control.cpp stack_audit.cpp match_sharing.cpp club_sharing.cpp guest_worker.cpp guest_worker_pool.cpp guest_scratch.cpp shortlist_recruitment_notify.cpp shortlist_recruitment_register.cpp
    shortlist_recruitment_requested.cpp shortlist_recruitment_adapter.cpp)
target_sources(cm_aot PRIVATE shortlist_assessment.cpp shortlist_assessment_contribution.cpp
    shortlist_assessment_interest_context.cpp shortlist_assessment_interest_preferences.cpp
    shortlist_assessment_interest_score.cpp shortlist_assessment_adapter.cpp)
target_sources(cm_aot PRIVATE shortlist_quotation.cpp shortlist_quotation_context.cpp shortlist_quotation_adapter.cpp)
target_sources(cm_aot PRIVATE shortlist_policy_offer.cpp shortlist_policy_country.cpp
    shortlist_policy_row.cpp shortlist_policy_adapter.cpp)
target_sources(cm_aot PRIVATE profile_qualification_masks.cpp profile_qualification_classify.cpp
    profile_qualification_category.cpp profile_qualification_adapter.cpp)
target_sources(cm_aot PRIVATE contract_draft_initialize.cpp contract_draft_new.cpp
    contract_draft_primary.cpp contract_draft_adapter.cpp)
target_sources(cm_aot PRIVATE contract_display.cpp contract_display_adapter.cpp
    money_value.cpp money_value_quantum.cpp money_value_presets.cpp money_value_adapter.cpp
    money_text.cpp money_text_digits.cpp money_text_grouped.cpp money_text_compact.cpp money_text_adapter.cpp)
target_sources(cm_aot PRIVATE money_configuration.cpp money_configuration_profiles.cpp money_configuration_adapter.cpp
    preferences_lifecycle.cpp preferences_options.cpp preferences_setters.cpp preferences_apply.cpp preferences_adapter.cpp)
target_sources(cm_aot PRIVATE range_sampling_match.cpp range_sampling_general.cpp range_sampling_adapter.cpp)
target_sources(cm_aot PRIVATE match_target_policy.cpp match_target_queries.cpp match_target_nearest.cpp match_target_adapter.cpp)
target_sources(cm_aot PRIVATE match_selection_attributes.cpp match_selection_role.cpp match_selection_profile.cpp match_selection_targets.cpp match_selection_adapter.cpp)
target_sources(cm_aot PRIVATE match_selection_support_context.cpp match_selection_support_mode.cpp match_selection_support_score.cpp match_selection_support_adapter.cpp)
target_sources(cm_aot PRIVATE actor_encounter_team_scaling.cpp actor_encounter_actor_scaling.cpp actor_encounter_response.cpp actor_encounter_peer.cpp actor_encounter_adapter.cpp)
target_sources(cm_aot PRIVATE actor_flags.cpp actor_flags_adapter.cpp)
target_sources(cm_aot PRIVATE actor_effects.cpp actor_effects_adapter.cpp)
target_sources(cm_aot PRIVATE target_acceptance_facing.cpp target_acceptance_eligibility.cpp target_acceptance_route.cpp target_acceptance_cell.cpp target_acceptance_adapter.cpp)
target_sources(cm_aot PRIVATE actor_action_routing.cpp actor_action_primary.cpp actor_action_destination.cpp actor_action_turn.cpp actor_action_secondary.cpp actor_action_adapter.cpp)
target_sources(cm_aot PRIVATE actor_policy_context.cpp actor_policy_column.cpp actor_policy_phase.cpp actor_policy_bias.cpp actor_policy_opponent.cpp actor_policy_adapter.cpp)
target_sources(cm_aot PRIVATE match_engine.cpp match_engine_adapter.cpp match_debugger_session.cpp match_debugger_goal.cpp match_debugger_cards.cpp match_phase_timing.cpp)
target_sources(cm_aot PRIVATE match_actor.cpp match_actor_adapter.cpp)
target_sources(cm_aot PRIVATE actor_construction.cpp actor_construction_prepare.cpp actor_construction_adapter.cpp)
target_sources(cm_aot PRIVATE spatial_role.cpp spatial_role_adapter.cpp)
target_sources(cm_aot PRIVATE marking_pressure.cpp marking_pressure_adapter.cpp)
target_sources(cm_aot PRIVATE player_decision.cpp player_decision_adapter.cpp)
target_sources(cm_aot PRIVATE match_debugger_checkpoint.cpp)
target_sources(cm_aot PRIVATE actor_motion.cpp actor_motion_adapter.cpp)
target_sources(cm_aot PRIVATE
    team_line.cpp
    team_line_adapter.cpp
    movement_choice.cpp
    movement_choice_adapter.cpp
    actor_order.cpp
    actor_order_adapter.cpp
    pitch_distance.cpp
    pitch_distance_adapter.cpp
    team_spatial.cpp
    team_spatial_adapter.cpp
    match_random.cpp
    match_random_adapter.cpp
    actor_attributes.cpp
    actor_condition.cpp
    actor_condition_restore.cpp
    actor_condition_records.cpp
    actor_condition_refresh.cpp
    actor_condition_lifecycle.cpp
    actor_condition_sampling.cpp
    actor_condition_queue.cpp
    actor_condition_match.cpp
    actor_injury_selection.cpp
    actor_attributes_adapter.cpp
    injury_record.cpp
    injury_record_notice.cpp
    injury_record_propagation.cpp
    injury_record_adapter.cpp
    injury_progression.cpp
    injury_progression_dates.cpp
    injury_progression_notice.cpp
    injury_progression_adapter.cpp
    injury_club_events.cpp
    injury_club_events_dates.cpp
    injury_club_events_adapter.cpp
    injury_readouts.cpp
    injury_readouts_labels.cpp
    injury_readouts_forms.cpp
    injury_readouts_adapter.cpp
    injury_reporting.cpp
    injury_reporting_notice.cpp
    injury_reporting_context.cpp
    injury_reporting_adapter.cpp
    injury_bootstrap.cpp
    injury_bootstrap_status.cpp
    injury_bootstrap_population.cpp
    injury_bootstrap_adapter.cpp
    injury_persistence_load.cpp
    injury_persistence_save.cpp
    injury_persistence_adapter.cpp
    injury_daily.cpp
    injury_daily_selection.cpp
    injury_daily_effects.cpp
    injury_daily_adapter.cpp
    awol_records_lifecycle.cpp
    awol_records_load.cpp
    awol_records_save.cpp
    awol_records_queries.cpp
    awol_records_notice.cpp
    awol_sampling.cpp
    awol_daily.cpp
    awol_daily_return.cpp
    awol_registration.cpp
    awol_training_notice.cpp
    awol_primary_message.cpp
    awol_training_message.cpp
    awol_fitness_message.cpp
    awol_absence_events.cpp
    awol_fitness_events.cpp
    awol_records_adapter.cpp
    match_discipline_adapter.cpp
    match_discipline_facades.cpp
    match_discipline_penalties.cpp
    match_discipline_referee.cpp
    ball_contact_adapter.cpp
    ball_contact_facades.cpp
    ball_contact_failure.cpp
    ball_contact_description.cpp
    ball_contact_description_assessment.cpp
    ball_contact_description_flow.cpp
    ball_contact_description_preparation.cpp
    ball_contact_description_reactions.cpp
    ball_contact_description_weight.cpp
    ball_action_adapter.cpp
    ball_action_coordinator.cpp
    ball_action_preparation.cpp
    ball_action_orientation.cpp
    ball_action_facing.cpp
    ball_action_area.cpp
    ball_action_elevated.cpp
    ball_action_low.cpp
    ball_action_sampling.cpp
    ball_action_selected.cpp
    ball_action_contact.cpp
    ball_action_contact_resolution.cpp
    ball_action_contact_outcome.cpp
    ball_action_execution.cpp
    ball_action_execution_message.cpp
    ball_action_receiver.cpp
    ball_action_receiver_outcome.cpp
    ball_action_result.cpp
    ball_action_result_message.cpp
    ball_action_result_resolution.cpp
    ball_action_result_outcome.cpp
    ball_action_unopposed.cpp
    ball_action_success.cpp
    ball_action_failed_messages.cpp
    ball_action_receiver_selection.cpp
    ball_action_receiver_effects.cpp
    player_movement_adapter.cpp
    player_movement_coordinator.cpp
    player_movement.cpp
    player_movement_carrier.cpp
    player_movement_environment.cpp
    player_movement_interaction.cpp
    player_movement_contact.cpp
    player_movement_contact_action.cpp
    player_movement_contact_followup.cpp
    player_movement_restart.cpp
    player_movement_possession.cpp
    player_movement_play_preparation.cpp
    player_movement_play_bias.cpp
    player_movement_kind17_contact.cpp
    player_movement_kind17_clear.cpp
    player_movement_kind18.cpp
    player_movement_repeated_contact.cpp
    player_movement_transfer.cpp
    player_movement_distance.cpp
    player_movement_statistics.cpp
    player_movement_ratings.cpp)
add_library(cm_match_debugger_database STATIC match_debugger_database.cpp)
target_include_directories(cm_match_debugger_database PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(cm_match_debugger_database PUBLIC "-framework CoreFoundation")
target_compile_options(cm_match_debugger_database PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_library(cm_match_debugger_bootstrap STATIC match_debugger_bootstrap.cpp)
target_link_libraries(cm_match_debugger_bootstrap PUBLIC cm_aot cm_match_debugger_database)
target_compile_options(cm_match_debugger_bootstrap PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_library(cm_match_debugger_factory STATIC match_debugger_factory.cpp)
target_link_libraries(cm_match_debugger_factory PUBLIC cm_match_debugger_bootstrap)
target_compile_options(cm_match_debugger_factory PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
target_link_libraries(cm_aot PUBLIC cm_ui cm_audio z "-framework CoreFoundation" "-framework CoreServices" "-framework ApplicationServices")
include(profiling.cmake)
target_include_directories(cm_aot PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm_aot PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_library(cm_probe_host STATIC aot_probe.cpp)
target_link_libraries(cm_probe_host PUBLIC cm_aot)
target_compile_options(cm_probe_host PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-aot-probe probe_main.cpp)
target_link_libraries(cm-aot-probe PRIVATE cm_probe_host)
add_executable(cm-season-reference-checks season_reference_checks.cpp)
add_executable(cm-rng-core-checks rng_core_checks.cpp)
# The controlled clock fixture writes its own compressed import transcript.
target_link_libraries(cm-rng-core-checks PRIVATE cm_aot z)
target_compile_options(cm-rng-core-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
target_link_libraries(cm-season-reference-checks PRIVATE cm_aot)
target_compile_options(cm-season-reference-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-season-reference season_reference_main.cpp)
target_link_libraries(cm-season-reference PRIVATE cm_aot)
target_compile_options(cm-season-reference PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-shortlist-links-insert-checks shortlist_links_insert_checks.cpp)
target_link_libraries(cm-shortlist-links-insert-checks PRIVATE cm_aot)
target_compile_options(cm-shortlist-links-insert-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-routine-child-checks routine_child_checks.cpp)
target_link_libraries(cm-routine-child-checks PRIVATE cm_aot)
target_compile_options(cm-routine-child-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME routine_child_exits COMMAND cm-routine-child-checks)
add_executable(cm-world-replay world_replay_main.cpp)
target_link_libraries(cm-world-replay PRIVATE cm_aot)
target_compile_options(cm-world-replay PRIVATE -Wall -Wextra -Werror -Wpedantic)
# Keep inactive phase scopes out of the playable app and timing reference.
# The five routine owners and recorder replace their archive members only in this
# diagnostic executable, retaining normal guest routing and arithmetic flags.
add_executable(cm-world-replay-phases world_replay_main.cpp match_eng_advance_loop.cpp
    match_eng_shots_tendencies.cpp match_pl_context_action.cpp match_pl_secondary.cpp
    match_eng_setup_run.cpp match_phase_timing.cpp)
target_link_libraries(cm-world-replay-phases PRIVATE cm_aot)
target_compile_definitions(cm-world-replay-phases PRIVATE CM_MATCH_PHASE_TIMING=1)
target_compile_options(cm-world-replay-phases PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
# A checker's run split into shards that ctest runs in parallel (native/check_shards.hpp; decided 2026-12-11).
# Adds NAME_setup, NAME_shard0..N-1 (TARGET ARGS... --shard i/N) and NAME itself, which runs after them all: with
# REACHED it checks that the shards' --reached files cover every entry in production (TARGET --require-reached),
# without it it only stands for the set. ENVIRONMENT goes to every shard. Selecting NAME (ctest -R '^NAME$') runs the whole set.
# 12 shards keep the pieces small; how many run at once is set by memory, not cores (tools/dev.sh test's budget: 12 at
# once ran the 24 GB machine out of memory). Without the budget (plain ctest -j) nothing limits them.
set(CM_CHECK_SHARDS 12 CACHE STRING "Shards of a sharded checker run")
function(cm_add_sharded_test)
    cmake_parse_arguments(PARSE_ARGV 0 arg "REACHED" "NAME;TARGET;SHARDS" "ARGS;ENVIRONMENT")
    if(NOT DEFINED arg_SHARDS)
        set(arg_SHARDS ${CM_CHECK_SHARDS})
    endif()
    if(NOT arg_SHARDS MATCHES "^[1-9][0-9]*$")
        message(FATAL_ERROR "Invalid shard count for ${arg_NAME}")
    endif()
    set(records)
    math(EXPR last "${arg_SHARDS} - 1")
    set(reached "${CMAKE_CURRENT_BINARY_DIR}/shards/${arg_NAME}")
    add_test(NAME ${arg_NAME}_setup COMMAND ${CMAKE_COMMAND} -E rm -rf "${reached}")
    set_tests_properties(${arg_NAME}_setup PROPERTIES FIXTURES_SETUP ${arg_NAME}_start)
    foreach(shard RANGE ${last})
        set(record)
        if(arg_REACHED)
            set(record --reached "${reached}/${shard}.reached")
            list(APPEND records "${reached}/${shard}.reached")
        endif()
        add_test(NAME ${arg_NAME}_shard${shard} COMMAND ${arg_TARGET} ${arg_ARGS} --shard ${shard}/${arg_SHARDS} ${record})
        set_tests_properties(${arg_NAME}_shard${shard} PROPERTIES
            FIXTURES_REQUIRED ${arg_NAME}_start FIXTURES_SETUP ${arg_NAME}_shards)
        # Each shard holds about as much as one checker process (~1.5 GB): tools/dev.sh test gives ctest a memory budget
        # in half-gigabyte slots, so only so many shards run at once whatever -j says.
        set_tests_properties(${arg_NAME}_shard${shard} PROPERTIES RESOURCE_GROUPS "memory:3")
        if(arg_ENVIRONMENT)
            set_tests_properties(${arg_NAME}_shard${shard} PROPERTIES ENVIRONMENT "${arg_ENVIRONMENT}")
        endif()
    endforeach()
    if(arg_REACHED)
        add_test(NAME ${arg_NAME} COMMAND ${arg_TARGET} --require-reached "${reached}")
        # The union may cover all entries even when a shard failed to write its file.
        set_tests_properties(${arg_NAME} PROPERTIES REQUIRED_FILES "${records}")
    else()
        add_test(NAME ${arg_NAME} COMMAND ${CMAKE_COMMAND} -E true)
    endif()
    set_tests_properties(${arg_NAME} PROPERTIES FIXTURES_REQUIRED ${arg_NAME}_shards)
endfunction()
get_filename_component(CM_DEFAULT_BENCHMARK_DIR "${CMAKE_SOURCE_DIR}/../.local/benchmarks" ABSOLUTE)
set(CM_BENCHMARK_DIR "${CM_DEFAULT_BENCHMARK_DIR}" CACHE PATH "Captured world operations and match intervals")
# Each captured world operation must reach its recorded end state. These are
# the reference checks for world-processing rewrites and speed work.
foreach(capture interest-pass/0 interest-pass/1 interest-pass/2 interest-pass/3 daily-transition
        attribute-world database daily-sort)
    string(REPLACE "/" "_" name "${capture}")
    string(REPLACE "-" "_" name "${name}")
    add_test(NAME world_replay_${name} COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/${capture}")
endforeach()
# The C++ club control (0x1014c2e0) answers as the original for every club of
# the 26-country career; asked about the neighbouring club it must disagree.
add_test(NAME club_control_equivalence
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/interest-pass/0" --check-club-control)
add_test(NAME club_control_detects_difference
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/interest-pass/0" --check-club-control-shifted)
set_tests_properties(club_control_detects_difference PROPERTIES
                     PASS_REGULAR_EXPRESSION "club control: [0-9]+ compared, [1-9][0-9]* controlled, [0-9]+ left to the original, [1-9][0-9]* mismatches")
# The C++ tactics routines (tactics_routines.inc) against their generated
# originals at their calls in the 26-country career's 21-22 Dec day (forked
# differential runs, routine_check.hpp); one spoiled result must be found.
add_test(NAME tactics_routines_day
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/season-day" 1 --timing --check-routines 100 1000)
add_test(NAME tactics_routines_detect_difference
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/season-day" 1 --timing --check-routines-corrupted 100 1000)
set_tests_properties(tactics_routines_detect_difference PROPERTIES PASS_REGULAR_EXPRESSION "differs from the original")
# Session captures of the tactics screens and of a career load and save
# (automation "capture start/stop"): each must reach its recorded end state,
# and the C++ tactics routines must match their originals at their calls.
foreach(session tactics-views tactics-players tactics-presets tactics-instructions tactics-files game-load game-save game-save2)
    string(REPLACE "-" "_" name "${session}")
    add_test(NAME ui_replay_${name} COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}")
endforeach()
# The C++ MAIN.CPP routines (main_program_routines.inc) against their
# generated originals: every branch from fixture states (the Toolbox calls
# stand-ins; paths no session reaches included), and a launch capture from
# the program's first instruction to its exit, main() checked whole.
add_executable(cm-main-program-checks main_program_checks.cpp)
target_link_libraries(cm-main-program-checks PRIVATE cm_aot)
target_compile_options(cm-main-program-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
# The registers the C++ leaves different (r0, r11, r12, CTR, the carry, and
# r3 after a routine that returns nothing) are never read around MAIN.CPP.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(CM_CRO_CUP_RULES "${CMAKE_CURRENT_SOURCE_DIR}/../rules/competitions/croatian-cup.json")
set(CM_CRO_CUP_COMPILER "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_croatian_cup.py")
set(CM_CRO_CUP_PROFILES "${CMAKE_CURRENT_BINARY_DIR}/croatia_cup_profiles.inc")
add_custom_command(OUTPUT "${CM_CRO_CUP_PROFILES}"
    COMMAND "${Python3_EXECUTABLE}" "${CM_CRO_CUP_COMPILER}" "${CM_CRO_CUP_RULES}" "${CM_CRO_CUP_PROFILES}"
    DEPENDS "${CM_CRO_CUP_COMPILER}" "${CM_CRO_CUP_RULES}" VERBATIM)
set(CM_ROUTE_TOOL "${CMAKE_CURRENT_SOURCE_DIR}/../tools/production_routes.py")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${CM_ROUTE_TOOL}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/production_routes.toml"
    "${CM_GENERATED_DIR}/compilation.json")
execute_process(COMMAND "${Python3_EXECUTABLE}" "${CM_ROUTE_TOOL}" "${CM_GENERATED_DIR}"
    OUTPUT_VARIABLE CM_ROUTE_SOURCES OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
target_sources(cm_aot PRIVATE ${CM_ROUTE_SOURCES} "${CM_CRO_CUP_PROFILES}")
set_source_files_properties(croatia_cup_profile.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME croatian_cup_profile_authoring COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../tools/test_croatian_cup_profile.py")

add_test(NAME main_program_volatile_audit
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_main_program_audit.py")
add_test(NAME game_inventory_controls COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_game_inventory.py")
add_test(NAME ctest_inventory_controls COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_ctest_inventory.py")
add_test(NAME generator_workers COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_generator_workers.py")
set_tests_properties(generator_workers PROPERTIES TIMEOUT 120)
add_test(NAME jump_tables COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_jump_tables.py")
add_test(NAME generation_freshness COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_generation_freshness.py")
add_test(NAME native_source_discovery COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_native_sources.py")
add_executable(cm-original-route-checks ../Tests/replay/original_routes.cpp)
target_link_libraries(cm-original-route-checks PRIVATE cm_aot)
target_compile_options(cm-original-route-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME replay_original_routes COMMAND cm-original-route-checks)
add_test(NAME replay_sweep COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_replay_sweep.py")
if(EXISTS "${CM_BENCHMARK_DIR}/world/save-load/capture.txt")
    add_test(NAME replay_filtered_triggers COMMAND cm-world-replay
             "${CM_BENCHMARK_DIR}/world/save-load" 1 --relax --check-routines 3 0
             --only 0x102a54b0,0x10718440 --state-digest
             --synthetic "${CMAKE_SOURCE_DIR}/../Tests/replay/menu_triggers.txt")
endif()
add_executable(cm-import-register-checks ../Tests/replay/import_registers.cpp)
target_include_directories(cm-import-register-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-import-register-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME replay_import_registers COMMAND cm-import-register-checks)
add_executable(cm-transcript-stream-checks ../Tests/replay/transcript_stream.cpp)
target_include_directories(cm-transcript-stream-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-transcript-stream-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
target_link_libraries(cm-transcript-stream-checks PRIVATE z)
add_test(NAME replay_transcript_stream COMMAND cm-transcript-stream-checks)
add_test(NAME paired_replay_controls COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_paired_replay.py")
add_test(NAME whole_game_controls COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_whole_game_equivalence.py")
# The whole game against the original over ref-week's week, replayed with relaxed inputs: every
# CM_*_ORIGINAL switch on must give the all-C++ end state and import inputs (tools/whole_game_equivalence.py).
if(EXISTS "${CM_BENCHMARK_DIR}/world/ref-week/capture.txt")
    add_test(NAME repeated_relaxed_replay
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_repeated_replay.py"
                     "$<TARGET_FILE:cm-world-replay>" "${CM_BENCHMARK_DIR}/world/ref-week")
    add_test(NAME whole_game_equivalence
             COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/whole_game_equivalence.py" check
                     "${CM_BENCHMARK_DIR}/world/ref-week" --binary $<TARGET_FILE:cm-world-replay>)
endif()
# With the installed original (read only): MBAR 1, the only menu bar, holds
# menus 1-3, so debug_menu (menu 4) is unreachable.
set_tests_properties(main_program_volatile_audit PROPERTIES ENVIRONMENT "CM_MAIN_PROGRAM_GAME=${CM_MATCH_DEBUGGER_GAME_DIR}")
add_test(NAME club_history_audit
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_club_history_audit.py")
# Likewise around PLAYER_STATS.CPP (player_stats_routines.inc), its
# comparators' returns into qsort and bsearch included.
add_test(NAME player_stats_volatile_audit
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_player_stats_audit.py")
# Likewise around SHORTLIST_MANAGER.CPP (shortlist_manager_routines.inc), its
# callbacks' returns into qsort, bsearch and the array constructor included.
add_test(NAME shortlist_manager_volatile_audit
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_shortlist_manager_audit.py")
add_test(NAME main_program_fixtures
         COMMAND cm-main-program-checks "${CM_BENCHMARK_DIR}/ui/game-load/initial.snapshot")
add_test(NAME main_program_canvas_equivalence
         COMMAND cm-main-program-checks "${CM_BENCHMARK_DIR}/ui/game-load/initial.snapshot" bounds_event)
# launch-quit: start-up, the start screen, Sair Jogo, Sim (which leaves through
# fatal_exit's longjmp into run()), ExitToShell. launch-menus: navigation and
# menu keys, command-S, the wheel, the Apple menu (credits), File > Save (the
# file dialog), then the application menu's Quit (a quit Apple event).
# launch-dialog: Edit > Preferences twice (DLOG 128 through the host's Dialog
# Manager; OK and Cancel). launch-sav, launch-cfg, launch-rgn: the game
# launched by opening a document (an 'odoc' event): a save it loads, a .cfg
# that becomes quick_start.cfg's AUTO_SETUP line, a .rgn whose path runs as
# the setup script before the program stops. launch-click: an automation drag
# on the start screen, which arrives as a click does (the window's Carbon
# click handler, then the event queue). launch-events: the game window made
# key (an activate event) and the Finder's Print of a save ('pdoc').
# launch-speech: with CM_AOT_SPEECH=silent, a career loaded, Cmd-S (speech
# on), news items spoken, quit (the channel disposed). launch-restart: Game
# Options > Restart, Yes (the empty Restart hook, 0x1076f880), then quit.
foreach(session launch-quit launch-menus launch-dialog launch-sav launch-cfg launch-rgn launch-click launch-events launch-speech launch-restart)
    string(REPLACE "-" "_" name "${session}")
    add_test(NAME ui_replay_${name} COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}")
    add_test(NAME main_program_${name}
             COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}" 1 --check-routines 400 200)
endforeach()
add_test(NAME main_program_detect_difference
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/launch-quit" 1 --check-routines-corrupted 400 200 --only 0x1076fe80)
set_tests_properties(main_program_detect_difference PROPERTIES PASS_REGULAR_EXPRESSION "differs from the original")
# The C++ PLAYER_STATS.CPP routines (player_stats_routines.inc) against their
# generated originals. ps-profile, ps-profile2: a player's profile and
# Historial screens (the value texts, the career table); ps-newgame: a new
# game (Scotland), the constructor's real-world history import and the
# relations it seeds. The 26-country day covers the match-day updates and the
# engine's queries (tactics_routines_day checks every family).
# ps-newgame runs ~1G comparator calls: its check takes the first 20 calls of
# each routine (the constructor's one call included, so the whole import).
foreach(session ps-profile ps-profile2 ps-newgame)
    string(REPLACE "-" "_" name "${session}")
    add_test(NAME ui_replay_${name} COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}")
    if(session STREQUAL "ps-newgame")
        set(sampling 20 1000000)
    else()
        set(sampling 400 2000)
    endif()
    add_test(NAME player_stats_${name}
             COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}" 1 --check-routines ${sampling})
endforeach()
add_test(NAME player_stats_detect_difference
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/ps-profile" 1 --check-routines-corrupted 400 200 --only 0x10304190)
set_tests_properties(player_stats_detect_difference PROPERTIES PASS_REGULAR_EXPRESSION "differs from the original")
# CLUB_HISTORY: focused full-state comparisons on existing captures.
set(CM_CLUB_HISTORY_ONLY "0x1000cbc0,0x1000cf20,0x1000cfc0,0x1000d4f0,0x1000d680,0x1000d8a0,0x1000db20,0x1000dda0,0x1000e060,0x1000e2b0,0x1000e680")
foreach(session game-load game-save2)
    string(REPLACE "-" "_" name "${session}")
    add_test(NAME club_history_${name}
             COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}" 1 --check-routines 50 1000 --only "${CM_CLUB_HISTORY_ONLY}" --compare-f1)
endforeach()
add_test(NAME club_history_synthetic
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/season-day" 1 --check-routines 10 10000 --only 0x1000cfc0 --synthetic "${CMAKE_SOURCE_DIR}/club_history_synthetic.txt" --compare-f1)
add_test(NAME club_history_detect_difference
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/game-save2" 1 --check-routines-corrupted 1 1000 --only 0x1000e060)
set_tests_properties(club_history_detect_difference PROPERTIES PASS_REGULAR_EXPRESSION "differs from the original")
# CONTRACT_MANAGER: staged semantic rewrites, compared with generated bodies.
add_executable(cm-manager-routing-checks manager_routing_checks.cpp)
target_link_libraries(cm-manager-routing-checks PRIVATE cm_aot)
target_compile_options(cm-manager-routing-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME manager_internal_checker_routing COMMAND cm-manager-routing-checks)
set_tests_properties(manager_internal_checker_routing PROPERTIES
    ENVIRONMENT_MODIFICATION "CM_CONTRACT_MANAGER_ORIGINAL=unset:;CM_SHORTLIST_MANAGER_ORIGINAL=unset:")
add_test(NAME manager_internal_original_routing COMMAND cm-manager-routing-checks)
set_tests_properties(manager_internal_original_routing PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1;CM_SHORTLIST_MANAGER_ORIGINAL=1")
add_test(NAME contract_manager_audit
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_contract_manager_audit.py")
foreach(group records storage keyed pending)
    if(group STREQUAL "records")
        set(cases "${CMAKE_SOURCE_DIR}/contract_manager_synthetic.txt")
    else()
        set(cases "${CMAKE_SOURCE_DIR}/contract_manager_${group}_synthetic.txt")
    endif()
    add_test(NAME contract_manager_${group}_synthetic
             COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/season-day" 1 --check-routines 10 1000000 --only 0x10082f90 --synthetic "${cases}" --compare-f1)
    set_tests_properties(contract_manager_${group}_synthetic PROPERTIES ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1")
endforeach()
add_test(NAME contract_manager_detect_difference
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/season-day" 1 --check-routines-corrupted 1 1000000 --only 0x10082f90)
set_tests_properties(contract_manager_detect_difference PROPERTIES PASS_REGULAR_EXPRESSION "differs from the original")
add_test(NAME contract_manager_pending_owned
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/contract-offer" 1 --check-routines 10 1000000 --only 0x1007f720 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_pending_owned_synthetic.txt" --compare-f1)
set_tests_properties(contract_manager_pending_owned PROPERTIES ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1")
# Force the trigger through its original dispatch path: production owners
# are called in place and otherwise bypass synthetic dispatch triggers.
# Each synthetic target still runs its C++ body explicitly in the checker.
foreach(group sampling roles relations schedule deferred offers roster review_schedule notifications valuation review_policy interest pending_news discontent match_review)
    add_test(NAME contract_manager_${group}_synthetic
             COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/contract-offer" 1 --check-routines 1 1000000 --only 0x1007f720 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_${group}_synthetic.txt" --compare-f1)
    set_tests_properties(contract_manager_${group}_synthetic PROPERTIES ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1")
endforeach()
# The serializer uses the full recorded save flow, including its stream.
add_test(NAME contract_manager_load_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/game-load" 1 --check-routines 2 1000000 --only 0x10091bf0 --compare-f1)
add_test(NAME contract_manager_save_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/game-save2" 1 --check-routines 2 1000000 --only 0x10093030 --compare-f1)
# Additional private full-body fixtures remain local; the public cases also
# cover these entries when the private characterization inputs are absent.
foreach(fixture IN ITEMS match-review-owned match-review-edge discontent-owned discontent-decisions)
    set(cases "${CMAKE_SOURCE_DIR}/../.local/contract-manager/${fixture}-synthetic.txt")
    if(EXISTS "${cases}")
        string(REPLACE "-" "_" test_group "${fixture}")
        add_test(NAME contract_manager_${test_group}_real_cases
                 COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/contract-offer" 1
                         --check-routines 1 1000000 --only 0x1007f720 --synthetic "${cases}"
                         --strict-volatile --compare-f1)
        set_tests_properties(contract_manager_${test_group}_real_cases PROPERTIES
            ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
            FAIL_REGULAR_EXPRESSION "synthetic ok [(]"
            TIMEOUT 180)
    endif()
endforeach()
add_test(NAME contract_manager_save_synthetic
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/game-save2" 1 --check-routines 1 1000000 --only 0x10093030 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_save_synthetic.txt" --compare-f1)
set_tests_properties(contract_manager_save_synthetic PROPERTIES ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1")
add_test(NAME contract_manager_preparation_day_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/season-day" 1 --check-routines 2 1000000 --only 0x10080d30 --compare-f1)
set_tests_properties(contract_manager_preparation_day_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x10080d30: [0-9]+ calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_pending_review_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 100000 1 --only 0x10081bd0 --compare-f1)
set_tests_properties(contract_manager_pending_review_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x10081bd0: [0-9]+ calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_daily_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 100000 1 --only 0x10079050 --compare-f1)
set_tests_properties(contract_manager_daily_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x10079050: [0-9]+ calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_changes_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 100000 1 --only 0x10083180,0x10083e50,0x100845b0 --compare-f1)
set_tests_properties(contract_manager_changes_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine check: 3 routines, [1-9][0-9]* calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_offer_policy_contract_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/contract-offer" 1 --check-routines 100000 1 --only 0x10089ea0,0x1008a160 --compare-f1)
set_tests_properties(contract_manager_offer_policy_contract_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine check: 2 routines, [1-9][0-9]* calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_news_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 1 1000000 --only 0x1008c4c0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_synthetic.txt" --compare-f1)
set_tests_properties(contract_manager_news_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 59 listed, 59 made, 0 differ")
add_test(NAME contract_manager_news_followup_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 1 1000000 --only 0x1008c4c0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_followup_synthetic.txt" --compare-f1)
set_tests_properties(contract_manager_news_followup_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 274 listed, 274 made, 0 differ"
    TIMEOUT 180)
add_test(NAME contract_manager_news_status_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 1 1000000 --only 0x1008c4c0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_status_synthetic.txt" --compare-f1)
set_tests_properties(contract_manager_news_status_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 92 listed, 92 made, 0 differ"
    TIMEOUT 180)
add_test(NAME contract_manager_news_offer_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --timing --check-routines 1 1000000 --only 0x1008c4c0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_offer_synthetic.txt" --compare-f1)
set_tests_properties(contract_manager_news_offer_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 18 listed, 18 made, 0 differ"
    FAIL_REGULAR_EXPRESSION "synthetic ok [(]"
    TIMEOUT 180)
add_test(NAME contract_manager_news_offer_render_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 1 1000000 --only 0x1008c4c0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_offer_render_synthetic.txt" --strict-volatile --compare-f1)
set_tests_properties(contract_manager_news_offer_render_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 216 listed, 216 made, 0 differ"
    FAIL_REGULAR_EXPRESSION "synthetic ok [(]"
    TIMEOUT 180)
add_test(NAME contract_manager_news_unrest_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --timing --check-routines 1 1000000 --only 0x100cbde0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_unrest_synthetic.txt" --strict-volatile --compare-f1)
set_tests_properties(contract_manager_news_unrest_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 12 listed, 12 made, 0 differ"
    FAIL_REGULAR_EXPRESSION "synthetic ok [(]"
    TIMEOUT 180)
add_test(NAME contract_manager_news_unrest_render_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 1 1000000 --only 0x1008c4c0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_unrest_render_synthetic.txt" --strict-volatile --compare-f1)
set_tests_properties(contract_manager_news_unrest_render_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 128 listed, 128 made, 0 differ"
    FAIL_REGULAR_EXPRESSION "synthetic ok [(]"
    TIMEOUT 180)
add_test(NAME contract_manager_news_request_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --timing --check-routines 1 1000000 --only 0x1008c4c0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_request_synthetic.txt" --strict-volatile --compare-f1)
set_tests_properties(contract_manager_news_request_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 18 listed, 18 made, 0 differ"
    FAIL_REGULAR_EXPRESSION "synthetic ok [(]"
    TIMEOUT 180)
add_test(NAME contract_manager_news_request_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 100 1000 --only 0x1008e350 --strict-volatile --compare-f1)
set_tests_properties(contract_manager_news_request_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x1008e350: [1-9][0-9]* calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_news_request_render_real_callees
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 1 1000000 --only 0x1008c4c0 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_news_request_render_synthetic.txt" --strict-volatile --compare-f1)
set_tests_properties(contract_manager_news_request_render_real_callees PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 128 listed, 128 made, 0 differ"
    FAIL_REGULAR_EXPRESSION "synthetic ok [(]"
    TIMEOUT 180)
add_test(NAME contract_manager_pending_news_effects
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/contract-offer" 1 --check-routines 1 1000000 --only 0x1007f720 --synthetic "${CMAKE_SOURCE_DIR}/contract_manager_pending_news_effects_synthetic.txt" --strict-volatile --compare-f1)
set_tests_properties(contract_manager_pending_news_effects PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    PASS_REGULAR_EXPRESSION "synthetic calls: 8 listed, 8 made, 0 differ"
    FAIL_REGULAR_EXPRESSION "synthetic ok [(]"
    TIMEOUT 180)
add_test(NAME contract_manager_pending_news_expectation_detects_missing_effect
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/check_synthetic_memory_controls.py"
                 "$<TARGET_FILE:cm-world-replay>" "${CM_BENCHMARK_DIR}/ui/contract-offer"
                 "${CMAKE_SOURCE_DIR}/contract_manager_pending_news_bad_expectation_synthetic.txt")
set_tests_properties(contract_manager_pending_news_expectation_detects_missing_effect PROPERTIES
    ENVIRONMENT "CM_CONTRACT_MANAGER_ORIGINAL=1"
    TIMEOUT 180)
set_tests_properties(contract_manager_news_real_callees contract_manager_news_followup_real_callees contract_manager_news_status_real_callees PROPERTIES
    FAIL_REGULAR_EXPRESSION "synthetic ok [(]")
add_test(NAME contract_manager_news_status_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 100 1000 --only 0x10090310,0x10090560,0x10090a00,0x10090f20 --compare-f1)
set_tests_properties(contract_manager_news_status_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x10090f20: [1-9][0-9]* calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_news_offer_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 100 1000 --only 0x1008a350 --compare-f1)
set_tests_properties(contract_manager_news_offer_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x1008a350: [1-9][0-9]* calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_news_offer_render_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 100 1000 --only 0x1008ab40 --strict-volatile --compare-f1)
set_tests_properties(contract_manager_news_offer_render_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x1008ab40: [1-9][0-9]* calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_news_unrest_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 100 1000 --only 0x1008cd20 --strict-volatile --compare-f1)
set_tests_properties(contract_manager_news_unrest_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x1008cd20: [1-9][0-9]* calls, [1-9][0-9]* checked, 0 differ")
add_test(NAME contract_manager_base_value_tactics_capture
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue" 1 --check-routines 20 1000 --only 0x10084be0 --compare-f1)
set_tests_properties(contract_manager_base_value_tactics_capture PROPERTIES
    PASS_REGULAR_EXPRESSION "routine 0x10084be0: [1-9][0-9]* calls, [1-9][0-9]* checked, 0 differ")
# The C++ SHORTLIST_MANAGER.CPP routines (shortlist_manager_routines.inc)
# against their generated originals, where only this module needs the
# capture: tactics-continue (a week of recruitment with the human club),
# game-load and game-save2 (the shortlist manager's load and save) and the
# daily transition. The season day (tactics_routines_day), ps-newgame (the
# new game's shortlist creation) and launch-restart check every family too.
add_test(NAME ui_replay_tactics_continue COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-continue")
foreach(session tactics-continue game-load game-save2)
    string(REPLACE "-" "_" name "${session}")
    add_test(NAME shortlist_manager_${name}
             COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}" 1 --check-routines 400 2000)
endforeach()
# Two sessions in the 26-country career (Cruzeiro): a new contract offered to
# a player of the club and his transfer status set (contract-offer: the role
# names and category checks, 0x1036f670/0x1036f7e0/0x1036f920), and a bid
# with a part exchange (swap-offer: the selling club's interest in each
# player offered, 0x10364d00), and a manager added mid-game who takes control
# of a club (take-control: the club's shortlist rebuilt for the human,
# 0x1036ec30). Every call checked, f1 too.
foreach(session contract-offer swap-offer take-control)
    string(REPLACE "-" "_" name "${session}")
    add_test(NAME ui_replay_${name} COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}")
    add_test(NAME shortlist_manager_${name}
             COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/${session}" 1 --check-routines 100000 1 --compare-f1)
endforeach()
add_test(NAME shortlist_manager_daily_transition
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/daily-transition" 1 --check-routines 400 2000)
add_test(NAME shortlist_manager_detect_difference
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/game-load" 1 --check-routines-corrupted 400 200 --only 0x103663b0)
set_tests_properties(shortlist_manager_detect_difference PROPERTIES PASS_REGULAR_EXPRESSION "differs from the original")
add_test(NAME tactics_routines_ui
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/ui/tactics-players" 1 --check-routines 200 50)
# Generated pages must isolate every instruction that host code or checks
# watch by exact PC (tools/compile_recomp.py scans native/ for them).
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_executable(cm-production-route-checks production_route_checks.cpp)
target_include_directories(cm-production-route-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_link_libraries(cm-production-route-checks PRIVATE cm_aot)
target_compile_options(cm-production-route-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME production_route_dispatch COMMAND cm-production-route-checks)
add_test(NAME production_route_profile COMMAND cm-production-route-checks --profile)
set_tests_properties(production_route_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
add_test(NAME production_route_registry COMMAND "${Python3_EXECUTABLE}"
    "${CMAKE_SOURCE_DIR}/../tools/test_production_routes.py" "${CM_GENERATED_DIR}")
add_test(NAME generated_block_accounting
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_block_accounting.py")
add_executable(cm-cup-order-389-checks cm0001_cup_order_checks.cpp)
target_compile_options(cm-cup-order-389-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME cup_order_389 COMMAND cm-cup-order-389-checks)
add_test(NAME generated_profiling_boundaries
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_profiling_boundaries.py")
# Production pages call C++ owners in place; references keep the dispatcher.
add_test(NAME generated_direct_owner_calls
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_direct_owner_calls.py")
add_executable(cm-library-route-checks "../Tests/compat/library_routes.cpp")
target_link_libraries(cm-library-route-checks PRIVATE cm_aot)
target_compile_options(cm-library-route-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME generated_library_routes
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/check_library_routes.py"
                 "${CM_GENERATED_DIR}" $<TARGET_FILE:cm-library-route-checks>)
add_executable(cm-pooled-draw-checks "../Tests/compat/pooled_draw.cpp")
target_link_libraries(cm-pooled-draw-checks PRIVATE cm_aot)
target_compile_options(cm-pooled-draw-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME pooled_draw_equivalence COMMAND cm-pooled-draw-checks)
add_executable(cm-isolated-oracle-checks "../Tests/compat/isolated_oracle.cpp")
target_include_directories(cm-isolated-oracle-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_link_libraries(cm-isolated-oracle-checks PRIVATE cm_aot)
target_compile_options(cm-isolated-oracle-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME isolated_oracle_controls COMMAND cm-isolated-oracle-checks)
# The zero-divisor proof accepts only quotients that cannot reach the game.
add_test(NAME generated_quotient_proof
         COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_quotient_audit.py")
# Changing one random number the transition draws must change a game record
# (the flipped RNG-table byte itself is put back before the comparison). Of
# the 66 table bytes this transition consumes, only this one alters a result.
add_test(NAME world_replay_detects_divergence
         COMMAND cm-world-replay "${CM_BENCHMARK_DIR}/world/daily-transition" --flip 0x108e3be7)
set_tests_properties(world_replay_detects_divergence PROPERTIES
                     PASS_REGULAR_EXPRESSION "First divergence: allocation 0x25aab540")
add_executable(cm-competition-dispatch-checks competition_dispatch_checks.cpp)
target_link_libraries(cm-competition-dispatch-checks PRIVATE cm_aot)
target_compile_options(cm-competition-dispatch-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-match-replay match_replay_main.cpp)
target_link_libraries(cm-match-replay PRIVATE cm_aot)
target_compile_options(cm-match-replay PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-native-prototype MACOSX_BUNDLE prototype_main.mm)
target_link_libraries(cm-native-prototype PRIVATE cm_probe_host)
target_compile_options(cm-native-prototype PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc)
set_target_properties(cm-native-prototype PROPERTIES
    OUTPUT_NAME "reCM 01-02"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Prototype-Info.plist.in")
add_executable(cm-match-debugger MACOSX_BUNDLE match_debugger_main.mm match_debugger_worker.mm)
set_source_files_properties(vendor/zstd/LICENSE PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/Licenses/Zstandard")
set_source_files_properties(vendor/yoga/LICENSE PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/Licenses/Yoga")
if(CM_ENABLE_TRACY)
    set_source_files_properties(vendor/tracy/LICENSE PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/Licenses/Tracy")
    target_sources(cm-native-prototype PRIVATE vendor/tracy/LICENSE)
    target_sources(cm-match-debugger PRIVATE vendor/tracy/LICENSE)
endif()
target_sources(cm-native-prototype PRIVATE vendor/yoga/LICENSE vendor/zstd/LICENSE)
target_sources(cm-match-debugger PRIVATE vendor/yoga/LICENSE vendor/zstd/LICENSE)
target_link_libraries(cm-match-debugger PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugger PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc -ffp-contract=off)
set_target_properties(cm-match-debugger PROPERTIES
    OUTPUT_NAME "CM Match Debugger"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/MatchDebugger-Info.plist.in")
add_executable(cm-aot-checks aot_checks.cpp)
target_link_libraries(cm-aot-checks PRIVATE cm_aot)
target_compile_options(cm-aot-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-bridge-checks bridge_checks.cpp)
target_link_libraries(cm-bridge-checks PRIVATE cm_aot)
target_compile_options(cm-bridge-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
enable_testing()
add_executable(cm-holiday-digest-store-checks holiday_digest_store_checks.cpp holiday_digest_store.cpp)
add_test(NAME holiday_digest_store COMMAND cm-holiday-digest-store-checks)
add_executable(cm-import-trace-checks import_trace_checks.cpp)
target_link_libraries(cm-import-trace-checks PRIVATE cm_aot)
target_compile_options(cm-import-trace-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME import_trace_disabled COMMAND "${CMAKE_COMMAND}" -E env --unset=CM_AOT_TRACE_IMPORTS $<TARGET_FILE:cm-import-trace-checks> disabled)
foreach(trace_value IN ITEMS empty zero one)
    if(trace_value STREQUAL "empty")
        set(trace_environment "CM_AOT_TRACE_IMPORTS=")
    elseif(trace_value STREQUAL "zero")
        set(trace_environment "CM_AOT_TRACE_IMPORTS=0")
    else()
        set(trace_environment "CM_AOT_TRACE_IMPORTS=1")
    endif()
    add_test(NAME import_trace_${trace_value} COMMAND "${CMAKE_COMMAND}" -E env "${trace_environment}" $<TARGET_FILE:cm-import-trace-checks> enabled)
endforeach()
function(cm_adapter_checker target)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
    target_link_libraries(${target} PRIVATE cm_aot)
    target_compile_options(${target} PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
endfunction()

set(CM_ORACLE_DIR "" CACHE PATH "Original relocated segments and oracle.tsv")
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
    file(GLOB CM_CONTRACT_MANAGER_NEWS_SEGMENTS CONFIGURE_DEPENDS "${CM_ORACLE_DIR}/segment-*.bin")
    set(CM_CONTRACT_MANAGER_NEWS_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_news_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_NEWS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_news_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_NEWS_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_news_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json" ${CM_CONTRACT_MANAGER_NEWS_SEGMENTS}
        VERBATIM)
    add_executable(cm-contract-manager-news-checks contract_manager_news_checks.cpp "${CM_CONTRACT_MANAGER_NEWS_REFERENCE}")
    target_link_libraries(cm-contract-manager-news-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-news-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_news_equivalence COMMAND cm-contract-manager-news-checks)
    set_tests_properties(contract_manager_news_equivalence PROPERTIES TIMEOUT 180)
    file(GLOB CM_CONTRACT_MANAGER_NEGOTIATION_SEGMENTS CONFIGURE_DEPENDS "${CM_ORACLE_DIR}/segment-*.bin")
    set(CM_CONTRACT_MANAGER_NEGOTIATION_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_negotiation_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_NEGOTIATION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_negotiation_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_NEGOTIATION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_negotiation_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json" ${CM_CONTRACT_MANAGER_NEGOTIATION_SEGMENTS}
        VERBATIM)
    add_executable(cm-contract-manager-negotiation-checks contract_manager_negotiation_checks.cpp "${CM_CONTRACT_MANAGER_NEGOTIATION_REFERENCE}")
    target_link_libraries(cm-contract-manager-negotiation-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-negotiation-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_negotiation_equivalence COMMAND cm-contract-manager-negotiation-checks)
    set_tests_properties(contract_manager_negotiation_equivalence PROPERTIES TIMEOUT 180)
    file(GLOB CM_CONTRACT_MANAGER_BASE_VALUE_SEGMENTS CONFIGURE_DEPENDS "${CM_ORACLE_DIR}/segment-*.bin")
    set(CM_CONTRACT_MANAGER_BASE_VALUE_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_base_value_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_BASE_VALUE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_base_value_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_BASE_VALUE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_base_value_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json" ${CM_CONTRACT_MANAGER_BASE_VALUE_SEGMENTS}
        VERBATIM)
    add_executable(cm-contract-manager-base-value-checks contract_manager_base_value_checks.cpp "${CM_CONTRACT_MANAGER_BASE_VALUE_REFERENCE}")
    target_link_libraries(cm-contract-manager-base-value-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-base-value-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_base_value_equivalence COMMAND cm-contract-manager-base-value-checks)
    set_tests_properties(contract_manager_base_value_equivalence PROPERTIES TIMEOUT 180)
    file(GLOB CM_CONTRACT_MANAGER_OFFER_POLICY_SEGMENTS CONFIGURE_DEPENDS "${CM_ORACLE_DIR}/segment-*.bin")
    set(CM_CONTRACT_MANAGER_OFFER_POLICY_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_offer_policy_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_OFFER_POLICY_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_offer_policy_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_OFFER_POLICY_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_offer_policy_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json" ${CM_CONTRACT_MANAGER_OFFER_POLICY_SEGMENTS}
        VERBATIM)
    add_executable(cm-contract-manager-offer-policy-checks contract_manager_offer_policy_checks.cpp "${CM_CONTRACT_MANAGER_OFFER_POLICY_REFERENCE}")
    target_link_libraries(cm-contract-manager-offer-policy-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-offer-policy-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_offer_policy_equivalence COMMAND cm-contract-manager-offer-policy-checks)
    set_tests_properties(contract_manager_offer_policy_equivalence PROPERTIES TIMEOUT 180)
    set(CM_CONTRACT_MANAGER_CHANGES_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_changes_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_CHANGES_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_changes_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_CHANGES_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_changes_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-manager-changes-checks contract_manager_changes_checks.cpp "${CM_CONTRACT_MANAGER_CHANGES_REFERENCE}")
    target_link_libraries(cm-contract-manager-changes-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-changes-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_changes_equivalence COMMAND cm-contract-manager-changes-checks)
    set_tests_properties(contract_manager_changes_equivalence PROPERTIES TIMEOUT 180)
    set(CM_CONTRACT_MANAGER_DAILY_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_daily_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_DAILY_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_daily_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_DAILY_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_daily_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
        VERBATIM)
    add_executable(cm-contract-manager-daily-checks contract_manager_daily_checks.cpp "${CM_CONTRACT_MANAGER_DAILY_REFERENCE}")
    target_link_libraries(cm-contract-manager-daily-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-daily-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_daily_equivalence COMMAND cm-contract-manager-daily-checks)
    set_tests_properties(contract_manager_daily_equivalence PROPERTIES TIMEOUT 180)
    set(CM_CONTRACT_MANAGER_PENDING_REVIEW_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_pending_review_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_PENDING_REVIEW_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_pending_review_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_PENDING_REVIEW_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_pending_review_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
        VERBATIM)
    add_executable(cm-contract-manager-pending-review-checks contract_manager_pending_review_checks.cpp "${CM_CONTRACT_MANAGER_PENDING_REVIEW_REFERENCE}")
    target_link_libraries(cm-contract-manager-pending-review-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-pending-review-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_pending_review_equivalence COMMAND cm-contract-manager-pending-review-checks)
    set_tests_properties(contract_manager_pending_review_equivalence PROPERTIES TIMEOUT 180)
    set(CM_CONTRACT_MANAGER_PREPARATION_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_preparation_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_PREPARATION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_preparation_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_PREPARATION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_preparation_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
        VERBATIM)
    add_executable(cm-contract-manager-preparation-checks contract_manager_preparation_checks.cpp "${CM_CONTRACT_MANAGER_PREPARATION_REFERENCE}")
    target_link_libraries(cm-contract-manager-preparation-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-preparation-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_preparation_equivalence COMMAND cm-contract-manager-preparation-checks)
    set_tests_properties(contract_manager_preparation_equivalence PROPERTIES TIMEOUT 180)
    set(CM_CONTRACT_MANAGER_PERSISTENCE_REFERENCE "${CMAKE_BINARY_DIR}/contract_manager_persistence_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_MANAGER_PERSISTENCE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_persistence_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_MANAGER_PERSISTENCE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_manager_persistence_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_manager_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/contract_manager_routines.inc"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-manager-persistence-checks contract_manager_persistence_checks.cpp "${CM_CONTRACT_MANAGER_PERSISTENCE_REFERENCE}")
    target_link_libraries(cm-contract-manager-persistence-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-manager-persistence-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_manager_persistence_equivalence COMMAND cm-contract-manager-persistence-checks)
    set_tests_properties(contract_manager_persistence_equivalence PROPERTIES TIMEOUT 180)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    # Independent original components retain every site without productive hooks.
    set(CM_BALL_CONTACT_DESCRIPTION_PREPARATION_REFERENCE "${CMAKE_BINARY_DIR}/ball_contact_description_preparation_reference.cpp")
    add_custom_command(OUTPUT "${CM_BALL_CONTACT_DESCRIPTION_PREPARATION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_contact_reference.py"
            "${CM_ORACLE_DIR}" "${CM_BALL_CONTACT_DESCRIPTION_PREPARATION_REFERENCE}" --component description_preparation
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_contact_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/ball_contact_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
        VERBATIM)
    set(CM_BALL_CONTACT_DESCRIPTION_FLOW_REFERENCES)
    foreach(part IN ITEMS description_exit description_players description_next description_return description_weight description_assessment description_reactions description)
        set(reference "${CMAKE_BINARY_DIR}/ball_contact_${part}_reference.cpp")
        set(table_header)
        if(part STREQUAL "description_weight")
            set(table_header "${CMAKE_BINARY_DIR}/ball_contact_description_tables.hpp")
        endif()
        add_custom_command(OUTPUT "${reference}" ${table_header}
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_contact_reference.py"
                "${CM_ORACLE_DIR}" "${reference}" --component "${part}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_contact_reference.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/ball_contact_audit.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
                "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
                "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
            VERBATIM)
        list(APPEND CM_BALL_CONTACT_DESCRIPTION_FLOW_REFERENCES "${reference}" ${table_header})
    endforeach()
    add_executable(cm-ball-contact-description-checks ball_contact_description_checks.cpp "${CM_BALL_CONTACT_DESCRIPTION_PREPARATION_REFERENCE}" ${CM_BALL_CONTACT_DESCRIPTION_FLOW_REFERENCES})
    target_include_directories(cm-ball-contact-description-checks PRIVATE "${CMAKE_BINARY_DIR}")
    target_link_libraries(cm-ball-contact-description-checks PRIVATE cm_aot)
    target_compile_options(cm-ball-contact-description-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME ball_contact_description_equivalence COMMAND cm-ball-contact-description-checks)
    set_tests_properties(ball_contact_description_equivalence PROPERTIES TIMEOUT 240)
    set(CM_BALL_CONTACT_FACADE_REFERENCE "${CMAKE_BINARY_DIR}/ball_contact_facade_reference.cpp")
    add_custom_command(OUTPUT "${CM_BALL_CONTACT_FACADE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_contact_reference.py"
            "${CM_ORACLE_DIR}" "${CM_BALL_CONTACT_FACADE_REFERENCE}" --component facades
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_contact_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/ball_contact_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
        VERBATIM)
    add_executable(cm-ball-contact-facade-checks ball_contact_facade_checks.cpp "${CM_BALL_CONTACT_FACADE_REFERENCE}")
    target_link_libraries(cm-ball-contact-facade-checks PRIVATE cm_aot)
    target_compile_options(cm-ball-contact-facade-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME ball_contact_facade_equivalence COMMAND cm-ball-contact-facade-checks)
    set(CM_BALL_CONTACT_FAILURE_REFERENCE "${CMAKE_BINARY_DIR}/ball_contact_failure_reference.cpp")
    add_custom_command(OUTPUT "${CM_BALL_CONTACT_FAILURE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_contact_reference.py"
            "${CM_ORACLE_DIR}" "${CM_BALL_CONTACT_FAILURE_REFERENCE}" --component failure
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_contact_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/ball_contact_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
        VERBATIM)
    add_executable(cm-ball-contact-failure-checks ball_contact_failure_checks.cpp "${CM_BALL_CONTACT_FAILURE_REFERENCE}")
    target_link_libraries(cm-ball-contact-failure-checks PRIVATE cm_aot)
    target_compile_options(cm-ball-contact-failure-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME ball_contact_failure_equivalence COMMAND cm-ball-contact-failure-checks)
    set(CM_BALL_ACTION_COMPONENT_DIR "${CMAKE_BINARY_DIR}/ball-action-components")
    set(CM_BALL_ACTION_COMPONENT_REFERENCES)
    foreach(component IN ITEMS preparation orientation facing area elevated low selected contact contact_resolution contact_outcome execution execution_message receiver receiver_outcome result result_message result_resolution result_outcome unopposed final_preparation special_effects regular_effects success_reaction failed_preparation failed_message failed_comment failed_fallback receiver_selection receiver_sampling receiver_marker receiver_position receiver_assessment receiver_effects receiver_final_reaction missing_receiver return)
        set(reference "${CM_BALL_ACTION_COMPONENT_DIR}/${component}.cpp")
        set(table_header)
        if(component STREQUAL "execution_message")
            set(table_header "${CM_BALL_ACTION_COMPONENT_DIR}/execution-message-table.hpp")
        elseif(component STREQUAL "result_message")
            set(table_header "${CM_BALL_ACTION_COMPONENT_DIR}/result-message-table.hpp")
        elseif(component STREQUAL "failed_message")
            set(table_header "${CM_BALL_ACTION_COMPONENT_DIR}/failed-message-tables.hpp")
        endif()
        add_custom_command(OUTPUT "${reference}" ${table_header}
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_action_reference.py"
                "${CM_ORACLE_DIR}" "${reference}" --component "${component}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_ball_action_reference.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/ball_action_audit.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
                "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
                "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
            VERBATIM)
        list(APPEND CM_BALL_ACTION_COMPONENT_REFERENCES "${reference}" ${table_header})
    endforeach()
    add_executable(cm-ball-action-component-checks ball_action_component_checks.cpp
        ${CM_BALL_ACTION_COMPONENT_REFERENCES})
    target_include_directories(cm-ball-action-component-checks PRIVATE "${CM_BALL_ACTION_COMPONENT_DIR}")
    target_link_libraries(cm-ball-action-component-checks PRIVATE cm_aot)
    target_compile_options(cm-ball-action-component-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME ball_action_component_equivalence COMMAND cm-ball-action-component-checks)
    set_tests_properties(ball_action_component_equivalence PROPERTIES TIMEOUT 180)
    set(CM_MARKING_PRESSURE_REFERENCE "${CMAKE_BINARY_DIR}/marking_pressure_reference.cpp")
    add_custom_command(OUTPUT "${CM_MARKING_PRESSURE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_marking_pressure_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MARKING_PRESSURE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_marking_pressure_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/marking_pressure_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-marking-pressure-checks marking_pressure_checks.cpp "${CM_MARKING_PRESSURE_REFERENCE}")
    target_link_libraries(cm-marking-pressure-checks PRIVATE cm_aot)
    target_compile_options(cm-marking-pressure-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME marking_pressure_component_equivalence COMMAND cm-marking-pressure-checks)
    set(CM_PLAYER_DECISION_REFERENCE "${CMAKE_BINARY_DIR}/player_decision_reference.cpp")
    add_custom_command(OUTPUT "${CM_PLAYER_DECISION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_player_decision_reference.py"
            "${CM_ORACLE_DIR}" "${CM_PLAYER_DECISION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_player_decision_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/player_decision_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-player-decision-characterization player_decision_characterization.cpp "${CM_PLAYER_DECISION_REFERENCE}")
    target_link_libraries(cm-player-decision-characterization PRIVATE cm_match_debugger_factory)
    target_compile_options(cm-player-decision-characterization PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    set(CM_ACTOR_ATTRIBUTES_REFERENCE "${CMAKE_BINARY_DIR}/actor_attributes_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_ATTRIBUTES_REFERENCE}"
        BYPRODUCTS "${CMAKE_BINARY_DIR}/actor_attributes_tables.hpp"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_attributes_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_ATTRIBUTES_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_attributes_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_attributes_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-attributes-checks actor_attributes_checks.cpp "${CM_ACTOR_ATTRIBUTES_REFERENCE}")
    target_include_directories(cm-actor-attributes-checks PRIVATE "${CMAKE_BINARY_DIR}")
    target_link_libraries(cm-actor-attributes-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-attributes-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_attributes_component_equivalence COMMAND cm-actor-attributes-checks)
    # About 140 s alone (state cloning); allow for the parallel suite.
    set_tests_properties(actor_attributes_component_equivalence PROPERTIES TIMEOUT 400)
    set(CM_CONTRACT_STORAGE_REFERENCE "${CMAKE_BINARY_DIR}/contract_storage_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_STORAGE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_storage_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_STORAGE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_storage_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_storage_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-storage-checks contract_storage_checks.cpp "${CM_CONTRACT_STORAGE_REFERENCE}")
    target_link_libraries(cm-contract-storage-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-storage-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_storage_prepared_equivalence COMMAND cm-contract-storage-checks)
    set_tests_properties(contract_storage_prepared_equivalence PROPERTIES TIMEOUT 180)
    add_executable(cm-contract-initializer-checks contract_initializer_checks.cpp
        contract_initializer.cpp contract_initializer_options.cpp contract_initializer_nations.cpp
        "${CM_CONTRACT_STORAGE_REFERENCE}")
    target_link_libraries(cm-contract-initializer-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-initializer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_initializer_component_equivalence COMMAND cm-contract-initializer-checks)
    set_tests_properties(contract_initializer_component_equivalence PROPERTIES TIMEOUT 180)
    set(CM_CONTRACT_QUERY_REFERENCE "${CMAKE_BINARY_DIR}/contract_query_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_QUERY_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_query_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_QUERY_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_query_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_query_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-query-checks contract_query_checks.cpp "${CM_CONTRACT_QUERY_REFERENCE}")
    target_link_libraries(cm-contract-query-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-query-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_query_component_equivalence COMMAND cm-contract-query-checks)
    set_tests_properties(contract_query_component_equivalence PROPERTIES TIMEOUT 180)
    set(CM_CONTRACT_TERMS_REFERENCE "${CMAKE_BINARY_DIR}/contract_terms_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_TERMS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_terms_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_TERMS_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_terms_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_terms_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-terms-checks contract_terms_checks.cpp "${CM_CONTRACT_TERMS_REFERENCE}")
    target_link_libraries(cm-contract-terms-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-terms-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_terms_component_equivalence COMMAND cm-contract-terms-checks)
    set_tests_properties(contract_terms_component_equivalence PROPERTIES TIMEOUT 180)
    set(CM_CONTRACT_REVIEW_REFERENCE "${CMAKE_BINARY_DIR}/contract_review_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_REVIEW_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_review_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_REVIEW_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_review_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_review_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-review-checks contract_review_checks.cpp "${CM_CONTRACT_REVIEW_REFERENCE}")
    target_link_libraries(cm-contract-review-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-review-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_review_component_equivalence COMMAND cm-contract-review-checks)
    set_tests_properties(contract_review_component_equivalence PROPERTIES TIMEOUT 180)
    set(CM_TRANSFER_OFFER_REFERENCE "${CMAKE_BINARY_DIR}/transfer_offer_reference.cpp")
    add_custom_command(OUTPUT "${CM_TRANSFER_OFFER_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_transfer_offer_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TRANSFER_OFFER_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_transfer_offer_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/transfer_offer_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-transfer-offer-checks transfer_offer_checks.cpp "${CM_TRANSFER_OFFER_REFERENCE}")
    target_link_libraries(cm-transfer-offer-checks PRIVATE cm_aot)
    target_compile_options(cm-transfer-offer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME transfer_offer_component_equivalence COMMAND cm-transfer-offer-checks)
    set_tests_properties(transfer_offer_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_CLUB_SHORTLIST_STORAGE_REFERENCE "${CMAKE_BINARY_DIR}/club_shortlist_storage_reference.cpp")
    add_custom_command(OUTPUT "${CM_CLUB_SHORTLIST_STORAGE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_club_shortlist_storage_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CLUB_SHORTLIST_STORAGE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_club_shortlist_storage_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/club_shortlist_storage_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-club-shortlist-storage-checks club_shortlist_storage_checks.cpp "${CM_CLUB_SHORTLIST_STORAGE_REFERENCE}")
    target_link_libraries(cm-club-shortlist-storage-checks PRIVATE cm_aot)
    target_compile_options(cm-club-shortlist-storage-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME club_shortlist_storage_component_equivalence COMMAND cm-club-shortlist-storage-checks)
    set_tests_properties(club_shortlist_storage_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_SHORTLIST_CATEGORY_REFERENCE "${CMAKE_BINARY_DIR}/shortlist_category_reference.cpp")
    add_custom_command(OUTPUT "${CM_SHORTLIST_CATEGORY_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_category_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SHORTLIST_CATEGORY_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_category_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/shortlist_category_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-shortlist-category-checks shortlist_category_checks.cpp "${CM_SHORTLIST_CATEGORY_REFERENCE}")
    target_link_libraries(cm-shortlist-category-checks PRIVATE cm_aot)
    target_compile_options(cm-shortlist-category-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME shortlist_category_component_equivalence COMMAND cm-shortlist-category-checks)
    set_tests_properties(shortlist_category_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_SHORTLIST_LINKS_REFERENCE "${CMAKE_BINARY_DIR}/shortlist_links_reference.cpp")
    add_custom_command(OUTPUT "${CM_SHORTLIST_LINKS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_links_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SHORTLIST_LINKS_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_links_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/shortlist_links_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-shortlist-links-checks shortlist_links_checks.cpp "${CM_SHORTLIST_LINKS_REFERENCE}")
    target_link_libraries(cm-shortlist-links-checks PRIVATE cm_aot)
    target_compile_options(cm-shortlist-links-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME shortlist_links_component_equivalence COMMAND cm-shortlist-links-checks)
    set_tests_properties(shortlist_links_component_equivalence PROPERTIES TIMEOUT 180)


    set(CM_SHORTLIST_RECRUITMENT_REFERENCE "${CMAKE_BINARY_DIR}/shortlist_recruitment_reference.cpp")
    add_custom_command(OUTPUT "${CM_SHORTLIST_RECRUITMENT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_recruitment_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SHORTLIST_RECRUITMENT_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_recruitment_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/shortlist_recruitment_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-shortlist-recruitment-checks shortlist_recruitment_checks.cpp "${CM_SHORTLIST_RECRUITMENT_REFERENCE}")
    target_link_libraries(cm-shortlist-recruitment-checks PRIVATE cm_aot)
    target_compile_options(cm-shortlist-recruitment-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME shortlist_recruitment_component_equivalence COMMAND cm-shortlist-recruitment-checks)
    set_tests_properties(shortlist_recruitment_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_SHORTLIST_ASSESSMENT_REFERENCE "${CMAKE_BINARY_DIR}/shortlist_assessment_reference.cpp")
    add_custom_command(OUTPUT "${CM_SHORTLIST_ASSESSMENT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_assessment_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SHORTLIST_ASSESSMENT_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_assessment_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/shortlist_assessment_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-shortlist-assessment-checks shortlist_assessment_checks.cpp "${CM_SHORTLIST_ASSESSMENT_REFERENCE}")
    target_link_libraries(cm-shortlist-assessment-checks PRIVATE cm_aot)
    target_compile_options(cm-shortlist-assessment-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME shortlist_assessment_component_equivalence COMMAND cm-shortlist-assessment-checks)
    set_tests_properties(shortlist_assessment_component_equivalence PROPERTIES TIMEOUT 300)

    set(CM_SHORTLIST_QUOTATION_REFERENCE "${CMAKE_BINARY_DIR}/shortlist_quotation_reference.cpp")
    set(CM_SHORTLIST_QUOTATION_CASES "${CMAKE_BINARY_DIR}/shortlist_quotation_cases.inc")
    add_custom_command(OUTPUT "${CM_SHORTLIST_QUOTATION_REFERENCE}" "${CM_SHORTLIST_QUOTATION_CASES}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_quotation_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SHORTLIST_QUOTATION_REFERENCE}" --cases-output "${CM_SHORTLIST_QUOTATION_CASES}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_quotation_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/shortlist_quotation_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/shortlist_quotation_proofs.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/shortlist_quotation_cases.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/testdata/shortlist_quotation_cases.json" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    set_source_files_properties("${CM_SHORTLIST_QUOTATION_CASES}" PROPERTIES HEADER_FILE_ONLY TRUE)
    add_executable(cm-shortlist-quotation-checks shortlist_quotation_checks.cpp
        shortlist_quotation_quote_profile.cpp shortlist_quotation_quote_country.cpp
        "${CM_SHORTLIST_QUOTATION_REFERENCE}" "${CM_SHORTLIST_QUOTATION_CASES}")
    target_include_directories(cm-shortlist-quotation-checks PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(cm-shortlist-quotation-checks PRIVATE cm_aot)
    target_compile_options(cm-shortlist-quotation-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME shortlist_quotation_component_equivalence COMMAND cm-shortlist-quotation-checks
        "${CMAKE_BINARY_DIR}/shortlist_quotation_coverage.txt")
    set_tests_properties(shortlist_quotation_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_SHORTLIST_POLICY_REFERENCE "${CMAKE_BINARY_DIR}/shortlist_policy_reference.cpp")
    add_custom_command(OUTPUT "${CM_SHORTLIST_POLICY_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_policy_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SHORTLIST_POLICY_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_shortlist_policy_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/shortlist_policy_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-shortlist-policy-checks shortlist_policy_checks.cpp "${CM_SHORTLIST_POLICY_REFERENCE}")
    target_link_libraries(cm-shortlist-policy-checks PRIVATE cm_aot)
    target_compile_options(cm-shortlist-policy-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME shortlist_policy_component_equivalence COMMAND cm-shortlist-policy-checks
        "${CMAKE_BINARY_DIR}/shortlist_policy_coverage.txt")
    set_tests_properties(shortlist_policy_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_CONTRACT_DRAFT_REFERENCE "${CMAKE_BINARY_DIR}/contract_draft_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_DRAFT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_draft_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_DRAFT_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_draft_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_draft_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-draft-checks contract_draft_checks.cpp "${CM_CONTRACT_DRAFT_REFERENCE}")
    target_link_libraries(cm-contract-draft-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-draft-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_draft_component_equivalence COMMAND cm-contract-draft-checks
        "${CMAKE_BINARY_DIR}/contract_draft_coverage.txt")
    set_tests_properties(contract_draft_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_CONTRACT_DISPLAY_REFERENCE "${CMAKE_BINARY_DIR}/contract_display_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_DISPLAY_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_display_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_DISPLAY_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_contract_display_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/contract_display_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-display-checks contract_display_checks.cpp
        "${CM_CONTRACT_DISPLAY_REFERENCE}")
    target_link_libraries(cm-contract-display-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-display-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_display_component_equivalence COMMAND cm-contract-display-checks
        "${CMAKE_BINARY_DIR}/contract_display_coverage.txt")
    set_tests_properties(contract_display_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_MONEY_VALUE_REFERENCE "${CMAKE_BINARY_DIR}/money_value_reference.cpp")
    add_custom_command(OUTPUT "${CM_MONEY_VALUE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_money_value_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MONEY_VALUE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_money_value_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/money_value_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-money-value-checks money_value_checks.cpp "${CM_MONEY_VALUE_REFERENCE}")
    target_link_libraries(cm-money-value-checks PRIVATE cm_aot)
    target_compile_options(cm-money-value-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME money_value_component_equivalence COMMAND cm-money-value-checks
        "${CMAKE_BINARY_DIR}/money_value_coverage.txt")
    set_tests_properties(money_value_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_MONEY_TEXT_REFERENCE "${CMAKE_BINARY_DIR}/money_text_reference.cpp")
    add_custom_command(OUTPUT "${CM_MONEY_TEXT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_money_text_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MONEY_TEXT_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_money_text_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/money_text_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-money-text-checks money_text_checks.cpp "${CM_MONEY_TEXT_REFERENCE}")
    target_link_libraries(cm-money-text-checks PRIVATE cm_aot)
    target_compile_options(cm-money-text-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME money_text_component_equivalence COMMAND cm-money-text-checks
        "${CMAKE_BINARY_DIR}/money_text_coverage.txt")
    set_tests_properties(money_text_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_MONEY_CONFIGURATION_REFERENCE "${CMAKE_BINARY_DIR}/money_configuration_reference.cpp")
    add_custom_command(OUTPUT "${CM_MONEY_CONFIGURATION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_money_configuration_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MONEY_CONFIGURATION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_money_configuration_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/money_configuration_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-money-configuration-checks money_configuration_checks.cpp "${CM_MONEY_CONFIGURATION_REFERENCE}")
    target_link_libraries(cm-money-configuration-checks PRIVATE cm_aot)
    target_compile_options(cm-money-configuration-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME money_configuration_component_equivalence COMMAND cm-money-configuration-checks
        "${CMAKE_BINARY_DIR}/money_configuration_coverage.txt")
    set_tests_properties(money_configuration_component_equivalence PROPERTIES TIMEOUT 180)

    # The register-level owner of GAME_CONFIG.CPP that game_config*.cpp replaced: no page calls it, and
    # its reference still serves the SETUP.CPP screen checks below.
    set(CM_PREFERENCES_REFERENCE "${CMAKE_BINARY_DIR}/preferences_reference.cpp")
    add_custom_command(OUTPUT "${CM_PREFERENCES_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_preferences_reference.py"
            "${CM_ORACLE_DIR}" "${CM_PREFERENCES_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_preferences_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/preferences_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)

    set(CM_LOCALIZATION_LOOKUP_REFERENCE "${CMAKE_BINARY_DIR}/localization_lookup_reference.cpp")
    add_custom_command(OUTPUT "${CM_LOCALIZATION_LOOKUP_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_localization_lookup_reference.py"
            "${CM_ORACLE_DIR}" "${CM_LOCALIZATION_LOOKUP_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_localization_lookup_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/localization_lookup_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-localization-lookup-checks localization_lookup_checks.cpp
        "${CM_LOCALIZATION_LOOKUP_REFERENCE}")
    target_link_libraries(cm-localization-lookup-checks PRIVATE cm_aot)
    target_compile_options(cm-localization-lookup-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME localization_lookup_component_equivalence COMMAND cm-localization-lookup-checks
        "${CMAKE_BINARY_DIR}/localization_lookup_coverage.txt")
    set_tests_properties(localization_lookup_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_LOCALIZATION_FORMAT_REFERENCE "${CMAKE_BINARY_DIR}/localization_format_reference.cpp")
    add_custom_command(OUTPUT "${CM_LOCALIZATION_FORMAT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_localization_format_reference.py"
            "${CM_ORACLE_DIR}" "${CM_LOCALIZATION_FORMAT_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_localization_format_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/localization_format_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-localization-format-checks localization_format_checks.cpp
        "${CM_LOCALIZATION_FORMAT_REFERENCE}")
    target_link_libraries(cm-localization-format-checks PRIVATE cm_aot)
    target_compile_options(cm-localization-format-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME localization_format_component_equivalence COMMAND cm-localization-format-checks
        "${CMAKE_BINARY_DIR}/localization_format_coverage.txt")
    set_tests_properties(localization_format_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_LOCALIZATION_CATALOG_REFERENCE "${CMAKE_BINARY_DIR}/localization_catalog_reference.cpp")
    add_custom_command(OUTPUT "${CM_LOCALIZATION_CATALOG_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_localization_catalog_reference.py"
            "${CM_ORACLE_DIR}" "${CM_LOCALIZATION_CATALOG_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_localization_catalog_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/localization_catalog_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CM_ORACLE_DIR}/segment-1.bin" "${CM_ORACLE_DIR}/segment-3.bin"
        VERBATIM)
    add_executable(cm-localization-catalog-checks localization_catalog_checks.cpp
        "${CM_LOCALIZATION_CATALOG_REFERENCE}")
    target_link_libraries(cm-localization-catalog-checks PRIVATE cm_aot)
    target_compile_options(cm-localization-catalog-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME localization_catalog_component_equivalence COMMAND cm-localization-catalog-checks
        "${CMAKE_BINARY_DIR}/localization_catalog_coverage.txt")
    set_tests_properties(localization_catalog_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_PREFERENCES_ACTIONS_REFERENCE "${CMAKE_BINARY_DIR}/preferences_actions_reference.cpp")
    add_custom_command(OUTPUT "${CM_PREFERENCES_ACTIONS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_preferences_actions_reference.py"
            "${CM_ORACLE_DIR}" "${CM_PREFERENCES_ACTIONS_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_preferences_actions_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/preferences_actions_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-preferences-actions-checks preferences_actions_checks.cpp "${CM_PREFERENCES_ACTIONS_REFERENCE}")
    target_link_libraries(cm-preferences-actions-checks PRIVATE cm_aot)
    target_include_directories(cm-preferences-actions-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
    target_compile_options(cm-preferences-actions-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME preferences_actions_component_equivalence COMMAND cm-preferences-actions-checks
        "${CMAKE_BINARY_DIR}/preferences_actions_coverage.txt")
    set_tests_properties(preferences_actions_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_PREFERENCES_SCREEN_REFERENCE "${CMAKE_BINARY_DIR}/preferences_screen_reference.cpp")
    add_custom_command(OUTPUT "${CM_PREFERENCES_SCREEN_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_preferences_screen_reference.py"
            "${CM_ORACLE_DIR}" "${CM_PREFERENCES_SCREEN_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_preferences_screen_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/preferences_screen_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-preferences-screen-checks preferences_screen_checks.cpp
        "${CM_PREFERENCES_SCREEN_REFERENCE}" "${CM_MONEY_TEXT_REFERENCE}" "${CM_PREFERENCES_REFERENCE}")
    target_link_libraries(cm-preferences-screen-checks PRIVATE cm_aot)
    target_include_directories(cm-preferences-screen-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
    target_compile_options(cm-preferences-screen-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME preferences_screen_component_equivalence COMMAND cm-preferences-screen-checks
        "${CMAKE_BINARY_DIR}/preferences_screen_coverage.txt")
    set_tests_properties(preferences_screen_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_PROFILE_QUALIFICATION_REFERENCE "${CMAKE_BINARY_DIR}/profile_qualification_reference.cpp")
    add_custom_command(OUTPUT "${CM_PROFILE_QUALIFICATION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_profile_qualification_reference.py"
            "${CM_ORACLE_DIR}" "${CM_PROFILE_QUALIFICATION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_profile_qualification_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/profile_qualification_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-profile-qualification-checks profile_qualification_checks.cpp "${CM_PROFILE_QUALIFICATION_REFERENCE}")
    target_link_libraries(cm-profile-qualification-checks PRIVATE cm_aot)
    target_compile_options(cm-profile-qualification-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME profile_qualification_component_equivalence COMMAND cm-profile-qualification-checks
        "${CMAKE_BINARY_DIR}/profile_qualification_coverage.txt")
    set_tests_properties(profile_qualification_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_AWOL_RECORDS_REFERENCE "${CMAKE_BINARY_DIR}/awol_records_reference.cpp")
    add_custom_command(OUTPUT "${CM_AWOL_RECORDS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_awol_records_reference.py"
            "${CM_ORACLE_DIR}" "${CM_AWOL_RECORDS_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_awol_records_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/awol_records_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-awol-records-checks awol_records_checks.cpp "${CM_AWOL_RECORDS_REFERENCE}")
    target_link_libraries(cm-awol-records-checks PRIVATE cm_aot)
    target_compile_options(cm-awol-records-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME awol_records_component_equivalence COMMAND cm-awol-records-checks)
    set_tests_properties(awol_records_component_equivalence PROPERTIES TIMEOUT 180)
    set(CM_ACTOR_ACTION_REFERENCE "${CMAKE_BINARY_DIR}/actor_action_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_ACTION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_action_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_ACTION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_action_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_action_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-action-checks actor_action_checks.cpp "${CM_ACTOR_ACTION_REFERENCE}")
    target_link_libraries(cm-actor-action-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-action-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_action_component_equivalence COMMAND cm-actor-action-checks
        "${CM_ORACLE_DIR}" "${CMAKE_BINARY_DIR}/actor_action_coverage.txt")
    set_tests_properties(actor_action_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_ACTOR_POLICY_REFERENCE "${CMAKE_BINARY_DIR}/actor_policy_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_POLICY_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_policy_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_POLICY_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_policy_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_policy_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-policy-checks actor_policy_checks.cpp "${CM_ACTOR_POLICY_REFERENCE}")
    target_link_libraries(cm-actor-policy-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-policy-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_policy_component_equivalence COMMAND cm-actor-policy-checks
        "${CM_ORACLE_DIR}" "${CMAKE_BINARY_DIR}/actor_policy_coverage.txt")
    set_tests_properties(actor_policy_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_TARGET_ACCEPTANCE_REFERENCE "${CMAKE_BINARY_DIR}/target_acceptance_reference.cpp")
    add_custom_command(OUTPUT "${CM_TARGET_ACCEPTANCE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_target_acceptance_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TARGET_ACCEPTANCE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_target_acceptance_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/target_acceptance_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-target-acceptance-checks target_acceptance_checks.cpp "${CM_TARGET_ACCEPTANCE_REFERENCE}")
    target_link_libraries(cm-target-acceptance-checks PRIVATE cm_aot)
    target_compile_options(cm-target-acceptance-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME target_acceptance_component_equivalence COMMAND cm-target-acceptance-checks
        "${CM_ORACLE_DIR}" "${CMAKE_BINARY_DIR}/target_acceptance_coverage.txt")
    set_tests_properties(target_acceptance_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_ACTOR_EFFECTS_REFERENCE "${CMAKE_BINARY_DIR}/actor_effects_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_EFFECTS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_effects_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_EFFECTS_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_effects_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_effects_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-effects-checks actor_effects_checks.cpp "${CM_ACTOR_EFFECTS_REFERENCE}")
    target_link_libraries(cm-actor-effects-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-effects-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_effects_component_equivalence COMMAND cm-actor-effects-checks
        "${CM_ORACLE_DIR}" "${CMAKE_BINARY_DIR}/actor_effects_coverage.txt")
    set_tests_properties(actor_effects_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_ACTOR_FLAGS_REFERENCE "${CMAKE_BINARY_DIR}/actor_flags_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_FLAGS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_flags_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_FLAGS_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_flags_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_flags_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_target_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-flags-checks actor_flags_checks.cpp "${CM_ACTOR_FLAGS_REFERENCE}")
    target_link_libraries(cm-actor-flags-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-flags-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_flags_component_equivalence COMMAND cm-actor-flags-checks
        "${CMAKE_BINARY_DIR}/actor_flags_coverage.txt")
    set_tests_properties(actor_flags_component_equivalence PROPERTIES TIMEOUT 180)

    function(cm_adapter_reference module output)
        set(tools "${CMAKE_CURRENT_SOURCE_DIR}/../tools")
        set(script "${tools}/make_${module}_reference.py")
        add_custom_command(OUTPUT "${output}"
            COMMAND "${Python3_EXECUTABLE}" "${script}" "${CM_ORACLE_DIR}" "${output}"
            DEPENDS "${script}" "${tools}/isolated_reference.py" "${tools}/${module}_audit.py"
                "${tools}/adapter_contract.py" "${tools}/compile_recomp.py" "${tools}/turbo_pages.py"
                "${tools}/tactics_audit.py" "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            VERBATIM)
    endfunction()
    function(cm_adapter_routes module target)
        cm_adapter_checker(${target})
        set(calls "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_adapter_calls.py"
            "${CM_ORACLE_DIR}" "${module}" "$<TARGET_FILE:${target}>")
        add_test(NAME ${module}_routes COMMAND ${calls})
        add_test(NAME ${module}_profile COMMAND ${calls} --profile)
        set_tests_properties(${module}_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endfunction()
    function(cm_adapter_world module target)
        cm_adapter_checker(${target})
        set(snapshot "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
        if(EXISTS "${snapshot}")
            add_test(NAME ${module}_world COMMAND ${target} "${snapshot}")
            add_test(NAME ${module}_world_profile COMMAND ${target} "${snapshot}")
            set_tests_properties(${module}_world_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
        endif()
    endfunction()

    set(CM_OFFICIALS_MANAGER_REFERENCE "${CMAKE_BINARY_DIR}/officials_manager_reference.cpp")
    cm_adapter_reference(officials_manager "${CM_OFFICIALS_MANAGER_REFERENCE}")
    add_executable(cm-officials-manager-checks ../Tests/officials_manager/component.cpp
        ../Tests/officials_manager/duties.cpp ../Tests/officials_manager/grades.cpp ../Tests/officials_manager/sort.cpp
        ../Tests/officials_manager/draw.cpp ../Tests/officials_manager/groups.cpp ../Tests/officials_manager/construct.cpp
        ../Tests/officials_manager/archive.cpp ../Tests/officials_manager/expand.cpp ../Tests/officials_manager/profile.cpp
        ../Tests/officials_manager/appointments.cpp ../Tests/officials_manager/season.cpp ../Tests/officials_manager/pools.cpp
        "${CM_OFFICIALS_MANAGER_REFERENCE}")
    cm_adapter_checker(cm-officials-manager-checks)
    add_test(NAME officials_manager_equivalence COMMAND cm-officials-manager-checks)
    add_executable(cm-officials-manager-route-checks ../Tests/officials_manager/routes.cpp
        ../Tests/officials_manager/persistence.cpp)
    cm_adapter_routes(officials_manager cm-officials-manager-route-checks)
    add_executable(cm-officials-manager-world-checks ../Tests/officials_manager/world.cpp)
    cm_adapter_world(officials_manager cm-officials-manager-world-checks)
    add_custom_target(cm-officials-manager-verification DEPENDS cm-officials-manager-checks
        cm-officials-manager-route-checks cm-officials-manager-rule-checks cm-officials-manager-world-checks)

    set(CM_LINKED_TEXT_REFERENCE "${CMAKE_BINARY_DIR}/linked_text_reference.cpp")
    cm_adapter_reference(linked_text "${CM_LINKED_TEXT_REFERENCE}")
    add_executable(cm-linked-text-checks ../Tests/linked_text/component.cpp
        ../Tests/linked_text/lifetime.cpp ../Tests/linked_text/content.cpp ../Tests/linked_text/layout.cpp
        "${CM_LINKED_TEXT_REFERENCE}")
    cm_adapter_checker(cm-linked-text-checks)
    add_test(NAME linked_text_equivalence COMMAND cm-linked-text-checks)
    add_executable(cm-linked-text-route-checks ../Tests/linked_text/routes.cpp)
    cm_adapter_routes(linked_text cm-linked-text-route-checks)
    add_executable(cm-linked-text-world-checks ../Tests/linked_text/world.cpp)
    cm_adapter_world(linked_text cm-linked-text-world-checks)
    add_custom_target(cm-linked-text-verification DEPENDS cm-linked-text-checks
        cm-linked-text-route-checks cm-linked-text-rule-checks cm-linked-text-world-checks)

    set(CM_RECORD_UTILS_REFERENCE "${CMAKE_BINARY_DIR}/record_utils_reference.cpp")
    cm_adapter_reference(record_utils "${CM_RECORD_UTILS_REFERENCE}")
    add_executable(cm-record-utils-checks ../Tests/record_utils/component.cpp
        ../Tests/record_utils/scores.cpp ../Tests/record_utils/summary.cpp ../Tests/record_utils/notices.cpp
        ../Tests/record_utils/text.cpp "${CM_RECORD_UTILS_REFERENCE}")
    cm_adapter_checker(cm-record-utils-checks)
    add_test(NAME record_utils_equivalence COMMAND cm-record-utils-checks)
    add_executable(cm-record-utils-route-checks ../Tests/record_utils/routes.cpp)
    cm_adapter_routes(record_utils cm-record-utils-route-checks)
    add_executable(cm-record-utils-world-checks ../Tests/record_utils/world.cpp)
    cm_adapter_world(record_utils cm-record-utils-world-checks)
    add_test(NAME record_utils_original_news COMMAND cm-record-utils-route-checks --original-news)
    set_tests_properties(record_utils_original_news PROPERTIES ENVIRONMENT "CM_NEWS_ORIGINAL=1")
    if(TEST record_utils_world)
        add_test(NAME record_utils_world_original_news COMMAND cm-record-utils-world-checks
            "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
        set_tests_properties(record_utils_world_original_news PROPERTIES ENVIRONMENT "CM_NEWS_ORIGINAL=1")
    endif()
    add_custom_target(cm-record-utils-verification DEPENDS cm-record-utils-checks
        cm-record-utils-route-checks cm-record-utils-rule-checks cm-record-utils-world-checks)

    set(CM_RULING_BODY_REFERENCE "${CMAKE_BINARY_DIR}/ruling_body_reference.cpp")
    cm_adapter_reference(ruling_body "${CM_RULING_BODY_REFERENCE}")
    add_executable(cm-ruling-body-checks ../Tests/ruling_body/component.cpp
        ../Tests/ruling_body/defaults.cpp ../Tests/ruling_body/lifetime.cpp ../Tests/ruling_body/archive.cpp
        ../Tests/ruling_body/review.cpp ../Tests/ruling_body/reset.cpp ../Tests/ruling_body/fixture.cpp
        ../Tests/ruling_body/bookings.cpp ../Tests/ruling_body/changes.cpp ../Tests/ruling_body/eligibility.cpp
        ../Tests/ruling_body/description.cpp ../Tests/ruling_body/report.cpp "${CM_RULING_BODY_REFERENCE}")
    cm_adapter_checker(cm-ruling-body-checks)
    add_test(NAME ruling_body_equivalence COMMAND cm-ruling-body-checks)
    add_executable(cm-ruling-body-route-checks ../Tests/ruling_body/routes.cpp)
    cm_adapter_routes(ruling_body cm-ruling-body-route-checks)
    add_executable(cm-ruling-body-world-checks ../Tests/ruling_body/world.cpp)
    cm_adapter_world(ruling_body cm-ruling-body-world-checks)
    add_custom_target(cm-ruling-body-verification DEPENDS cm-ruling-body-checks
        cm-ruling-body-route-checks cm-ruling-body-rule-checks cm-ruling-body-world-checks)
    set(CM_STADIUM_REFERENCE "${CMAKE_BINARY_DIR}/stadium_reference.cpp")
    cm_adapter_reference(stadium "${CM_STADIUM_REFERENCE}")
    add_executable(cm-stadium-checks ../Tests/stadium/component.cpp "${CM_STADIUM_REFERENCE}")
    cm_adapter_checker(cm-stadium-checks)
    add_test(NAME stadium_equivalence COMMAND cm-stadium-checks)
    add_executable(cm-stadium-route-checks ../Tests/stadium/routes.cpp)
    cm_adapter_routes(stadium cm-stadium-route-checks)
    add_executable(cm-stadium-world-checks ../Tests/stadium/world.cpp)
    cm_adapter_world(stadium cm-stadium-world-checks)
    add_custom_target(cm-stadium-verification DEPENDS cm-stadium-checks cm-stadium-route-checks
        cm-stadium-world-checks cm-match-venue-rule-checks cm-match-attendance-verification)

    set(CM_HOST_COUNTRY_REFERENCE "${CMAKE_BINARY_DIR}/host_country_reference.cpp")
    cm_adapter_reference(host_country "${CM_HOST_COUNTRY_REFERENCE}")
    add_executable(cm-host-country-checks ../Tests/host_country/component.cpp "${CM_HOST_COUNTRY_REFERENCE}")
    cm_adapter_checker(cm-host-country-checks)
    add_test(NAME host_country_equivalence COMMAND cm-host-country-checks)
    add_executable(cm-host-country-route-checks ../Tests/host_country/routes.cpp)
    cm_adapter_routes(host_country cm-host-country-route-checks)
    add_executable(cm-host-country-world-checks ../Tests/host_country/world.cpp)
    cm_adapter_world(host_country cm-host-country-world-checks)
    add_custom_target(cm-host-country-verification DEPENDS cm-host-country-checks cm-host-country-route-checks
        cm-host-country-world-checks cm-stadium-verification)

    set(CM_FILE_OPEN_REFERENCE "${CMAKE_BINARY_DIR}/file_open_reference.cpp")
    cm_adapter_reference(file_open "${CM_FILE_OPEN_REFERENCE}")
    add_executable(cm-file-open-checks ../Tests/file_open/component.cpp "${CM_FILE_OPEN_REFERENCE}")
    cm_adapter_checker(cm-file-open-checks)
    add_test(NAME file_open_equivalence COMMAND cm-file-open-checks)
    add_executable(cm-file-open-route-checks ../Tests/file_open/routes.cpp)
    cm_adapter_routes(file_open cm-file-open-route-checks)
    add_executable(cm-file-open-world-checks ../Tests/file_open/world.cpp)
    cm_adapter_world(file_open cm-file-open-world-checks)
    add_custom_target(cm-file-open-verification DEPENDS cm-file-open-checks cm-file-open-route-checks
        cm-file-open-world-checks cm-host-country-verification)

    set(CM_AREA_REFERENCE "${CMAKE_BINARY_DIR}/area_reference.cpp")
    cm_adapter_reference(area "${CM_AREA_REFERENCE}")
    add_executable(cm-area-checks ../Tests/area/component.cpp "${CM_AREA_REFERENCE}")
    cm_adapter_checker(cm-area-checks)
    add_test(NAME area_equivalence COMMAND cm-area-checks)
    add_executable(cm-area-route-checks ../Tests/area/routes.cpp)
    cm_adapter_routes(area cm-area-route-checks)

    set(CM_GUIO_REFERENCE "${CMAKE_BINARY_DIR}/guio_reference.cpp")
    cm_adapter_reference(guio "${CM_GUIO_REFERENCE}")
    add_executable(cm-guio-checks ../Tests/guio/component.cpp "${CM_GUIO_REFERENCE}")
    cm_adapter_checker(cm-guio-checks)
    add_test(NAME guio_equivalence COMMAND cm-guio-checks)
    add_executable(cm-guio-route-checks ../Tests/guio/routes.cpp)
    cm_adapter_routes(guio cm-guio-route-checks)

    set(CM_MATCH_DAY_REFERENCE "${CMAKE_BINARY_DIR}/match_day_reference.cpp")
    cm_adapter_reference(match_day "${CM_MATCH_DAY_REFERENCE}")
    add_executable(cm-match-day-checks ../Tests/match_day/component.cpp "${CM_MATCH_DAY_REFERENCE}")
    cm_adapter_checker(cm-match-day-checks)
    add_test(NAME match_day_equivalence COMMAND cm-match-day-checks)
    add_executable(cm-match-day-route-checks ../Tests/match_day/routes.cpp)
    cm_adapter_routes(match_day cm-match-day-route-checks)
    add_test(NAME match_day_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_day_inventory.py")
    add_executable(cm-match-day-world-checks ../Tests/match_day/world.cpp)
    cm_adapter_world(match_day cm-match-day-world-checks)
    add_custom_target(cm-match-day-verification DEPENDS cm-match-day-checks cm-match-day-route-checks
        cm-match-day-world-checks)

    set(CM_NETWORK_REFERENCE "${CMAKE_BINARY_DIR}/network_reference.cpp")
    cm_adapter_reference(network "${CM_NETWORK_REFERENCE}")
    add_executable(cm-network-checks ../Tests/network/component.cpp "${CM_NETWORK_REFERENCE}")
    cm_adapter_checker(cm-network-checks)
    add_test(NAME network_equivalence COMMAND cm-network-checks)
    add_executable(cm-network-route-checks ../Tests/network/routes.cpp)
    cm_adapter_routes(network cm-network-route-checks)
    add_test(NAME network_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_network_inventory.py")
    add_executable(cm-network-world-checks ../Tests/network/world.cpp)
    cm_adapter_world(network cm-network-world-checks)
    add_custom_target(cm-network-verification DEPENDS cm-network-checks cm-network-route-checks
        cm-network-world-checks cm-network-platform-checks)

    set(CM_TCPIP_REFERENCE "${CMAKE_BINARY_DIR}/tcpip_reference.cpp")
    cm_adapter_reference(tcpip "${CM_TCPIP_REFERENCE}")
    add_executable(cm-tcpip-checks ../Tests/tcpip/component.cpp "${CM_TCPIP_REFERENCE}")
    cm_adapter_checker(cm-tcpip-checks)
    add_test(NAME tcpip_equivalence COMMAND cm-tcpip-checks)
    add_executable(cm-tcpip-route-checks ../Tests/tcpip/routes.cpp)
    cm_adapter_routes(tcpip cm-tcpip-route-checks)
    add_test(NAME tcpip_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_tcpip_inventory.py")
    add_executable(cm-tcpip-world-checks ../Tests/tcpip/world.cpp)
    cm_adapter_world(tcpip cm-tcpip-world-checks)
    add_custom_target(cm-tcpip-verification DEPENDS cm-tcpip-checks cm-tcpip-route-checks
        cm-tcpip-world-checks)

    set(CM_SETUP_REFERENCE "${CMAKE_BINARY_DIR}/setup_reference.cpp")
    cm_adapter_reference(setup "${CM_SETUP_REFERENCE}")
    add_executable(cm-setup-checks ../Tests/setup/component.cpp "${CM_SETUP_REFERENCE}")
    cm_adapter_checker(cm-setup-checks)
    add_test(NAME setup_equivalence COMMAND cm-setup-checks)
    add_executable(cm-setup-route-checks ../Tests/setup/routes.cpp)
    cm_adapter_routes(setup cm-setup-route-checks)
    add_test(NAME setup_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_setup_inventory.py")
    add_executable(cm-setup-world-checks ../Tests/setup/world.cpp)
    cm_adapter_world(setup cm-setup-world-checks)
    add_custom_target(cm-setup-verification DEPENDS cm-setup-checks cm-setup-route-checks
        cm-setup-world-checks)

    set(CM_SETUP_START_REFERENCE "${CMAKE_BINARY_DIR}/setup_start_reference.cpp")
    cm_adapter_reference(setup_start "${CM_SETUP_START_REFERENCE}")
    add_custom_command(OUTPUT "${CM_SETUP_START_REFERENCE}" APPEND
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/setup_audit.py")
    add_executable(cm-setup-start-checks ../Tests/setup_start/component.cpp "${CM_SETUP_START_REFERENCE}")
    cm_adapter_checker(cm-setup-start-checks)
    add_test(NAME setup_start_equivalence COMMAND cm-setup-start-checks)
    add_executable(cm-setup-start-route-checks ../Tests/setup_start/routes.cpp)
    cm_adapter_routes(setup_start cm-setup-start-route-checks)
    add_test(NAME setup_start_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_setup_start_inventory.py")
    add_executable(cm-setup-start-world-checks ../Tests/setup_start/world.cpp)
    cm_adapter_world(setup_start cm-setup-start-world-checks)
    add_custom_target(cm-setup-start-verification DEPENDS cm-setup-start-checks cm-setup-start-route-checks
        cm-setup-start-world-checks)

    set(CM_LANGLIB_REFERENCE "${CMAKE_BINARY_DIR}/langlib_reference.cpp")
    cm_adapter_reference(langlib "${CM_LANGLIB_REFERENCE}")
    add_executable(cm-langlib-checks ../Tests/langlib/component.cpp "${CM_LANGLIB_REFERENCE}")
    cm_adapter_checker(cm-langlib-checks)
    add_test(NAME langlib_equivalence COMMAND cm-langlib-checks)
    add_executable(cm-langlib-route-checks ../Tests/langlib/routes.cpp)
    cm_adapter_routes(langlib cm-langlib-route-checks)

    add_executable(cm-langlib-world-checks ../Tests/langlib/world.cpp)
    cm_adapter_world(langlib cm-langlib-world-checks)
    add_custom_target(cm-langlib-verification DEPENDS cm-langlib-checks cm-langlib-route-checks
        cm-langlib-world-checks cm-localization-catalog-checks cm-localization-lookup-checks
        cm-localization-format-checks)
    add_test(NAME langlib_service_inventory
        COMMAND "${Python3_EXECUTABLE}" -m unittest test_localization_catalog_audit
            test_localization_lookup_audit test_localization_format_audit
        WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/../tools")

    add_executable(cm-screen-objects-world-checks ../Tests/area_guio/world.cpp)
    cm_adapter_world(screen_objects cm-screen-objects-world-checks)
    add_custom_target(cm-screen-objects-verification DEPENDS cm-area-checks cm-area-route-checks
        cm-guio-checks cm-guio-route-checks cm-screen-objects-world-checks cm-gui-utils-verification)

    set(CM_GUI_UTILS_REFERENCE "${CMAKE_BINARY_DIR}/gui_utils_reference.cpp")
    cm_adapter_reference(gui_utils "${CM_GUI_UTILS_REFERENCE}")
    add_executable(cm-gui-utils-checks ../Tests/gui_utils/component.cpp "${CM_GUI_UTILS_REFERENCE}")
    cm_adapter_checker(cm-gui-utils-checks)
    add_test(NAME gui_utils_equivalence COMMAND cm-gui-utils-checks)
    add_executable(cm-gui-utils-route-checks ../Tests/gui_utils/routes.cpp)
    cm_adapter_routes(gui_utils cm-gui-utils-route-checks)
    add_executable(cm-gui-utils-world-checks ../Tests/gui_utils/world.cpp)
    cm_adapter_world(gui_utils cm-gui-utils-world-checks)
    add_custom_target(cm-gui-utils-verification DEPENDS cm-gui-utils-checks cm-gui-utils-route-checks
        cm-gui-utils-world-checks cm-file-llist-verification)

    set(CM_TEAM_AWARD_REFERENCE "${CMAKE_BINARY_DIR}/team_award_reference.cpp")
    cm_adapter_reference(team_award "${CM_TEAM_AWARD_REFERENCE}")
    add_executable(cm-team-award-checks ../Tests/team_award/component.cpp "${CM_TEAM_AWARD_REFERENCE}")
    cm_adapter_checker(cm-team-award-checks)
    add_test(NAME team_award_equivalence COMMAND cm-team-award-checks)
    add_executable(cm-team-award-route-checks ../Tests/team_award/routes.cpp)
    cm_adapter_routes(team_award cm-team-award-route-checks)
    add_executable(cm-team-award-world-checks ../Tests/team_award/world.cpp)
    cm_adapter_world(team_award cm-team-award-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME team_award_league COMMAND cm-team-award-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME team_award_league_profile COMMAND cm-team-award-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(team_award_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-team-award-verification DEPENDS cm-team-award-checks cm-team-award-route-checks
        cm-team-award-world-checks)

    set(CM_AWARD_BASE_REFERENCE "${CMAKE_BINARY_DIR}/award_base_reference.cpp")
    cm_adapter_reference(award_base "${CM_AWARD_BASE_REFERENCE}")
    add_executable(cm-award-base-checks ../Tests/award_base/component.cpp "${CM_AWARD_BASE_REFERENCE}")
    cm_adapter_checker(cm-award-base-checks)
    add_test(NAME award_base_equivalence COMMAND cm-award-base-checks)
    add_executable(cm-award-base-route-checks ../Tests/award_base/routes.cpp)
    cm_adapter_routes(award_base cm-award-base-route-checks)
    add_executable(cm-award-base-world-checks ../Tests/award_base/world.cpp)
    cm_adapter_world(award_base cm-award-base-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME award_base_league COMMAND cm-award-base-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME award_base_league_profile COMMAND cm-award-base-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(award_base_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-award-base-verification DEPENDS cm-award-base-checks cm-award-base-route-checks
        cm-award-base-world-checks)

    set(CM_AWARD_SCREENS_REFERENCE "${CMAKE_BINARY_DIR}/award_screens_reference.cpp")
    cm_adapter_reference(award_screens "${CM_AWARD_SCREENS_REFERENCE}")
    add_executable(cm-award-screens-checks ../Tests/award_screens/component.cpp "${CM_AWARD_SCREENS_REFERENCE}")
    cm_adapter_checker(cm-award-screens-checks)
    add_test(NAME award_screens_equivalence COMMAND cm-award-screens-checks)
    add_executable(cm-award-screens-route-checks ../Tests/award_screens/routes.cpp)
    cm_adapter_routes(award_screens cm-award-screens-route-checks)
    add_executable(cm-award-screens-world-checks ../Tests/award_screens/world.cpp)
    cm_adapter_world(award_screens cm-award-screens-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME award_screens_league COMMAND cm-award-screens-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME award_screens_league_profile COMMAND cm-award-screens-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(award_screens_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-award-screens-verification DEPENDS cm-award-screens-checks cm-award-screens-route-checks
        cm-award-screens-world-checks)

    set(CM_TRANSFER_RULE_BASE_REFERENCE "${CMAKE_BINARY_DIR}/transfer_rule_base_reference.cpp")
    cm_adapter_reference(transfer_rule_base "${CM_TRANSFER_RULE_BASE_REFERENCE}")
    add_executable(cm-transfer-rule-base-checks ../Tests/transfer_rule_base/component.cpp "${CM_TRANSFER_RULE_BASE_REFERENCE}")
    cm_adapter_checker(cm-transfer-rule-base-checks)
    add_test(NAME transfer_rule_base_equivalence COMMAND cm-transfer-rule-base-checks)
    add_executable(cm-transfer-rule-base-route-checks ../Tests/transfer_rule_base/routes.cpp)
    cm_adapter_routes(transfer_rule_base cm-transfer-rule-base-route-checks)
    add_executable(cm-transfer-rule-base-world-checks ../Tests/transfer_rule_base/world.cpp)
    cm_adapter_world(transfer_rule_base cm-transfer-rule-base-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME transfer_rule_base_league COMMAND cm-transfer-rule-base-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME transfer_rule_base_league_profile COMMAND cm-transfer-rule-base-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(transfer_rule_base_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-transfer-rule-base-verification DEPENDS cm-transfer-rule-base-checks cm-transfer-rule-base-route-checks
        cm-transfer-rule-base-world-checks)

    set(CM_NATIONAL_TRANSFER_RULES_REFERENCE "${CMAKE_BINARY_DIR}/national_transfer_rules_reference.cpp")
    cm_adapter_reference(national_transfer_rules "${CM_NATIONAL_TRANSFER_RULES_REFERENCE}")
    add_executable(cm-national-transfer-rules-checks ../Tests/national_transfer_rules/component.cpp "${CM_NATIONAL_TRANSFER_RULES_REFERENCE}")
    cm_adapter_checker(cm-national-transfer-rules-checks)
    add_test(NAME national_transfer_rules_equivalence COMMAND cm-national-transfer-rules-checks)
    add_executable(cm-national-transfer-rules-route-checks ../Tests/national_transfer_rules/routes.cpp)
    cm_adapter_routes(national_transfer_rules cm-national-transfer-rules-route-checks)
    add_executable(cm-national-transfer-rules-world-checks ../Tests/national_transfer_rules/world.cpp)
    cm_adapter_world(national_transfer_rules cm-national-transfer-rules-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME national_transfer_rules_league COMMAND cm-national-transfer-rules-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME national_transfer_rules_league_profile COMMAND cm-national-transfer-rules-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(national_transfer_rules_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-national-transfer-rules-verification DEPENDS cm-national-transfer-rules-checks cm-national-transfer-rules-route-checks
        cm-national-transfer-rules-world-checks)

    set(CM_PLAYER_SEARCH_REFERENCE "${CMAKE_BINARY_DIR}/player_search_reference.cpp")
    cm_adapter_reference(player_search "${CM_PLAYER_SEARCH_REFERENCE}")
    add_executable(cm-player-search-checks ../Tests/player_search/component.cpp "${CM_PLAYER_SEARCH_REFERENCE}")
    cm_adapter_checker(cm-player-search-checks)
    add_test(NAME player_search_equivalence COMMAND cm-player-search-checks)
    add_executable(cm-player-search-route-checks ../Tests/player_search/routes.cpp)
    cm_adapter_routes(player_search cm-player-search-route-checks)
    add_executable(cm-player-search-world-checks ../Tests/player_search/world.cpp)
    cm_adapter_world(player_search cm-player-search-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME player_search_league COMMAND cm-player-search-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME player_search_league_profile COMMAND cm-player-search-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(player_search_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-player-search-verification DEPENDS cm-player-search-checks cm-player-search-route-checks
        cm-player-search-world-checks)

    set(CM_MENUBAR_REFERENCE "${CMAKE_BINARY_DIR}/menubar_reference.cpp")
    cm_adapter_reference(menubar "${CM_MENUBAR_REFERENCE}")
    add_executable(cm-menubar-checks ../Tests/menubar/component.cpp "${CM_MENUBAR_REFERENCE}")
    cm_adapter_checker(cm-menubar-checks)
    add_test(NAME menubar_equivalence COMMAND cm-menubar-checks)
    add_executable(cm-menubar-route-checks ../Tests/menubar/routes.cpp)
    cm_adapter_routes(menubar cm-menubar-route-checks)
    add_executable(cm-menubar-world-checks ../Tests/menubar/world.cpp)
    cm_adapter_world(menubar cm-menubar-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME menubar_league COMMAND cm-menubar-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME menubar_league_profile COMMAND cm-menubar-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        set_tests_properties(menubar_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-menubar-verification DEPENDS cm-menubar-checks cm-menubar-route-checks
        cm-menubar-world-checks)

    set(CM_TOURNAMENT_AWARDS_REFERENCE "${CMAKE_BINARY_DIR}/tournament_awards_reference.cpp")
    cm_adapter_reference(tournament_awards "${CM_TOURNAMENT_AWARDS_REFERENCE}")
    add_executable(cm-tournament-awards-checks ../Tests/tournament_awards/component.cpp "${CM_TOURNAMENT_AWARDS_REFERENCE}")
    cm_adapter_checker(cm-tournament-awards-checks)
    add_test(NAME tournament_awards_equivalence COMMAND cm-tournament-awards-checks)
    add_executable(cm-tournament-awards-route-checks ../Tests/tournament_awards/routes.cpp)
    cm_adapter_routes(tournament_awards cm-tournament-awards-route-checks)
    add_executable(cm-tournament-awards-world-checks ../Tests/tournament_awards/world.cpp)
    cm_adapter_world(tournament_awards cm-tournament-awards-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME tournament_awards_league COMMAND cm-tournament-awards-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME tournament_awards_league_profile COMMAND cm-tournament-awards-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(tournament_awards_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-tournament-awards-verification DEPENDS cm-tournament-awards-checks cm-tournament-awards-route-checks
        cm-tournament-awards-world-checks)

    set(CM_DOMESTIC_AWARDS_REFERENCE "${CMAKE_BINARY_DIR}/domestic_awards_reference.cpp")
    cm_adapter_reference(domestic_awards "${CM_DOMESTIC_AWARDS_REFERENCE}")
    add_executable(cm-domestic-awards-checks ../Tests/domestic_awards/component.cpp "${CM_DOMESTIC_AWARDS_REFERENCE}")
    cm_adapter_checker(cm-domestic-awards-checks)
    add_test(NAME domestic_awards_equivalence COMMAND cm-domestic-awards-checks)
    add_executable(cm-domestic-awards-route-checks ../Tests/domestic_awards/routes.cpp)
    cm_adapter_routes(domestic_awards cm-domestic-awards-route-checks)
    add_executable(cm-domestic-awards-world-checks ../Tests/domestic_awards/world.cpp)
    cm_adapter_world(domestic_awards cm-domestic-awards-world-checks)
    add_test(NAME domestic_awards_croatia_389 COMMAND cm-domestic-awards-checks --croatia)
    set_tests_properties(domestic_awards_croatia_389 PROPERTIES ENVIRONMENT "CM_COMPETITION_EDITION=cm0001_389")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
        add_test(NAME domestic_awards_croatia_world COMMAND cm-domestic-awards-world-checks
            "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --croatia)
        add_test(NAME domestic_awards_croatia_profile COMMAND cm-domestic-awards-world-checks
            "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --croatia)
        set_tests_properties(domestic_awards_croatia_world PROPERTIES ENVIRONMENT "CM_COMPETITION_EDITION=cm0001_389")
        set_tests_properties(domestic_awards_croatia_profile PROPERTIES
            ENVIRONMENT "CM_COMPETITION_EDITION=cm0001_389;CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME domestic_awards_league COMMAND cm-domestic-awards-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME domestic_awards_league_profile COMMAND cm-domestic-awards-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(domestic_awards_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-domestic-awards-verification DEPENDS cm-domestic-awards-checks cm-domestic-awards-route-checks
        cm-domestic-awards-world-checks)

    set(CM_PRESS_NEWS_REFERENCE "${CMAKE_BINARY_DIR}/press_news_reference.cpp")
    cm_adapter_reference(press_news "${CM_PRESS_NEWS_REFERENCE}")
    add_executable(cm-press-news-checks ../Tests/press_news/component.cpp "${CM_PRESS_NEWS_REFERENCE}")
    cm_adapter_checker(cm-press-news-checks)
    add_test(NAME press_news_equivalence COMMAND cm-press-news-checks)
    add_executable(cm-press-news-route-checks ../Tests/press_news/routes.cpp)
    cm_adapter_routes(press_news cm-press-news-route-checks)
    add_executable(cm-press-news-world-checks ../Tests/press_news/world.cpp)
    cm_adapter_world(press_news cm-press-news-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME press_news_league COMMAND cm-press-news-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME press_news_league_profile COMMAND cm-press-news-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(press_news_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-press-news-verification DEPENDS cm-press-news-checks cm-press-news-route-checks
        cm-press-news-world-checks)

    set(CM_STAFF_RECORDS_REFERENCE "${CMAKE_BINARY_DIR}/staff_records_reference.cpp")
    cm_adapter_reference(staff_records "${CM_STAFF_RECORDS_REFERENCE}")
    add_executable(cm-staff-records-checks ../Tests/staff_records/component.cpp "${CM_STAFF_RECORDS_REFERENCE}")
    cm_adapter_checker(cm-staff-records-checks)
    add_test(NAME staff_records_equivalence COMMAND cm-staff-records-checks)
    add_executable(cm-staff-records-route-checks ../Tests/staff_records/routes.cpp)
    cm_adapter_routes(staff_records cm-staff-records-route-checks)
    add_executable(cm-staff-records-world-checks ../Tests/staff_records/world.cpp)
    cm_adapter_world(staff_records cm-staff-records-world-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        add_test(NAME staff_records_league COMMAND cm-staff-records-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        add_test(NAME staff_records_league_profile COMMAND cm-staff-records-world-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --league)
        set_tests_properties(staff_records_league_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    endif()
    add_custom_target(cm-staff-records-verification DEPENDS cm-staff-records-checks cm-staff-records-route-checks
        cm-staff-records-world-checks)

    # Explicit play cases keep the original-versus-C++ comparisons above independent.
    add_test(NAME staff_records_play_edges COMMAND cm-staff-records-checks --play)
    set_tests_properties(staff_records_play_edges PROPERTIES ENVIRONMENT "CM_RULE_FIXES=1")
    add_executable(cm-discipline-fines-checks ../Tests/match/discipline_fines.cpp)
    cm_adapter_checker(cm-discipline-fines-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
        foreach(module IN ITEMS staff_records team_award tournament_awards domestic_awards)
            string(REPLACE "_" "-" target "${module}")
            add_test(NAME ${module}_play COMMAND cm-${target}-world-checks
                "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --play)
            set_tests_properties(${module}_play PROPERTIES ENVIRONMENT "CM_RULE_FIXES=1")
        endforeach()
        foreach(mode IN ITEMS original play)
            add_test(NAME discipline_fines_${mode} COMMAND cm-discipline-fines-checks
                "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --${mode})
        endforeach()
        set_tests_properties(discipline_fines_original PROPERTIES ENVIRONMENT "CM_RULE_FIXES=0")
        set_tests_properties(discipline_fines_play PROPERTIES ENVIRONMENT "CM_RULE_FIXES=1")
    endif()

    set(CM_YEAR_AWARD_REFERENCE "${CMAKE_BINARY_DIR}/year_award_reference.cpp")
    cm_adapter_reference(year_award "${CM_YEAR_AWARD_REFERENCE}")
    add_executable(cm-year-award-checks ../Tests/year_award/component.cpp "${CM_YEAR_AWARD_REFERENCE}")
    cm_adapter_checker(cm-year-award-checks)
    add_test(NAME year_award_equivalence COMMAND cm-year-award-checks)
    add_executable(cm-year-award-route-checks ../Tests/year_award/routes.cpp)
    cm_adapter_routes(year_award cm-year-award-route-checks)
    add_executable(cm-year-award-world-checks ../Tests/year_award/world.cpp)
    cm_adapter_world(year_award cm-year-award-world-checks)
    add_custom_target(cm-year-award-verification DEPENDS cm-year-award-checks cm-year-award-route-checks
        cm-year-award-world-checks)

    set(CM_MONTH_AWARD_REFERENCE "${CMAKE_BINARY_DIR}/month_award_reference.cpp")
    cm_adapter_reference(month_award "${CM_MONTH_AWARD_REFERENCE}")
    add_executable(cm-month-award-checks ../Tests/month_award/component.cpp "${CM_MONTH_AWARD_REFERENCE}")
    cm_adapter_checker(cm-month-award-checks)
    add_test(NAME month_award_equivalence COMMAND cm-month-award-checks)
    add_executable(cm-month-award-route-checks ../Tests/month_award/routes.cpp)
    cm_adapter_routes(month_award cm-month-award-route-checks)
    add_executable(cm-month-award-world-checks ../Tests/month_award/world.cpp)
    cm_adapter_world(month_award cm-month-award-world-checks)
    add_custom_target(cm-month-award-verification DEPENDS cm-month-award-checks cm-month-award-route-checks
        cm-month-award-world-checks)

    set(CM_MONTH_RATINGS_REFERENCE "${CMAKE_BINARY_DIR}/month_ratings_reference.cpp")
    cm_adapter_reference(month_ratings "${CM_MONTH_RATINGS_REFERENCE}")
    add_executable(cm-month-ratings-checks ../Tests/month_ratings/component.cpp "${CM_MONTH_RATINGS_REFERENCE}")
    cm_adapter_checker(cm-month-ratings-checks)
    add_test(NAME month_ratings_equivalence COMMAND cm-month-ratings-checks)
    add_executable(cm-month-ratings-route-checks ../Tests/month_ratings/routes.cpp)
    cm_adapter_routes(month_ratings cm-month-ratings-route-checks)
    add_executable(cm-month-ratings-world-checks ../Tests/month_ratings/world.cpp)
    cm_adapter_world(month_ratings cm-month-ratings-world-checks)
    add_custom_target(cm-month-ratings-verification DEPENDS cm-month-ratings-checks cm-month-ratings-route-checks
        cm-month-ratings-world-checks)

    set(CM_YEAR_RATINGS_REFERENCE "${CMAKE_BINARY_DIR}/year_ratings_reference.cpp")
    cm_adapter_reference(year_ratings "${CM_YEAR_RATINGS_REFERENCE}")
    add_executable(cm-year-ratings-checks ../Tests/year_ratings/component.cpp "${CM_YEAR_RATINGS_REFERENCE}")
    cm_adapter_checker(cm-year-ratings-checks)
    add_test(NAME year_ratings_equivalence COMMAND cm-year-ratings-checks)
    add_executable(cm-year-ratings-route-checks ../Tests/year_ratings/routes.cpp)
    cm_adapter_routes(year_ratings cm-year-ratings-route-checks)
    add_executable(cm-year-ratings-world-checks ../Tests/year_ratings/world.cpp)
    cm_adapter_world(year_ratings cm-year-ratings-world-checks)
    add_custom_target(cm-year-ratings-verification DEPENDS cm-year-ratings-checks cm-year-ratings-route-checks
        cm-year-ratings-world-checks)

    set(CM_FILE_LLIST_REFERENCE "${CMAKE_BINARY_DIR}/file_llist_reference.cpp")
    cm_adapter_reference(file_llist "${CM_FILE_LLIST_REFERENCE}")
    add_executable(cm-file-llist-checks ../Tests/file_llist/component.cpp "${CM_FILE_LLIST_REFERENCE}")
    cm_adapter_checker(cm-file-llist-checks)
    add_test(NAME file_llist_equivalence COMMAND cm-file-llist-checks)
    add_executable(cm-file-llist-route-checks ../Tests/file_llist/routes.cpp)
    cm_adapter_routes(file_llist cm-file-llist-route-checks)
    add_executable(cm-file-llist-world-checks ../Tests/file_llist/world.cpp)
    cm_adapter_world(file_llist cm-file-llist-world-checks)
    add_custom_target(cm-file-llist-verification DEPENDS cm-file-llist-checks cm-file-llist-route-checks
        cm-file-llist-world-checks cm-file-open-verification)

    set(CM_MATCH_ATTENDANCE_REFERENCE "${CMAKE_BINARY_DIR}/match_attendance_reference.cpp")
    cm_adapter_reference(match_attendance "${CM_MATCH_ATTENDANCE_REFERENCE}")
    add_executable(cm-match-attendance-checks ../Tests/match/attendance/component.cpp "${CM_MATCH_ATTENDANCE_REFERENCE}")
    cm_adapter_checker(cm-match-attendance-checks)
    add_test(NAME match_attendance_equivalence COMMAND cm-match-attendance-checks)
    add_executable(cm-match-attendance-travel-checks ../Tests/match/attendance/travel.cpp)
    cm_adapter_checker(cm-match-attendance-travel-checks)
    add_test(NAME match_attendance_travel_original COMMAND cm-match-attendance-travel-checks original)
    add_test(NAME match_attendance_travel_corrected COMMAND cm-match-attendance-travel-checks corrected)
    set_tests_properties(match_attendance_travel_original PROPERTIES ENVIRONMENT "CM_RULE_FIXES=0")
    set_tests_properties(match_attendance_travel_corrected PROPERTIES ENVIRONMENT "CM_RULE_FIXES=1")
    add_executable(cm-match-attendance-route-checks ../Tests/match/attendance/routes.cpp)
    cm_adapter_routes(match_attendance cm-match-attendance-route-checks)
    add_executable(cm-match-attendance-world-checks ../Tests/match/attendance/world.cpp)
    cm_adapter_world(match_attendance cm-match-attendance-world-checks)
    add_executable(cm-match-attendance-setup-checks ../Tests/match/attendance/setup.cpp)
    cm_adapter_checker(cm-match-attendance-setup-checks)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
        add_test(NAME match_attendance_setup COMMAND cm-match-attendance-setup-checks
            "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
    endif()
    add_custom_target(cm-match-attendance-verification DEPENDS cm-match-attendance-checks
        cm-match-attendance-route-checks cm-match-attendance-rule-checks cm-match-attendance-world-checks
        cm-match-attendance-setup-checks cm-match-attendance-travel-checks)

    set(CM_FIXTURE_FILTER_REFERENCE "${CMAKE_BINARY_DIR}/fixture_filter_reference.cpp")
    cm_adapter_reference(fixture_filter "${CM_FIXTURE_FILTER_REFERENCE}")
    add_executable(cm-fixture-filter-checks ../Tests/fixture_filter/component.cpp "${CM_FIXTURE_FILTER_REFERENCE}")
    cm_adapter_checker(cm-fixture-filter-checks)
    add_test(NAME fixture_filter_equivalence COMMAND cm-fixture-filter-checks)
    add_executable(cm-fixture-filter-route-checks ../Tests/fixture_filter/routes.cpp)
    cm_adapter_routes(fixture_filter cm-fixture-filter-route-checks)
    add_executable(cm-fixture-filter-world-checks ../Tests/fixture_filter/world.cpp)
    cm_adapter_world(fixture_filter cm-fixture-filter-world-checks)
    add_custom_target(cm-fixture-filter-verification DEPENDS cm-fixture-filter-checks
        cm-fixture-filter-route-checks cm-fixture-filter-rule-checks cm-fixture-filter-world-checks)
    set(CM_KEY_NATION_REFERENCE "${CMAKE_BINARY_DIR}/key_nation_reference.cpp")
    cm_adapter_reference(key_nation "${CM_KEY_NATION_REFERENCE}")
    add_executable(cm-key-nation-checks ../Tests/key_nation/component.cpp
        ../Tests/key_nation/lookups.cpp ../Tests/key_nation/dates.cpp ../Tests/key_nation/indices.cpp
        ../Tests/key_nation/defaults.cpp ../Tests/key_nation/seasons.cpp ../Tests/key_nation/lifetime.cpp
        ../Tests/key_nation/initials.cpp ../Tests/key_nation/order.cpp ../Tests/key_nation/options.cpp
        ../Tests/key_nation/bootstrap.cpp ../Tests/key_nation/setup.cpp "${CM_KEY_NATION_REFERENCE}")
    cm_adapter_checker(cm-key-nation-checks)
    add_test(NAME key_nation_equivalence COMMAND cm-key-nation-checks)
    set_tests_properties(key_nation_equivalence PROPERTIES TIMEOUT 120)
    add_executable(cm-key-nation-route-checks ../Tests/key_nation/routes.cpp)
    cm_adapter_routes(key_nation cm-key-nation-route-checks)
    add_executable(cm-key-nation-world-checks ../Tests/key_nation/world.cpp)
    cm_adapter_world(key_nation cm-key-nation-world-checks)
    add_custom_target(cm-key-nation-verification DEPENDS cm-key-nation-checks
        cm-key-nation-route-checks cm-key-nation-rule-checks cm-key-nation-world-checks)
    set(CM_SQUAD_MANAGER_REFERENCE "${CMAKE_BINARY_DIR}/squad_manager_reference.cpp")
    cm_adapter_reference(squad_manager "${CM_SQUAD_MANAGER_REFERENCE}")
    add_executable(cm-squad-manager-checks ../Tests/squad_manager/component.cpp
        ../Tests/squad_manager/storage.cpp ../Tests/squad_manager/archive.cpp ../Tests/squad_manager/numbers.cpp
        ../Tests/squad_manager/individual.cpp ../Tests/squad_manager/team.cpp
        ../Tests/squad_manager/season.cpp ../Tests/squad_manager/enrollment.cpp
        ../Tests/squad_manager/notifications.cpp ../Tests/squad_manager/captions.cpp "${CM_SQUAD_MANAGER_REFERENCE}")
    cm_adapter_checker(cm-squad-manager-checks)
    add_test(NAME squad_manager_equivalence COMMAND cm-squad-manager-checks)
    set_tests_properties(squad_manager_equivalence PROPERTIES TIMEOUT 120)
    add_executable(cm-squad-manager-route-checks ../Tests/squad_manager/routes.cpp)
    cm_adapter_routes(squad_manager cm-squad-manager-route-checks)
    add_executable(cm-squad-manager-world-checks ../Tests/squad_manager/world.cpp)
    cm_adapter_world(squad_manager cm-squad-manager-world-checks)
    add_custom_target(cm-squad-manager-verification DEPENDS cm-squad-manager-checks
        cm-squad-manager-route-checks cm-squad-manager-rule-checks cm-squad-manager-world-checks)

    set(CM_VIRTUAL_STAFF_REFERENCE "${CMAKE_BINARY_DIR}/virtual_staff_reference.cpp")
    cm_adapter_reference(virtual_staff "${CM_VIRTUAL_STAFF_REFERENCE}")
    add_executable(cm-virtual-staff-checks ../Tests/virtual_staff/component.cpp
        ../Tests/virtual_staff/selection.cpp ../Tests/virtual_staff/positions.cpp
        ../Tests/virtual_staff/lifetime.cpp ../Tests/virtual_staff/reservations.cpp
        ../Tests/virtual_staff/relocation.cpp ../Tests/virtual_staff/match_setup.cpp
        ../Tests/virtual_staff/clubs.cpp ../Tests/virtual_staff/match_release.cpp
        ../Tests/virtual_staff/assessment.cpp ../Tests/virtual_staff/fill.cpp
        ../Tests/virtual_staff/generation.cpp "${CM_VIRTUAL_STAFF_REFERENCE}")
    cm_adapter_checker(cm-virtual-staff-checks)
    add_test(NAME virtual_staff_equivalence COMMAND cm-virtual-staff-checks)
    set_tests_properties(virtual_staff_equivalence PROPERTIES TIMEOUT 120)
    add_executable(cm-virtual-staff-route-checks ../Tests/virtual_staff/routes.cpp)
    cm_adapter_routes(virtual_staff cm-virtual-staff-route-checks)
    add_executable(cm-virtual-staff-world-checks ../Tests/virtual_staff/world.cpp)
    cm_adapter_world(virtual_staff cm-virtual-staff-world-checks)
    add_custom_target(cm-virtual-staff-verification DEPENDS cm-virtual-staff-checks
        cm-virtual-staff-route-checks cm-virtual-staff-rule-checks cm-virtual-staff-world-checks)

    set(CM_RECORD_LIST_REFERENCE "${CMAKE_BINARY_DIR}/record_list_reference.cpp")
    cm_adapter_reference(record_list "${CM_RECORD_LIST_REFERENCE}")
    add_executable(cm-record-list-checks ../Tests/record_list/component.cpp
        ../Tests/record_list/insert.cpp ../Tests/record_list/erase.cpp ../Tests/record_list/assign.cpp
        "${CM_RECORD_LIST_REFERENCE}")
    cm_adapter_checker(cm-record-list-checks)
    add_test(NAME record_list_equivalence COMMAND cm-record-list-checks)
    set_tests_properties(record_list_equivalence PROPERTIES TIMEOUT 120)
    add_executable(cm-record-list-route-checks ../Tests/record_list/routes.cpp ../Tests/record_list/traversal.cpp)
    cm_adapter_routes(record_list cm-record-list-route-checks)
    add_executable(cm-record-list-flow-checks ../Tests/record_list/flow.cpp ../Tests/record_list/limits.cpp
        ../Tests/record_list/empty.cpp ../Tests/record_list/fixtures.cpp)
    cm_adapter_checker(cm-record-list-flow-checks)
    add_test(NAME record_list_flow COMMAND cm-record-list-flow-checks)
    set_tests_properties(record_list_flow PROPERTIES TIMEOUT 90)
    add_custom_target(cm-record-list-verification DEPENDS cm-record-list-checks cm-record-list-route-checks
        cm-record-list-flow-checks cm-record-list-rule-checks)

    set(CM_ZIPDIR_REFERENCE "${CMAKE_BINARY_DIR}/zipdir_reference.cpp")
    cm_adapter_reference(zipdir "${CM_ZIPDIR_REFERENCE}")
    add_executable(cm-zipdir-checks ../Tests/zipdir/component.cpp
        ../Tests/zipdir/open.cpp ../Tests/zipdir/close.cpp ../Tests/zipdir/read.cpp ../Tests/zipdir/write.cpp
        ../Tests/zipdir/position.cpp ../Tests/zipdir/catalog.cpp ../Tests/zipdir/names.cpp
        ../Tests/zipdir/transfer.cpp ../Tests/zipdir/directory.cpp "${CM_ZIPDIR_REFERENCE}")
    cm_adapter_checker(cm-zipdir-checks)
    add_test(NAME zipdir_equivalence COMMAND cm-zipdir-checks)
    set_tests_properties(zipdir_equivalence PROPERTIES TIMEOUT 180)
    add_executable(cm-zipdir-route-checks ../Tests/zipdir/routes.cpp)
    cm_adapter_routes(zipdir cm-zipdir-route-checks)
    add_executable(cm-zipdir-flow-checks ../Tests/zipdir/archive_flow.cpp)
    cm_adapter_checker(cm-zipdir-flow-checks)
    add_test(NAME zipdir_archive_flow COMMAND cm-zipdir-flow-checks)
    set_tests_properties(zipdir_archive_flow PROPERTIES TIMEOUT 90)
    add_custom_target(cm-zipdir-verification DEPENDS cm-zipdir-checks cm-zipdir-route-checks
        cm-zipdir-flow-checks cm-archive-rule-checks)

    set(CM_FORWARD_COPY_REFERENCE "${CMAKE_BINARY_DIR}/forward_copy_reference.cpp")
    cm_adapter_reference(forward_copy "${CM_FORWARD_COPY_REFERENCE}")
    add_executable(cm-forward-copy-checks ../Tests/compat/forward_copy/component.cpp "${CM_FORWARD_COPY_REFERENCE}")
    cm_adapter_checker(cm-forward-copy-checks)
    add_test(NAME forward_copy_equivalence COMMAND cm-forward-copy-checks)
    add_executable(cm-forward-copy-route-checks ../Tests/compat/forward_copy/routes.cpp)
    cm_adapter_routes(forward_copy cm-forward-copy-route-checks)

    set(CM_TRAINING_MANAGER_REFERENCE "${CMAKE_BINARY_DIR}/training_manager_reference.cpp")
    cm_adapter_reference(training_manager "${CM_TRAINING_MANAGER_REFERENCE}")
    add_executable(cm-training-manager-checks ../Tests/training/component.cpp
        ../Tests/training/selection.cpp ../Tests/training/positions.cpp ../Tests/training/editor.cpp
        ../Tests/training/attributes.cpp ../Tests/training/aptitude.cpp ../Tests/training/coaches.cpp
        ../Tests/training/storage.cpp ../Tests/training/daily.cpp "${CM_TRAINING_MANAGER_REFERENCE}")
    cm_adapter_checker(cm-training-manager-checks)
    add_test(NAME training_manager_equivalence COMMAND cm-training-manager-checks)
    set_tests_properties(training_manager_equivalence PROPERTIES TIMEOUT 180)
    add_executable(cm-training-route-checks ../Tests/training/routes.cpp ../Tests/training/boundaries.cpp)
    cm_adapter_routes(training_manager cm-training-route-checks)
    add_executable(cm-training-world-checks ../Tests/training/world.cpp ../Tests/training/world_storage.cpp)
    cm_adapter_world(training_manager cm-training-world-checks)
    add_custom_target(cm-training-manager-verification DEPENDS cm-training-manager-checks cm-training-route-checks
        cm-training-world-checks cm-training-rule-checks cm-original-route-checks cm-pooled-draw-checks cm-world-replay)

    set(CM_TRAINING_SCHEDULE_REFERENCE "${CMAKE_BINARY_DIR}/training_schedule_reference.cpp")
    cm_adapter_reference(training_schedule "${CM_TRAINING_SCHEDULE_REFERENCE}")
    add_executable(cm-training-schedule-checks ../Tests/training/schedule/component.cpp
        ../Tests/training/schedule/presets.cpp ../Tests/training/schedule/workload.cpp
        ../Tests/training/schedule/roster.cpp ../Tests/training/schedule/text.cpp
        ../Tests/training/schedule/storage.cpp "${CM_TRAINING_SCHEDULE_REFERENCE}")
    cm_adapter_checker(cm-training-schedule-checks)
    add_test(NAME training_schedule_equivalence COMMAND cm-training-schedule-checks)
    set_tests_properties(training_schedule_equivalence PROPERTIES TIMEOUT 180)
    add_executable(cm-training-schedule-route-checks ../Tests/training/schedule/routes.cpp)
    cm_adapter_routes(training_schedule cm-training-schedule-route-checks)
    add_executable(cm-training-schedule-world-checks ../Tests/training/schedule/world.cpp
        ../Tests/training/schedule/world_storage.cpp)
    cm_adapter_world(training_schedule cm-training-schedule-world-checks)
    add_custom_target(cm-training-schedule-verification DEPENDS cm-training-schedule-checks
        cm-training-schedule-rule-checks cm-training-schedule-route-checks cm-training-schedule-world-checks
        cm-original-route-checks cm-world-replay)

    set(CM_TRAINING_EDIT_SESSION_REFERENCE "${CMAKE_BINARY_DIR}/training_edit_session_reference.cpp")
    cm_adapter_reference(training_edit_session "${CM_TRAINING_EDIT_SESSION_REFERENCE}")
    add_executable(cm-training-edit-session-checks ../Tests/training/edit/component.cpp
        ../Tests/training/edit/session.cpp ../Tests/training/edit/roster.cpp
        ../Tests/training/edit/files.cpp ../Tests/training/edit/plans.cpp "${CM_TRAINING_EDIT_SESSION_REFERENCE}")
    cm_adapter_checker(cm-training-edit-session-checks)
    add_test(NAME training_edit_session_equivalence COMMAND cm-training-edit-session-checks)
    set_tests_properties(training_edit_session_equivalence PROPERTIES TIMEOUT 180)
    add_executable(cm-training-edit-session-route-checks ../Tests/training/edit/routes.cpp)
    cm_adapter_routes(training_edit_session cm-training-edit-session-route-checks)
    add_executable(cm-training-edit-session-world-checks ../Tests/training/edit/world.cpp
        ../Tests/training/edit/world_storage.cpp)
    cm_adapter_world(training_edit_session cm-training-edit-session-world-checks)
    add_custom_target(cm-training-edit-session-verification DEPENDS cm-training-edit-session-checks
        cm-training-edit-session-rule-checks cm-training-edit-session-route-checks cm-training-edit-session-world-checks
        cm-original-route-checks cm-world-replay)

    add_custom_target(cm-forward-copy-verification DEPENDS cm-forward-copy-checks cm-forward-copy-route-checks
        cm-training-edit-session-world-checks cm-original-route-checks cm-world-replay)

    set(CM_COMMENTARY_REFERENCE "${CMAKE_BINARY_DIR}/commentary_reference.cpp")
    add_custom_command(OUTPUT "${CM_COMMENTARY_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_commentary_reference.py"
            "${CM_ORACLE_DIR}" "${CM_COMMENTARY_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_commentary_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/isolated_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_event_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/turbo_pages.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/tactics_audit.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-commentary-checks ../Tests/match/commentary_equivalence.cpp "${CM_COMMENTARY_REFERENCE}")
    target_include_directories(cm-commentary-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
    target_link_libraries(cm-commentary-checks PRIVATE cm_aot)
    target_compile_options(cm-commentary-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_commentary_equivalence COMMAND cm-commentary-checks)
    set_tests_properties(match_commentary_equivalence PROPERTIES TIMEOUT 180)
    add_executable(cm-commentary-route-checks ../Tests/match/commentary_routes.cpp)
    target_include_directories(cm-commentary-route-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
    target_link_libraries(cm-commentary-route-checks PRIVATE cm_aot)
    target_compile_options(cm-commentary-route-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_commentary_routes COMMAND cm-commentary-route-checks)
    add_test(NAME match_commentary_profile COMMAND cm-commentary-route-checks --profile)
    set_tests_properties(match_commentary_routes match_commentary_profile PROPERTIES TIMEOUT 60)
    set_tests_properties(match_commentary_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")

    set(CM_MATCH_EVENT_REFERENCE "${CMAKE_BINARY_DIR}/match_event_reference.cpp")
    add_custom_command(OUTPUT "${CM_MATCH_EVENT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_event_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_EVENT_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_event_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_event_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-match-event-checks match_event_checks.cpp "${CM_MATCH_EVENT_REFERENCE}")
    # The instruction-level components are a third implementation for
    # comparisons and forced checkpoints. Only the C++ owners ship.
    target_sources(cm-match-event-checks PRIVATE
        match_event_actor_address.cpp match_event_side.cpp match_event_qualifier.cpp
        match_event_jitter.cpp match_event_transition.cpp match_event_actor_pair.cpp
        match_event_context_pair.cpp match_event_emit.cpp match_event_classification.cpp)
    target_include_directories(cm-match-event-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
    target_link_libraries(cm-match-event-checks PRIVATE cm_aot)
    target_compile_options(cm-match-event-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_event_component_equivalence COMMAND cm-match-event-checks
        "${CMAKE_BINARY_DIR}/match_event_coverage.txt")
    set_tests_properties(match_event_component_equivalence PROPERTIES TIMEOUT 180)
    add_test(NAME virtual_staff_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_virtual_staff_inventory.py")
    add_test(NAME officials_manager_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_officials_manager_inventory.py")
    add_test(NAME linked_text_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_linked_text_inventory.py")
    add_test(NAME record_utils_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_record_utils_inventory.py")
    add_test(NAME ruling_body_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_ruling_body_inventory.py")
    add_test(NAME stadium_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_stadium_inventory.py")
    add_test(NAME host_country_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_host_country_inventory.py")
    add_test(NAME file_open_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_file_open_inventory.py")
    add_test(NAME file_llist_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_file_llist_inventory.py")
    add_test(NAME gui_utils_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_gui_utils_inventory.py")
    add_test(NAME team_award_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_team_award_inventory.py")
    add_test(NAME award_base_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_award_base_inventory.py")
    add_test(NAME award_screens_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_award_screens_inventory.py")
    add_test(NAME transfer_rule_base_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_transfer_rule_base_inventory.py")
    add_test(NAME national_transfer_rules_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_national_transfer_rules_inventory.py")
    add_test(NAME player_search_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_player_search_inventory.py")
    add_test(NAME menubar_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_menubar_inventory.py")
    add_test(NAME tournament_awards_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_tournament_awards_inventory.py")
    add_test(NAME domestic_awards_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_domestic_awards_inventory.py")
    add_test(NAME press_news_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_press_news_inventory.py")
    add_test(NAME staff_records_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_staff_records_inventory.py")
    add_test(NAME year_award_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_year_award_inventory.py")
    add_test(NAME month_award_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_month_award_inventory.py")
    add_test(NAME month_ratings_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_month_ratings_inventory.py")
    add_test(NAME year_ratings_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_year_ratings_inventory.py")
    add_test(NAME area_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_area_inventory.py")
    add_test(NAME guio_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_guio_inventory.py")
    add_test(NAME langlib_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_langlib_inventory.py")
    add_test(NAME match_attendance_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_attendance_inventory.py")
    add_test(NAME fixture_filter_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_fixture_filter_inventory.py")
    add_test(NAME key_nation_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_key_nation_inventory.py")
    add_test(NAME squad_manager_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_squad_manager_inventory.py")
    add_test(NAME record_list_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_record_list_inventory.py")
    add_test(NAME zipdir_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_zipdir_inventory.py")
    add_test(NAME forward_copy_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_forward_copy_inventory.py")
    add_test(NAME training_edit_session_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_training_edit_session_inventory.py")
    add_test(NAME training_manager_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_training_manager_inventory.py")
    add_test(NAME training_schedule_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_training_schedule_inventory.py")
    set_tests_properties(officials_manager_inventory linked_text_inventory record_utils_inventory ruling_body_inventory stadium_inventory host_country_inventory file_open_inventory file_llist_inventory gui_utils_inventory year_ratings_inventory month_ratings_inventory month_award_inventory year_award_inventory team_award_inventory award_base_inventory award_screens_inventory transfer_rule_base_inventory national_transfer_rules_inventory player_search_inventory menubar_inventory tournament_awards_inventory domestic_awards_inventory press_news_inventory staff_records_inventory area_inventory guio_inventory langlib_inventory match_attendance_inventory fixture_filter_inventory key_nation_inventory squad_manager_inventory virtual_staff_inventory record_list_inventory zipdir_inventory forward_copy_inventory training_edit_session_inventory
        training_manager_inventory training_schedule_inventory PROPERTIES ENVIRONMENT "CM_ORACLE_DIR=${CM_ORACLE_DIR}")
    add_test(NAME match_event_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_event_audit.py")
    add_test(NAME match_event_inventory COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_event_inventory.py")
    add_executable(cm-commentary-world-checks ../Tests/match/commentary_world.cpp ../Tests/match/commentary_storage.cpp)
    target_link_libraries(cm-commentary-world-checks PRIVATE cm_aot)
    target_compile_options(cm-commentary-world-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_executable(cm-match-event-world-checks ../Tests/match/event_world.cpp)
    target_link_libraries(cm-match-event-world-checks PRIVATE cm_aot)
    target_compile_options(cm-match-event-world-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
        add_test(NAME match_commentary_world COMMAND cm-commentary-world-checks "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
        add_test(NAME match_commentary_storage COMMAND cm-commentary-world-checks
            "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot" --storage)
        add_test(NAME match_commentary_catalog COMMAND cm-commentary-world-checks
            "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot" --catalog)
        add_test(NAME match_event_world COMMAND cm-match-event-world-checks "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
    endif()

    set(CM_ACTOR_ENCOUNTER_REFERENCE "${CMAKE_BINARY_DIR}/actor_encounter_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_ENCOUNTER_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_encounter_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_ENCOUNTER_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_encounter_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_encounter_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-encounter-checks actor_encounter_checks.cpp "${CM_ACTOR_ENCOUNTER_REFERENCE}")
    target_link_libraries(cm-actor-encounter-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-encounter-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_encounter_component_equivalence COMMAND cm-actor-encounter-checks
        "${CMAKE_BINARY_DIR}/actor_encounter_coverage.txt")
    set_tests_properties(actor_encounter_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_MATCH_SELECTION_SUPPORT_REFERENCE "${CMAKE_BINARY_DIR}/match_selection_support_reference.cpp")
    add_custom_command(OUTPUT "${CM_MATCH_SELECTION_SUPPORT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_selection_support_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_SELECTION_SUPPORT_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_selection_support_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_selection_support_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-match-selection-support-checks match_selection_support_checks.cpp "${CM_MATCH_SELECTION_SUPPORT_REFERENCE}")
    target_link_libraries(cm-match-selection-support-checks PRIVATE cm_aot)
    target_compile_options(cm-match-selection-support-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_selection_support_component_equivalence COMMAND cm-match-selection-support-checks
        "${CMAKE_BINARY_DIR}/match_selection_support_coverage.txt")
    set_tests_properties(match_selection_support_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_MATCH_SELECTION_REFERENCE "${CMAKE_BINARY_DIR}/match_selection_reference.cpp")
    add_custom_command(OUTPUT "${CM_MATCH_SELECTION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_selection_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_SELECTION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_selection_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_selection_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-match-selection-checks match_selection_checks.cpp "${CM_MATCH_SELECTION_REFERENCE}")
    target_link_libraries(cm-match-selection-checks PRIVATE cm_aot)
    target_compile_options(cm-match-selection-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_selection_component_equivalence COMMAND cm-match-selection-checks
        "${CMAKE_BINARY_DIR}/match_selection_coverage.txt")
    set_tests_properties(match_selection_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_MATCH_TARGET_REFERENCE "${CMAKE_BINARY_DIR}/match_target_reference.cpp")
    add_custom_command(OUTPUT "${CM_MATCH_TARGET_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_target_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_TARGET_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_target_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_target_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-match-target-checks match_target_checks.cpp "${CM_MATCH_TARGET_REFERENCE}")
    target_link_libraries(cm-match-target-checks PRIVATE cm_aot)
    target_compile_options(cm-match-target-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_target_component_equivalence COMMAND cm-match-target-checks
        "${CMAKE_BINARY_DIR}/match_target_coverage.txt")
    set_tests_properties(match_target_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_RANGE_SAMPLING_REFERENCE "${CMAKE_BINARY_DIR}/range_sampling_reference.cpp")
    add_custom_command(OUTPUT "${CM_RANGE_SAMPLING_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_range_sampling_reference.py"
            "${CM_ORACLE_DIR}" "${CM_RANGE_SAMPLING_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_range_sampling_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/range_sampling_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-range-sampling-checks range_sampling_checks.cpp "${CM_RANGE_SAMPLING_REFERENCE}")
    target_link_libraries(cm-range-sampling-checks PRIVATE cm_aot)
    target_compile_options(cm-range-sampling-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME range_sampling_component_equivalence COMMAND cm-range-sampling-checks
        "${CMAKE_BINARY_DIR}/range_sampling_coverage.txt")
    set_tests_properties(range_sampling_component_equivalence PROPERTIES TIMEOUT 180)

    set(CM_MATCH_RANDOM_REFERENCE "${CMAKE_BINARY_DIR}/match_random_reference.cpp")
    add_custom_command(OUTPUT "${CM_MATCH_RANDOM_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_random_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_RANDOM_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_random_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_random_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-match-random-checks match_random_checks.cpp "${CM_MATCH_RANDOM_REFERENCE}")
    target_link_libraries(cm-match-random-checks PRIVATE cm_aot)
    target_compile_options(cm-match-random-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_random_component_equivalence COMMAND cm-match-random-checks)
    set(CM_MOVEMENT_CHOICE_REFERENCE "${CMAKE_BINARY_DIR}/movement_choice_reference.cpp")
    add_custom_command(OUTPUT "${CM_MOVEMENT_CHOICE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_movement_choice_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MOVEMENT_CHOICE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_movement_choice_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/movement_choice_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-movement-choice-checks movement_choice_checks.cpp "${CM_MOVEMENT_CHOICE_REFERENCE}")
    target_link_libraries(cm-movement-choice-checks PRIVATE cm_aot)
    target_compile_options(cm-movement-choice-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME movement_choice_component_equivalence COMMAND cm-movement-choice-checks)
    set(CM_TEAM_LINE_REFERENCE "${CMAKE_BINARY_DIR}/team_line_reference.cpp")
    add_custom_command(OUTPUT "${CM_TEAM_LINE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_team_line_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TEAM_LINE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_team_line_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/team_line_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-team-line-checks team_line_checks.cpp "${CM_TEAM_LINE_REFERENCE}")
    target_link_libraries(cm-team-line-checks PRIVATE cm_aot)
    target_compile_options(cm-team-line-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME team_line_component_equivalence COMMAND cm-team-line-checks)
    set(CM_ACTOR_ORDER_REFERENCE "${CMAKE_BINARY_DIR}/actor_order_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_ORDER_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_order_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_ORDER_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_order_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_order_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-order-checks actor_order_checks.cpp "${CM_ACTOR_ORDER_REFERENCE}")
    target_link_libraries(cm-actor-order-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-order-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_order_component_equivalence COMMAND cm-actor-order-checks)
    set(CM_PITCH_DISTANCE_REFERENCE "${CMAKE_BINARY_DIR}/pitch_distance_reference.cpp")
    add_custom_command(OUTPUT "${CM_PITCH_DISTANCE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_pitch_distance_reference.py"
            "${CM_ORACLE_DIR}" "${CM_PITCH_DISTANCE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_pitch_distance_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/pitch_distance_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-pitch-distance-checks pitch_distance_checks.cpp "${CM_PITCH_DISTANCE_REFERENCE}")
    target_link_libraries(cm-pitch-distance-checks PRIVATE cm_aot)
    target_compile_options(cm-pitch-distance-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME pitch_distance_component_equivalence COMMAND cm-pitch-distance-checks)
    set(CM_TEAM_SPATIAL_REFERENCE "${CMAKE_BINARY_DIR}/team_spatial_reference.cpp")
    add_custom_command(OUTPUT "${CM_TEAM_SPATIAL_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_team_spatial_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TEAM_SPATIAL_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_team_spatial_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/team_spatial_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-team-spatial-checks team_spatial_checks.cpp "${CM_TEAM_SPATIAL_REFERENCE}")
    target_link_libraries(cm-team-spatial-checks PRIVATE cm_aot)
    target_compile_options(cm-team-spatial-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME team_spatial_component_equivalence COMMAND cm-team-spatial-checks)
    set(CM_MATCH_DISCIPLINE_REFERENCE "${CMAKE_BINARY_DIR}/match_discipline_reference.cpp")
    add_custom_command(OUTPUT "${CM_MATCH_DISCIPLINE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_discipline_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DISCIPLINE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_discipline_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_discipline_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-match-discipline-checks match_discipline_checks.cpp "${CM_MATCH_DISCIPLINE_REFERENCE}")
    target_link_libraries(cm-match-discipline-checks PRIVATE cm_aot)
    target_compile_options(cm-match-discipline-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_discipline_component_equivalence COMMAND cm-match-discipline-checks)
    set(CM_ACTOR_MOTION_REFERENCE "${CMAKE_BINARY_DIR}/actor_motion_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_MOTION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_motion_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_MOTION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_motion_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_motion_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-motion-checks actor_motion_checks.cpp "${CM_ACTOR_MOTION_REFERENCE}")
    target_link_libraries(cm-actor-motion-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-motion-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_motion_component_equivalence COMMAND cm-actor-motion-checks)
    set(CM_PLAYER_MOVEMENT_REFERENCE "${CMAKE_BINARY_DIR}/player_movement_reference.cpp")
    add_custom_command(OUTPUT "${CM_PLAYER_MOVEMENT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_player_movement_reference.py"
            "${CM_ORACLE_DIR}" "${CM_PLAYER_MOVEMENT_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_player_movement_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/player_movement_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CM_ORACLE_DIR}/segment-1.bin"
        VERBATIM)
    set(CM_MOVEMENT_COMPONENT_DIR "${CMAKE_BINARY_DIR}/player-movement-components")
    set(CM_MOVEMENT_COMPONENT_REFERENCES
        "${CM_MOVEMENT_COMPONENT_DIR}/preparation-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/carrier-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/environment-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/interaction-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/contact-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/contact-outcome-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/contact-action-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/contact-followup-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/restart-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/possession-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/play-preparation-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/play-bias-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/kind17-contact-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/kind17-clear-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/kind18-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/repeated-contact-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/transfer-tail-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/noncarrier-reference.cpp"
        "${CM_MOVEMENT_COMPONENT_DIR}/whole-reference.cpp"
)
    add_custom_command(OUTPUT ${CM_MOVEMENT_COMPONENT_REFERENCES}
        "${CM_MOVEMENT_COMPONENT_DIR}/contact-action-table.hpp" "${CM_MOVEMENT_COMPONENT_DIR}/repeated-contact-tables.hpp"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_player_movement_component_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MOVEMENT_COMPONENT_DIR}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_player_movement_component_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_player_movement_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/player_movement_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json" "${CM_ORACLE_DIR}/segment-1.bin"
        VERBATIM)
    add_executable(cm-player-movement-checks player_movement_noncarrier_checks.cpp ${CM_MOVEMENT_COMPONENT_REFERENCES})
    target_include_directories(cm-player-movement-checks PRIVATE "${CM_MOVEMENT_COMPONENT_DIR}")
    target_link_libraries(cm-player-movement-checks PRIVATE cm_aot)
    target_compile_options(cm-player-movement-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME player_movement_component_equivalence COMMAND cm-player-movement-checks)
    add_executable(cm-player-movement-characterization player_movement_characterization.cpp "${CM_PLAYER_MOVEMENT_REFERENCE}")
    target_link_libraries(cm-player-movement-characterization PRIVATE cm_match_debugger_factory)
    target_compile_options(cm-player-movement-characterization PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_executable(cm-player-decision-checks player_decision_checks.cpp player_decision_test_trace.cpp "${CM_PLAYER_DECISION_REFERENCE}")
    target_link_libraries(cm-player-decision-checks PRIVATE cm_aot)
    target_compile_options(cm-player-decision-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME player_decision_component_equivalence COMMAND cm-player-decision-checks)
endif()
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(CM_SPATIAL_ROLE_REFERENCE "${CMAKE_BINARY_DIR}/spatial_role_reference.cpp")
    add_custom_command(OUTPUT "${CM_SPATIAL_ROLE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_spatial_role_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SPATIAL_ROLE_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_spatial_role_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/spatial_role_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-spatial-role-checks spatial_role_checks.cpp "${CM_SPATIAL_ROLE_REFERENCE}")
    target_link_libraries(cm-spatial-role-checks PRIVATE cm_aot)
    target_compile_options(cm-spatial-role-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME spatial_role_component_equivalence COMMAND cm-spatial-role-checks)
endif()
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(CM_ACTOR_CONSTRUCTION_REFERENCE "${CMAKE_BINARY_DIR}/actor_construction_reference.cpp")
    add_custom_command(OUTPUT "${CM_ACTOR_CONSTRUCTION_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_construction_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ACTOR_CONSTRUCTION_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_actor_construction_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/actor_construction_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-actor-construction-checks actor_construction_checks.cpp "${CM_ACTOR_CONSTRUCTION_REFERENCE}")
    target_link_libraries(cm-actor-construction-checks PRIVATE cm_aot)
    target_compile_options(cm-actor-construction-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME actor_construction_component_equivalence COMMAND cm-actor-construction-checks)
endif()
set(CM_MATCH_DEBUGGER_PROGRAM_DIR "${CM_ORACLE_DIR}" CACHE PATH "Original program segments packaged with the match debugger")
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(CM_MATCH_ACTOR_REFERENCE "${CMAKE_BINARY_DIR}/match_actor_reference.cpp")
    add_custom_command(OUTPUT "${CM_MATCH_ACTOR_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_actor_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_ACTOR_REFERENCE}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_actor_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_actor_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-match-actor-checks match_actor_checks.cpp "${CM_MATCH_ACTOR_REFERENCE}")
    target_link_libraries(cm-match-actor-checks PRIVATE cm_aot)
    target_compile_options(cm-match-actor-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_actor_component_equivalence COMMAND cm-match-actor-checks)
endif()
add_executable(cm-actor-construction-production-checks actor_construction_production_checks.cpp)
add_executable(cm-match-random-benchmark match_random_benchmark.cpp)
target_link_libraries(cm-match-random-benchmark PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-random-benchmark PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-contract-production-checks contract_production_checks.cpp)
target_link_libraries(cm-contract-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-contract-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-contract-terms-production-checks contract_terms_production_checks.cpp)
target_link_libraries(cm-contract-terms-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-contract-terms-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-ball-action-match-checks ball_action_match_checks.cpp)
target_link_libraries(cm-ball-action-match-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-ball-action-match-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-ball-action-production-checks ball_action_production_checks.cpp)
target_link_libraries(cm-ball-action-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-ball-action-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-player-movement-production-checks player_movement_production_checks.cpp)
target_link_libraries(cm-player-movement-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-player-movement-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-ball-action-transfer-checks ball_action_transfer_checks.cpp)
target_link_libraries(cm-ball-action-transfer-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-ball-action-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-player-movement-transfer-checks player_movement_transfer_checks.cpp)
target_link_libraries(cm-player-movement-transfer-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-player-movement-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-actor-motion-production-checks actor_motion_production_checks.cpp)
target_link_libraries(cm-actor-motion-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-motion-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-actor-motion-transfer-checks actor_motion_transfer_checks.cpp)
target_link_libraries(cm-actor-motion-transfer-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-motion-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-player-decision-production-checks player_decision_production_checks.cpp)
target_link_libraries(cm-player-decision-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-player-decision-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-player-decision-transfer-checks player_decision_transfer_checks.cpp)
target_link_libraries(cm-player-decision-transfer-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-player-decision-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
target_link_libraries(cm-actor-construction-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-construction-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-actor-construction-transfer-checks actor_construction_transfer_checks.cpp)
target_link_libraries(cm-actor-construction-transfer-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-construction-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_MATCH_DEBUGGER_PROGRAM_DIR}/program.json")
    foreach(resource IN ITEMS program.json segment-0.bin segment-1.bin segment-3.bin)
        set(resource_path "${CM_MATCH_DEBUGGER_PROGRAM_DIR}/${resource}")
        if(NOT EXISTS "${resource_path}")
            message(FATAL_ERROR "Missing debugger original program resource: ${resource}")
        endif()
        target_sources(cm-match-debugger PRIVATE "${resource_path}")
        set_source_files_properties("${resource_path}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources/OriginalProgram")
    endforeach()
endif()
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
set(CM_UTILITY_OBJECT_REFERENCE "${CMAKE_BINARY_DIR}/utility_object_reference.cpp")
add_custom_command(OUTPUT "${CM_UTILITY_OBJECT_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_utility_object_reference.py"
            "${CM_ORACLE_DIR}" "${CM_UTILITY_OBJECT_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_utility_object_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/utility_object_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-utility-object-reference OBJECT "${CM_UTILITY_OBJECT_REFERENCE}")
target_include_directories(cm-utility-object-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-utility-object-checks utility_object_checks.cpp)
target_sources(cm-utility-object-checks PRIVATE $<TARGET_OBJECTS:cm-utility-object-reference>)
target_link_libraries(cm-utility-object-checks PRIVATE cm_aot)
target_compile_options(cm-utility-object-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME utility_object_component_equivalence COMMAND cm-utility-object-checks)
set(CM_TREE_MUTATION_REFERENCE "${CMAKE_BINARY_DIR}/tree_mutation_reference.cpp")
add_custom_command(OUTPUT "${CM_TREE_MUTATION_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_tree_mutation_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TREE_MUTATION_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_tree_mutation_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/tree_mutation_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-tree-mutation-reference OBJECT "${CM_TREE_MUTATION_REFERENCE}")
target_include_directories(cm-tree-mutation-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-tree-mutation-checks tree_mutation_checks.cpp)
target_sources(cm-tree-mutation-checks PRIVATE $<TARGET_OBJECTS:cm-tree-mutation-reference>)
target_link_libraries(cm-tree-mutation-checks PRIVATE cm_aot)
target_compile_options(cm-tree-mutation-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME tree_mutation_component_equivalence COMMAND cm-tree-mutation-checks)
set(CM_AGGREGATE_OBJECT_REFERENCE "${CMAKE_BINARY_DIR}/aggregate_object_reference.cpp")
add_custom_command(OUTPUT "${CM_AGGREGATE_OBJECT_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_aggregate_object_reference.py"
            "${CM_ORACLE_DIR}" "${CM_AGGREGATE_OBJECT_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_aggregate_object_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/aggregate_object_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-aggregate-object-reference OBJECT "${CM_AGGREGATE_OBJECT_REFERENCE}")
target_include_directories(cm-aggregate-object-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-aggregate-object-checks aggregate_object_checks.cpp)
target_sources(cm-aggregate-object-checks PRIVATE $<TARGET_OBJECTS:cm-aggregate-object-reference>)
target_link_libraries(cm-aggregate-object-checks PRIVATE cm_aot)
target_compile_options(cm-aggregate-object-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME aggregate_object_component_equivalence COMMAND cm-aggregate-object-checks)
set(CM_RECORD_GROUP_REFERENCE "${CMAKE_BINARY_DIR}/record_group_reference.cpp")
add_custom_command(OUTPUT "${CM_RECORD_GROUP_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_record_group_reference.py"
            "${CM_ORACLE_DIR}" "${CM_RECORD_GROUP_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_record_group_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/record_group_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-record-group-reference OBJECT "${CM_RECORD_GROUP_REFERENCE}")
target_include_directories(cm-record-group-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-record-group-checks record_group_checks.cpp)
target_sources(cm-record-group-checks PRIVATE $<TARGET_OBJECTS:cm-record-group-reference>)
target_link_libraries(cm-record-group-checks PRIVATE cm_aot)
target_compile_options(cm-record-group-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME record_group_component_equivalence COMMAND cm-record-group-checks)
set(CM_RECORD_QUERY_REFERENCE "${CMAKE_BINARY_DIR}/record_query_reference.cpp")
add_custom_command(OUTPUT "${CM_RECORD_QUERY_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_record_query_reference.py"
            "${CM_ORACLE_DIR}" "${CM_RECORD_QUERY_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_record_query_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/record_query_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-record-query-reference OBJECT "${CM_RECORD_QUERY_REFERENCE}")
target_include_directories(cm-record-query-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-record-query-checks record_query_checks.cpp)
target_sources(cm-record-query-checks PRIVATE $<TARGET_OBJECTS:cm-record-query-reference>)
target_link_libraries(cm-record-query-checks PRIVATE cm_aot)
target_compile_options(cm-record-query-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME record_query_component_equivalence COMMAND cm-record-query-checks)
set(CM_RECORD_HISTORY_REFERENCE "${CMAKE_BINARY_DIR}/record_history_reference.cpp")
add_custom_command(OUTPUT "${CM_RECORD_HISTORY_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_record_history_reference.py"
            "${CM_ORACLE_DIR}" "${CM_RECORD_HISTORY_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_record_history_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/record_history_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-record-history-reference OBJECT "${CM_RECORD_HISTORY_REFERENCE}")
target_include_directories(cm-record-history-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-record-history-checks record_history_checks.cpp)
target_sources(cm-record-history-checks PRIVATE $<TARGET_OBJECTS:cm-record-history-reference>)
target_link_libraries(cm-record-history-checks PRIVATE cm_aot)
target_compile_options(cm-record-history-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME record_history_component_equivalence COMMAND cm-record-history-checks)
set(CM_MATCH_ENGINE_REFERENCE "${CMAKE_BINARY_DIR}/match_engine_reference.cpp")
add_custom_command(OUTPUT "${CM_MATCH_ENGINE_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_engine_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_ENGINE_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_match_engine_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/match_engine_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-match-engine-reference OBJECT "${CM_MATCH_ENGINE_REFERENCE}")
target_include_directories(cm-match-engine-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-match-engine-reference PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
foreach(CM_MATCH_CHECK IN ITEMS caller core)
    add_executable(cm-match-engine-${CM_MATCH_CHECK}-checks match_engine_${CM_MATCH_CHECK}_checks.cpp)
    target_sources(cm-match-engine-${CM_MATCH_CHECK}-checks PRIVATE $<TARGET_OBJECTS:cm-match-engine-reference>)
    target_link_libraries(cm-match-engine-${CM_MATCH_CHECK}-checks PRIVATE cm_aot)
    target_compile_options(cm-match-engine-${CM_MATCH_CHECK}-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME match_engine_${CM_MATCH_CHECK}_equivalence COMMAND cm-match-engine-${CM_MATCH_CHECK}-checks)
endforeach()
add_executable(cm-match-engine-live-checks match_engine_live_checks.cpp)
target_link_libraries(cm-match-engine-live-checks PRIVATE cm_aot)
target_compile_options(cm-match-engine-live-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugger-session-checks match_debugger_session_checks.cpp)
target_link_libraries(cm-match-debugger-session-checks PRIVATE cm_aot)
target_compile_options(cm-match-debugger-session-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugger-database-checks match_debugger_database_checks.cpp)
target_link_libraries(cm-match-debugger-database-checks PRIVATE cm_match_debugger_database)
target_compile_options(cm-match-debugger-database-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME match_debugger_database_structure COMMAND cm-match-debugger-database-checks)
set(CM_MATCH_DEBUGGER_GAME_DIR "" CACHE PATH "Read-only original game database for standalone debugger catalog checks")
if(EXISTS "${CM_MATCH_DEBUGGER_GAME_DIR}/Data/index.dam")
    add_test(NAME match_debugger_actual_database COMMAND cm-match-debugger-database-checks "${CM_MATCH_DEBUGGER_GAME_DIR}")
endif()
add_executable(cm-match-debugger-bootstrap-checks match_debugger_bootstrap_checks.cpp)
target_link_libraries(cm-match-debugger-bootstrap-checks PRIVATE cm_match_debugger_bootstrap)
target_compile_options(cm-match-debugger-bootstrap-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_MATCH_DEBUGGER_GAME_DIR}/Data/index.dam" AND EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME match_debugger_fresh_database_world COMMAND cm-match-debugger-bootstrap-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugger-bootstrap-checks")
endif()
add_executable(cm-match-debugger-factory-checks match_debugger_factory_checks.cpp)
target_link_libraries(cm-match-debugger-factory-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugger-factory-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugger-withdrawal-checks match_debugger_withdrawal_checks.cpp)
target_link_libraries(cm-match-debugger-withdrawal-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugger-withdrawal-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugger-goal-checks match_debugger_goal_checks.cpp)
target_link_libraries(cm-match-debugger-goal-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugger-goal-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugger-lineup-checks match_debugger_lineup_checks.cpp)
target_link_libraries(cm-match-debugger-lineup-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugger-lineup-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugger-lab-checks match_debugger_lab_checks.cpp)
target_link_libraries(cm-match-debugger-lab-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugger-lab-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugger-cards-checks match_debugger_cards_checks.cpp)
target_link_libraries(cm-match-debugger-cards-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugger-cards-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugging-injury-checks match_debugging_injury_checks.cpp)
add_executable(cm-debug-options-checks debug_options_checks.cpp)
add_executable(cm-debug-player-attributes-checks debug_player_attributes_checks.cpp)
target_link_libraries(cm-debug-player-attributes-checks PRIVATE cm_aot)
target_compile_options(cm-debug-player-attributes-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    add_test(NAME debugging_player_attributes COMMAND cm-debug-player-attributes-checks
        "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
endif()
target_link_libraries(cm-debug-options-checks PRIVATE cm_aot)
target_compile_options(cm-debug-options-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot" AND EXISTS "${CM_BENCHMARK_DIR}/ui/match-tactics/initial.snapshot")
    # The match-day snapshot supplies a real fixture queue for the fixture list.
    add_test(NAME debugging_options COMMAND cm-debug-options-checks "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot"
        "${CM_BENCHMARK_DIR}/ui/match-tactics/initial.snapshot")
elseif(EXISTS "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot")
    add_test(NAME debugging_options COMMAND cm-debug-options-checks "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot")
endif()
add_executable(cm-debug-move-player-checks debug_move_player_checks.cpp)
target_link_libraries(cm-debug-move-player-checks PRIVATE cm_aot)
target_compile_options(cm-debug-move-player-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
    add_test(NAME debug_move_player COMMAND cm-debug-move-player-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
endif()
add_executable(cm-best-xi-checks best_xi_checks.cpp)
add_executable(cm-national-callup-checks national_callup_checks.cpp)
target_link_libraries(cm-national-callup-checks PRIVATE cm_aot)
target_compile_options(cm-national-callup-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot")
    add_test(NAME national_callup COMMAND cm-national-callup-checks "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot")
endif()
add_executable(cm-debug-underdogs-checks debug_underdogs_checks.cpp)
target_link_libraries(cm-debug-underdogs-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-debug-underdogs-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-debug-match-results-checks debug_match_results_checks.cpp)
target_link_libraries(cm-debug-match-results-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-debug-match-results-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-debug-contract-checks debug_contract_checks.cpp)
add_executable(cm-debug-contract-date-checks debug_contract_date_checks.cpp)
target_compile_options(cm-debug-contract-date-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME debugging_contract_anniversary COMMAND cm-debug-contract-date-checks)
target_link_libraries(cm-debug-contract-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-debug-contract-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
target_link_libraries(cm-best-xi-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-best-xi-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    add_test(NAME lineup_loan_availability COMMAND cm-best-xi-checks --lineup-loans
        "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
endif()
target_link_libraries(cm-match-debugging-injury-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugging-injury-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-tactic-lab tactic_lab_main.cpp)
target_link_libraries(cm-tactic-lab PRIVATE cm_match_debugger_factory)
target_compile_options(cm-tactic-lab PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-debugger-completion-checks match_debugger_completion_checks.cpp)
target_link_libraries(cm-match-debugger-completion-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-debugger-completion-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_MATCH_DEBUGGER_GAME_DIR}/Data/index.dam" AND EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME match_debugger_actual_cards COMMAND cm-match-debugger-cards-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugger-cards-checks")
    set_tests_properties(match_debugger_actual_cards PROPERTIES TIMEOUT 180)
    add_test(NAME match_debugger_actual_completion COMMAND cm-match-debugger-completion-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugger-completion-checks")
    set_tests_properties(match_debugger_actual_completion PROPERTIES TIMEOUT 180)
    add_test(NAME match_debugger_lab COMMAND cm-match-debugger-lab-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugger-lab-checks")
    set_tests_properties(match_debugger_lab PROPERTIES TIMEOUT 180)
    add_test(NAME match_debugger_fresh_match_factory COMMAND cm-match-debugger-factory-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugger-factory-checks")
    add_test(NAME match_debugger_actual_withdrawal COMMAND cm-match-debugger-withdrawal-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugger-withdrawal-checks")
    add_test(NAME match_debugger_actual_goal COMMAND cm-match-debugger-goal-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugger-goal-checks")
    set_tests_properties(match_debugger_actual_goal PROPERTIES TIMEOUT 360)
    add_test(NAME match_debugging_injury_shortcuts COMMAND cm-match-debugging-injury-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugging-injury-checks")
    set_tests_properties(match_debugging_injury_shortcuts PROPERTIES TIMEOUT 360)
    add_test(NAME debugging_underdogs COMMAND cm-debug-underdogs-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debug-underdogs-checks")
    set_tests_properties(debugging_underdogs PROPERTIES TIMEOUT 360)
    add_test(NAME debugging_match_results COMMAND cm-debug-match-results-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debug-match-results-checks")
    if(EXISTS "${CM_BENCHMARK_DIR}/match/677/initial.snapshot")
        add_test(NAME debugging_club_results_fixture COMMAND cm-debug-match-results-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debug-club-results-checks"
            "${CM_BENCHMARK_DIR}/match/677/initial.snapshot")
        set_tests_properties(debugging_club_results_fixture PROPERTIES TIMEOUT 360)
    endif()
    set_tests_properties(debugging_match_results PROPERTIES TIMEOUT 360)
    add_test(NAME debugging_best_xi COMMAND cm-best-xi-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/best-xi-checks")
    set_tests_properties(debugging_best_xi PROPERTIES TIMEOUT 360)
    add_test(NAME debugging_contract_extension COMMAND cm-debug-contract-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debug-contract-checks")
    set_tests_properties(debugging_contract_extension PROPERTIES TIMEOUT 360)
    add_test(NAME match_debugger_actual_lineup COMMAND cm-match-debugger-lineup-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/debugger-lineup-checks")
    set_tests_properties(match_debugger_actual_lineup PROPERTIES TIMEOUT 360)
    if(TARGET cm-player-decision-characterization)
        add_test(NAME ball_action_actual_full_match COMMAND cm-ball-action-match-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/ball-action-match-checks")
        set_tests_properties(ball_action_actual_full_match PROPERTIES TIMEOUT 360)
        add_test(NAME ball_action_actual_production COMMAND cm-ball-action-production-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/ball-action-production-checks")
        add_test(NAME ball_action_original_profile COMMAND "${CMAKE_COMMAND}" -E env CM_AOT_MATCH_PC_PROFILE=1
            $<TARGET_FILE:cm-ball-action-production-checks> "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}"
            "${CMAKE_BINARY_DIR}/ball-action-profile-checks" "${CMAKE_BINARY_DIR}/ball-action-live-profile.snapshot")
        set_tests_properties(ball_action_actual_production PROPERTIES FIXTURES_SETUP BallActionLiveProfile TIMEOUT 240)
        set_tests_properties(ball_action_original_profile PROPERTIES FIXTURES_REQUIRED BallActionLiveProfile TIMEOUT 180)
        add_test(NAME ball_action_nonlocal_transfer COMMAND cm-ball-action-transfer-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/ball-action-transfer-checks")
        set_tests_properties(ball_action_nonlocal_transfer PROPERTIES TIMEOUT 180)
        add_test(NAME player_movement_actual_production COMMAND cm-player-movement-production-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/player-movement-production-checks")
        add_test(NAME player_movement_original_profile COMMAND "${CMAKE_COMMAND}" -E env CM_AOT_MATCH_PC_PROFILE=1
            $<TARGET_FILE:cm-player-movement-production-checks> "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}"
            "${CMAKE_BINARY_DIR}/player-movement-profile-checks" "${CMAKE_BINARY_DIR}/player-movement-live-profile.snapshot")
        set_tests_properties(player_movement_actual_production PROPERTIES FIXTURES_SETUP PlayerMovementLiveProfile TIMEOUT 240)
        set_tests_properties(player_movement_original_profile PROPERTIES FIXTURES_REQUIRED PlayerMovementLiveProfile TIMEOUT 180)
        add_test(NAME player_movement_nonlocal_transfer COMMAND cm-player-movement-transfer-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/player-movement-transfer-checks")
        set_tests_properties(player_movement_nonlocal_transfer PROPERTIES TIMEOUT 180)
        add_test(NAME actor_motion_actual_production COMMAND cm-actor-motion-production-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/actor-motion-production-checks")
        add_test(NAME actor_motion_original_profile COMMAND "${CMAKE_COMMAND}" -E env CM_AOT_MATCH_PC_PROFILE=1
            $<TARGET_FILE:cm-actor-motion-production-checks> "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}"
            "${CMAKE_BINARY_DIR}/actor-motion-profile-checks" "${CMAKE_BINARY_DIR}/actor-motion-live-profile.snapshot")
        set_tests_properties(actor_motion_actual_production PROPERTIES FIXTURES_SETUP ActorMotionLiveProfile TIMEOUT 180)
        set_tests_properties(actor_motion_original_profile PROPERTIES FIXTURES_REQUIRED ActorMotionLiveProfile TIMEOUT 180)
        add_test(NAME actor_motion_nonlocal_transfer COMMAND cm-actor-motion-transfer-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/actor-motion-transfer-checks")
        add_test(NAME player_movement_original_characterization COMMAND cm-player-movement-characterization
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/player-movement-characterization")
        set_tests_properties(player_movement_original_characterization PROPERTIES TIMEOUT 180)
        add_test(NAME player_decision_original_characterization COMMAND cm-player-decision-characterization
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/player-decision-characterization")
        set_tests_properties(player_decision_original_characterization PROPERTIES TIMEOUT 180)
        add_test(NAME player_decision_actual_production COMMAND cm-player-decision-production-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/player-decision-production-checks")
        add_test(NAME player_decision_original_profile COMMAND "${CMAKE_COMMAND}" -E env CM_AOT_MATCH_PC_PROFILE=1
            $<TARGET_FILE:cm-player-decision-production-checks> "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}"
            "${CMAKE_BINARY_DIR}/player-decision-profile-checks" "${CMAKE_BINARY_DIR}/player-decision-live-profile.snapshot")
        set_tests_properties(player_decision_actual_production PROPERTIES FIXTURES_SETUP PlayerDecisionLiveProfile TIMEOUT 180)
        set_tests_properties(player_decision_original_profile PROPERTIES FIXTURES_REQUIRED PlayerDecisionLiveProfile TIMEOUT 180)
        add_test(NAME player_decision_nonlocal_transfer COMMAND cm-player-decision-transfer-checks
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/player-decision-transfer-checks")
    endif()
    # Existing match state covers legacy compatibility without creating captures.
    set(CM_ACTOR_CONSTRUCTION_CAPTURE_ARGS)
    set(CM_ACTOR_CONSTRUCTION_PROFILE_ARGS "${CMAKE_BINARY_DIR}/actor-construction-live-profile.snapshot")
    if(EXISTS "${CM_BENCHMARK_DIR}/match/2262/initial.snapshot" AND EXISTS "${CM_BENCHMARK_DIR}/match/2262/match.txt")
        set(CM_ACTOR_CONSTRUCTION_CAPTURE_ARGS --capture "${CM_BENCHMARK_DIR}/match/2262")
        set(CM_ACTOR_CONSTRUCTION_PROFILE_ARGS ${CM_ACTOR_CONSTRUCTION_CAPTURE_ARGS})
    endif()
    add_test(NAME actor_construction_actual_production COMMAND cm-actor-construction-production-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/actor-construction-production-checks" ${CM_ACTOR_CONSTRUCTION_CAPTURE_ARGS})
    add_test(NAME actor_construction_original_profile COMMAND "${CMAKE_COMMAND}" -E env CM_AOT_MATCH_PC_PROFILE=1
        $<TARGET_FILE:cm-actor-construction-production-checks> "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}"
        "${CMAKE_BINARY_DIR}/actor-construction-profile-checks" ${CM_ACTOR_CONSTRUCTION_PROFILE_ARGS})
    set_tests_properties(actor_construction_actual_production PROPERTIES FIXTURES_SETUP ActorConstructionLiveProfile)
    set_tests_properties(actor_construction_original_profile PROPERTIES FIXTURES_REQUIRED ActorConstructionLiveProfile)
    add_test(NAME actor_construction_nonlocal_transfer COMMAND cm-actor-construction-transfer-checks
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}/actor-construction-transfer-checks" ${CM_ACTOR_CONSTRUCTION_CAPTURE_ARGS})
endif()
if(EXISTS "${CM_MATCH_DEBUGGER_GAME_DIR}/Data/index.dam" AND EXISTS "${CM_MATCH_DEBUGGER_PROGRAM_DIR}/program.json")
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME match_debugger_worker_protocol COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_match_debugger_worker.py"
        $<TARGET_FILE:cm-match-debugger> "${CM_MATCH_DEBUGGER_PROGRAM_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}"
        --private-root "${CMAKE_BINARY_DIR}/debugger-worker-checks")
    set_tests_properties(match_debugger_worker_protocol PROPERTIES TIMEOUT 360)
    add_test(NAME match_debugger_cards_protocol COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_match_debugger_cards.py"
        $<TARGET_FILE:cm-match-debugger> "${CM_MATCH_DEBUGGER_PROGRAM_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}")
    set_tests_properties(match_debugger_cards_protocol PROPERTIES TIMEOUT 180)
    add_test(NAME match_debugger_worker_completion COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_match_debugger_completion.py"
        $<TARGET_FILE:cm-match-debugger> "${CM_MATCH_DEBUGGER_PROGRAM_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}")
    set_tests_properties(match_debugger_worker_completion PROPERTIES TIMEOUT 180)
endif()
foreach(CM_MATCH_CHECK IN ITEMS production transfer)
    add_executable(cm-match-engine-${CM_MATCH_CHECK}-checks match_engine_${CM_MATCH_CHECK}_checks.cpp)
    target_link_libraries(cm-match-engine-${CM_MATCH_CHECK}-checks PRIVATE cm_aot)
    target_compile_options(cm-match-engine-${CM_MATCH_CHECK}-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
endforeach()
add_executable(cm-match-eng-tendency-checks match_eng_tendency_checks.cpp)
target_link_libraries(cm-match-eng-tendency-checks PRIVATE cm_aot)
target_compile_options(cm-match-eng-tendency-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME match_engine_tendency_kernel COMMAND cm-match-eng-tendency-checks)
add_executable(cm-match-phase-timing-checks match_phase_timing_checks.cpp match_phase_timing.cpp)
target_compile_options(cm-match-phase-timing-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME match_engine_phase_timing COMMAND cm-match-phase-timing-checks)
add_executable(cm-match-role-chain-checks match_role_chain_checks.cpp)
target_link_libraries(cm-match-role-chain-checks PRIVATE cm_aot)
target_compile_options(cm-match-role-chain-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME match_engine_role_chain COMMAND cm-match-role-chain-checks)
set(CM_MATCH_ENGINE_SNAPSHOT "" CACHE FILEPATH "Private initialized match-entry snapshot for focused engine checks")
if(EXISTS "${CM_MATCH_ENGINE_SNAPSHOT}")
    add_test(NAME match_engine_live_equivalence COMMAND cm-match-engine-live-checks "${CM_MATCH_ENGINE_SNAPSHOT}")
    add_test(NAME match_debugger_session COMMAND cm-match-debugger-session-checks "${CM_MATCH_ENGINE_SNAPSHOT}")
    add_test(NAME match_engine_production COMMAND cm-match-engine-production-checks "${CM_MATCH_ENGINE_SNAPSHOT}")
    add_test(NAME match_engine_original_profile COMMAND "${CMAKE_COMMAND}" -E env
        CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-match-engine-production-checks> "${CM_MATCH_ENGINE_SNAPSHOT}" --profile)
    add_test(NAME match_engine_nonlocal_transfer COMMAND cm-match-engine-transfer-checks "${CM_MATCH_ENGINE_SNAPSHOT}")
endif()
set(CM_ENGINE_INITIALIZATION_REFERENCE "${CMAKE_BINARY_DIR}/engine_initialization_reference.cpp")
add_custom_command(OUTPUT "${CM_ENGINE_INITIALIZATION_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_engine_initialization_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ENGINE_INITIALIZATION_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_engine_initialization_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/engine_initialization_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-engine-initialization-reference OBJECT "${CM_ENGINE_INITIALIZATION_REFERENCE}")
target_include_directories(cm-engine-initialization-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-engine-initialization-checks engine_initialization_checks.cpp)
target_sources(cm-engine-initialization-checks PRIVATE $<TARGET_OBJECTS:cm-engine-initialization-reference>)
target_link_libraries(cm-engine-initialization-checks PRIVATE cm_aot)
target_compile_options(cm-engine-initialization-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME engine_initialization_component_equivalence COMMAND cm-engine-initialization-checks)
add_executable(cm-engine-initialization-production-checks engine_initialization_production_checks.cpp engine_initialization_transfer_checks.cpp)
target_link_libraries(cm-engine-initialization-production-checks PRIVATE cm_aot)
target_compile_options(cm-engine-initialization-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
set(CM_ORIGINAL_APPLICATION_FILE "$ENV{HOME}/Library/Application Support/CM 01-02 Native/Game/CM 01-02"
    CACHE FILEPATH "Original application including its resource fork, read only by initialization fixtures")
if(TARGET cm-virtual-staff-verification)
    add_executable(cm-virtual-staff-production-checks ../Tests/virtual_staff/production.cpp
        ../Tests/virtual_staff/boundaries.cpp ../Tests/virtual_staff/template_search.cpp)
    cm_adapter_checker(cm-virtual-staff-production-checks)
    add_dependencies(cm-virtual-staff-verification cm-virtual-staff-production-checks)
    add_test(NAME virtual_staff_production COMMAND "${CMAKE_COMMAND}" -E env
        "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
        $<TARGET_FILE:cm-virtual-staff-production-checks> "${CM_ORACLE_DIR}")
    add_test(NAME virtual_staff_filtered_dialogs COMMAND "${CMAKE_COMMAND}" -E env
        "CM_GRAPH_CARBON_ONLY=0x1076ca50"
        $<TARGET_FILE:cm-virtual-staff-production-checks> "${CM_ORACLE_DIR}" --filtered-dialogs)
endif()
if(TARGET cm-record-list-verification)
    add_executable(cm-record-list-production-checks ../Tests/record_list/production.cpp)
    cm_adapter_checker(cm-record-list-production-checks)
    add_dependencies(cm-record-list-verification cm-record-list-production-checks)
    add_test(NAME record_list_production COMMAND "${CMAKE_COMMAND}" -E env
        "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
        $<TARGET_FILE:cm-record-list-production-checks> "${CM_ORACLE_DIR}")
    add_test(NAME record_list_filtered_dialogs COMMAND "${CMAKE_COMMAND}" -E env
        "CM_GRAPH_CARBON_ONLY=0x1076ca50"
        $<TARGET_FILE:cm-record-list-production-checks> --filtered-dialogs)
endif()
add_executable(cm-utility-object-production-checks utility_object_production_checks.cpp utility_object_transfer_checks.cpp)
target_link_libraries(cm-utility-object-production-checks PRIVATE cm_aot)
target_compile_options(cm-utility-object-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_utility_object_production COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-utility-object-production-checks> "${CM_ORACLE_DIR}")
add_test(NAME original_utility_object_profile COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-utility-object-production-checks> "${CM_ORACLE_DIR}" --profile)
add_test(NAME modern_utility_object_transfer COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-utility-object-production-checks> "${CM_ORACLE_DIR}" --transfer)
add_executable(cm-tree-mutation-production-checks tree_mutation_production_checks.cpp tree_mutation_transfer_checks.cpp)
target_link_libraries(cm-tree-mutation-production-checks PRIVATE cm_aot)
target_compile_options(cm-tree-mutation-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_tree_mutation_production COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-tree-mutation-production-checks> "${CM_ORACLE_DIR}")
add_test(NAME original_tree_mutation_profile COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-tree-mutation-production-checks> "${CM_ORACLE_DIR}" --profile)
add_test(NAME modern_tree_mutation_transfer COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-tree-mutation-production-checks> "${CM_ORACLE_DIR}" --transfer)
add_executable(cm-aggregate-object-production-checks aggregate_object_production_checks.cpp aggregate_object_transfer_checks.cpp)
target_link_libraries(cm-aggregate-object-production-checks PRIVATE cm_aot)
target_compile_options(cm-aggregate-object-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_aggregate_object_production COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-aggregate-object-production-checks> "${CM_ORACLE_DIR}")
add_test(NAME original_aggregate_object_profile COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-aggregate-object-production-checks> "${CM_ORACLE_DIR}" --profile)
add_test(NAME modern_aggregate_object_transfer COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-aggregate-object-production-checks> "${CM_ORACLE_DIR}" --transfer)
add_executable(cm-record-group-production-checks record_group_production_checks.cpp record_group_transfer_checks.cpp)
target_link_libraries(cm-record-group-production-checks PRIVATE cm_aot)
target_compile_options(cm-record-group-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_record_group_production COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-record-group-production-checks> "${CM_ORACLE_DIR}")
add_test(NAME original_record_group_profile COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-record-group-production-checks> "${CM_ORACLE_DIR}" --profile)
add_test(NAME modern_record_group_transfer COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-record-group-production-checks> "${CM_ORACLE_DIR}" --transfer)
add_executable(cm-record-query-production-checks record_query_production_checks.cpp record_query_transfer_checks.cpp)
target_link_libraries(cm-record-query-production-checks PRIVATE cm_aot)
target_compile_options(cm-record-query-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_record_query_production COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-record-query-production-checks> "${CM_ORACLE_DIR}")
add_test(NAME original_record_query_profile COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-record-query-production-checks> "${CM_ORACLE_DIR}" --profile)
add_test(NAME modern_record_query_transfer COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-record-query-production-checks> "${CM_ORACLE_DIR}" --transfer)
add_executable(cm-record-history-production-checks record_history_production_checks.cpp record_history_transfer_checks.cpp)
target_link_libraries(cm-record-history-production-checks PRIVATE cm_aot)
target_compile_options(cm-record-history-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_record_history_production COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-record-history-production-checks> "${CM_ORACLE_DIR}")
add_test(NAME original_record_history_profile COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-record-history-production-checks> "${CM_ORACLE_DIR}" --profile)
add_test(NAME modern_record_history_transfer COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-record-history-production-checks> "${CM_ORACLE_DIR}" --transfer)
add_test(NAME modern_engine_initialization_production COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-engine-initialization-production-checks> "${CM_ORACLE_DIR}")
add_test(NAME original_engine_initialization_profile COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-engine-initialization-production-checks> "${CM_ORACLE_DIR}" --profile)
add_test(NAME modern_engine_initialization_transfer COMMAND "${CMAKE_COMMAND}" -E env
    "CM_AOT_ORIGINAL_APPLICATION=${CM_ORIGINAL_APPLICATION_FILE}"
    $<TARGET_FILE:cm-engine-initialization-production-checks> "${CM_ORACLE_DIR}" --transfer)
set(CM_NATIVE_SERVICE_REFERENCE "${CMAKE_BINARY_DIR}/native_service_reference.cpp")
add_custom_command(OUTPUT "${CM_NATIVE_SERVICE_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_native_service_reference.py"
            "${CM_ORACLE_DIR}" "${CM_NATIVE_SERVICE_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_native_service_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/native_service_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-native-service-reference OBJECT "${CM_NATIVE_SERVICE_REFERENCE}")
target_include_directories(cm-native-service-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-native-service-checks native_service_checks.cpp)
target_sources(cm-native-service-checks PRIVATE $<TARGET_OBJECTS:cm-native-service-reference>)
target_link_libraries(cm-native-service-checks PRIVATE cm_aot)
target_compile_options(cm-native-service-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_service_component_equivalence COMMAND cm-native-service-checks)
add_test(NAME modern_native_service_production COMMAND cm-native-service-checks --production)
add_test(NAME original_native_service_profile COMMAND "${CMAKE_COMMAND}" -E env
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-native-service-checks> --profile)
add_executable(cm-native-service-transfer-checks native_service_transfer_checks.cpp)
target_link_libraries(cm-native-service-transfer-checks PRIVATE cm_aot)
target_compile_options(cm-native-service-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_native_service_transfer COMMAND cm-native-service-transfer-checks)
set(CM_IMPORT_DESCRIPTOR_REFERENCE "${CMAKE_BINARY_DIR}/import_descriptor_reference.cpp")
add_custom_command(OUTPUT "${CM_IMPORT_DESCRIPTOR_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_import_descriptor_reference.py"
            "${CM_ORACLE_DIR}" "${CM_IMPORT_DESCRIPTOR_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_import_descriptor_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/import_descriptor_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-import-descriptor-reference OBJECT "${CM_IMPORT_DESCRIPTOR_REFERENCE}")
target_include_directories(cm-import-descriptor-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-import-descriptor-checks import_descriptor_checks.cpp)
target_link_libraries(cm-import-descriptor-checks PRIVATE cm_aot)
target_sources(cm-import-descriptor-checks PRIVATE $<TARGET_OBJECTS:cm-import-descriptor-reference>)
target_compile_options(cm-import-descriptor-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME import_descriptor_component_equivalence COMMAND cm-import-descriptor-checks)
add_test(NAME modern_import_descriptor_production COMMAND cm-import-descriptor-checks --production)
add_test(NAME original_import_descriptor_profile COMMAND "${CMAKE_COMMAND}" -E env
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-import-descriptor-checks> --profile)
set(CM_TIME_RUNTIME_REFERENCE "${CMAKE_BINARY_DIR}/time_runtime_reference.cpp")
add_custom_command(OUTPUT "${CM_TIME_RUNTIME_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_time_runtime_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TIME_RUNTIME_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_time_runtime_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/time_runtime_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-time-runtime-reference OBJECT "${CM_TIME_RUNTIME_REFERENCE}")
target_include_directories(cm-time-runtime-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-time-runtime-checks time_runtime_checks.cpp)
target_link_libraries(cm-time-runtime-checks PRIVATE cm_aot)
target_sources(cm-time-runtime-checks PRIVATE $<TARGET_OBJECTS:cm-time-runtime-reference>)
add_test(NAME time_runtime_component_equivalence COMMAND cm-time-runtime-checks)
add_executable(cm-time-runtime-integration-checks time_runtime_integration_checks.cpp)
target_link_libraries(cm-time-runtime-integration-checks PRIVATE cm_aot)
target_sources(cm-time-runtime-integration-checks PRIVATE $<TARGET_OBJECTS:cm-time-runtime-reference>)
target_compile_options(cm-time-runtime-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
target_compile_options(cm-time-runtime-integration-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_time_runtime_production COMMAND cm-time-runtime-integration-checks)
add_test(NAME original_time_runtime_profile COMMAND "${CMAKE_COMMAND}" -E env
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-time-runtime-integration-checks> --profile)
add_executable(cm-time-runtime-transfer-checks time_runtime_transfer_checks.cpp)
target_link_libraries(cm-time-runtime-transfer-checks PRIVATE cm_aot)
target_compile_options(cm-time-runtime-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_time_runtime_transfer COMMAND cm-time-runtime-transfer-checks)
set(CM_STDLIB_CORE_REFERENCE "${CMAKE_BINARY_DIR}/stdlib_core_reference.cpp")
add_custom_command(OUTPUT "${CM_STDLIB_CORE_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_stdlib_core_reference.py"
            "${CM_ORACLE_DIR}" "${CM_STDLIB_CORE_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_stdlib_core_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/stdlib_core_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-stdlib-core-reference OBJECT "${CM_STDLIB_CORE_REFERENCE}")
target_include_directories(cm-stdlib-core-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(cm-stdlib-core-checks stdlib_core_checks.cpp)
target_link_libraries(cm-stdlib-core-checks PRIVATE cm_aot)
target_sources(cm-stdlib-core-checks PRIVATE $<TARGET_OBJECTS:cm-stdlib-core-reference>)
add_test(NAME stdlib_core_component_equivalence COMMAND cm-stdlib-core-checks)
add_executable(cm-stdlib-core-integration-checks stdlib_core_integration_checks.cpp)
target_link_libraries(cm-stdlib-core-integration-checks PRIVATE cm_aot)
target_sources(cm-stdlib-core-integration-checks PRIVATE $<TARGET_OBJECTS:cm-stdlib-core-reference>)
target_compile_options(cm-stdlib-core-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
target_compile_options(cm-stdlib-core-integration-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_stdlib_core_production COMMAND cm-stdlib-core-integration-checks)
add_test(NAME original_stdlib_core_profile COMMAND "${CMAKE_COMMAND}" -E env
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-stdlib-core-integration-checks> --profile)
add_executable(cm-stdlib-core-transfer-checks stdlib_core_transfer_checks.cpp)
target_link_libraries(cm-stdlib-core-transfer-checks PRIVATE cm_aot)
target_compile_options(cm-stdlib-core-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME modern_stdlib_core_transfer COMMAND cm-stdlib-core-transfer-checks)
set(CM_REGISTER_REFERENCE "${CMAKE_BINARY_DIR}/register_context_reference.cpp")
add_custom_command(OUTPUT "${CM_REGISTER_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_register_context_reference.py"
            "${CM_ORACLE_DIR}" "${CM_REGISTER_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_register_context_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/register_context_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-register-context-reference OBJECT "${CM_REGISTER_REFERENCE}")
target_include_directories(cm-register-context-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-register-context-reference PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-register-context-checks register_context_checks.cpp)
target_link_libraries(cm-register-context-checks PRIVATE cm_aot cm-register-context-reference)
target_compile_options(cm-register-context-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME register_context_component_equivalence COMMAND cm-register-context-checks)
add_executable(cm-register-context-integration-checks register_context_integration_checks.cpp)
target_link_libraries(cm-register-context-integration-checks PRIVATE cm_aot)
target_compile_options(cm-register-context-integration-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME modern_register_context_production COMMAND cm-register-context-integration-checks)
add_test(NAME original_register_context_pc_profile COMMAND "${CMAKE_COMMAND}" -E env
    CM_AOT_MATCH_PC_PROFILE=1 "$<TARGET_FILE:cm-register-context-integration-checks>" --profile)
add_executable(cm-register-context-transfer-checks register_context_transfer_checks.cpp)
target_link_libraries(cm-register-context-transfer-checks PRIVATE cm_aot)
target_compile_options(cm-register-context-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME modern_register_context_transfer COMMAND cm-register-context-transfer-checks)
set(CM_ARITHMETIC_REFERENCE "${CMAKE_BINARY_DIR}/compiler_arithmetic_reference.cpp")
add_custom_command(OUTPUT "${CM_ARITHMETIC_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_compiler_arithmetic_reference.py"
            "${CM_ORACLE_DIR}" "${CM_ARITHMETIC_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_compiler_arithmetic_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compiler_arithmetic_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/unsigned_division_audit.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-compiler-arithmetic-reference OBJECT "${CM_ARITHMETIC_REFERENCE}")
target_include_directories(cm-compiler-arithmetic-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-compiler-arithmetic-reference PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-compiler-arithmetic-checks compiler_arithmetic_checks.cpp)
target_link_libraries(cm-compiler-arithmetic-checks PRIVATE cm_aot cm-compiler-arithmetic-reference)
target_compile_options(cm-compiler-arithmetic-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME compiler_arithmetic_component_equivalence COMMAND cm-compiler-arithmetic-checks)
add_executable(cm-compiler-arithmetic-integration-checks compiler_arithmetic_integration_checks.cpp)
target_link_libraries(cm-compiler-arithmetic-integration-checks PRIVATE cm_aot)
target_compile_options(cm-compiler-arithmetic-integration-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME modern_compiler_arithmetic_production COMMAND cm-compiler-arithmetic-integration-checks)
add_test(NAME original_compiler_arithmetic_pc_profile COMMAND "${CMAKE_COMMAND}" -E env
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-compiler-arithmetic-integration-checks> --profile)
set(CM_CONTEXT_REFERENCE "${CMAKE_BINARY_DIR}/exception_context_reference.cpp")
add_custom_command(OUTPUT "${CM_CONTEXT_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exception_context_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTEXT_REFERENCE}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exception_context_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/vector_context_lowering.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/exception_runtime_audit.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-exception-context-reference OBJECT "${CM_CONTEXT_REFERENCE}")
target_include_directories(cm-exception-context-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-exception-context-reference PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-vector-context-checks vector_context_checks.cpp)
target_link_libraries(cm-vector-context-checks PRIVATE cm_aot cm-exception-context-reference)
target_compile_options(cm-vector-context-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-exception-frame-checks exception_frame_checks.cpp)
target_link_libraries(cm-exception-frame-checks PRIVATE cm_aot cm-exception-context-reference)
target_compile_options(cm-exception-frame-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-exception-cleanup-checks exception_cleanup_checks.cpp)
target_link_libraries(cm-exception-cleanup-checks PRIVATE cm_aot cm-exception-context-reference)
target_compile_options(cm-exception-cleanup-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-exception-matching-checks exception_matching_checks.cpp)
target_link_libraries(cm-exception-matching-checks PRIVATE cm_aot cm-exception-context-reference)
target_compile_options(cm-exception-matching-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
set(CM_SEARCH_REFERENCE "${CMAKE_BINARY_DIR}/exception_search_reference.cpp")
add_custom_command(OUTPUT "${CM_SEARCH_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exception_context_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SEARCH_REFERENCE}" --with-search
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exception_context_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/vector_context_lowering.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/exception_runtime_audit.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-exception-search-reference OBJECT "${CM_SEARCH_REFERENCE}")
target_include_directories(cm-exception-search-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-exception-search-reference PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-exception-search-checks exception_search_checks.cpp)
target_link_libraries(cm-exception-search-checks PRIVATE cm_aot cm-exception-search-reference)
target_compile_options(cm-exception-search-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
set(CM_TRANSFER_REFERENCE "${CMAKE_BINARY_DIR}/exception_transfer_reference.cpp")
add_custom_command(OUTPUT "${CM_TRANSFER_REFERENCE}"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exception_context_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TRANSFER_REFERENCE}" --with-search --with-transfers
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exception_context_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/vector_context_lowering.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/exception_runtime_audit.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
    VERBATIM)
add_library(cm-exception-transfer-reference OBJECT "${CM_TRANSFER_REFERENCE}")
target_include_directories(cm-exception-transfer-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-exception-transfer-reference PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-exception-transfer-checks exception_transfer_checks.cpp)
target_link_libraries(cm-exception-transfer-checks PRIVATE cm_aot cm-exception-transfer-reference)
target_compile_options(cm-exception-transfer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
foreach(CM_CAPTURE_MODE IN ITEMS capture scalar full)
    set(CM_CAPTURE_REFERENCE "${CMAKE_BINARY_DIR}/exception_${CM_CAPTURE_MODE}_reference.cpp")
    if(CM_CAPTURE_MODE STREQUAL "capture")
        set(CM_CAPTURE_ARGUMENTS --with-search --with-capture --with-transfers)
    elseif(CM_CAPTURE_MODE STREQUAL "scalar")
        set(CM_CAPTURE_ARGUMENTS --scalar-prefix)
    else()
        set(CM_CAPTURE_ARGUMENTS --complete --with-transfers)
    endif()
    add_custom_command(OUTPUT "${CM_CAPTURE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exception_context_reference.py"
                "${CM_ORACLE_DIR}" "${CM_CAPTURE_REFERENCE}" ${CM_CAPTURE_ARGUMENTS}
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_exception_context_reference.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/vector_context_lowering.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/local_temporaries.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/exception_runtime_audit.py"
                "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_library(cm-exception-${CM_CAPTURE_MODE}-reference OBJECT "${CM_CAPTURE_REFERENCE}")
    target_include_directories(cm-exception-${CM_CAPTURE_MODE}-reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(cm-exception-${CM_CAPTURE_MODE}-reference PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
endforeach()
target_link_libraries(cm-exception-transfer-checks PRIVATE cm-exception-capture-reference)
add_executable(cm-exception-capture-checks exception_capture_checks.cpp)
target_link_libraries(cm-exception-capture-checks PRIVATE cm_aot cm-exception-capture-reference cm-exception-scalar-reference)
target_compile_options(cm-exception-capture-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-exception-handler-checks exception_handler_checks.cpp)
target_link_libraries(cm-exception-handler-checks PRIVATE cm_aot cm-exception-full-reference)
target_compile_options(cm-exception-handler-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-exception-integration-checks exception_integration_checks.cpp)
target_link_libraries(cm-exception-integration-checks PRIVATE cm_aot)
target_compile_options(cm-exception-integration-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
endif()
# The kit's pure geometry (ui_kit.hpp) with the God Mode and club-picker layouts that sit on it; no guest.
add_executable(cm-ui-kit-checks ui_kit_checks.cpp debug_options_layout.cpp debug_club_picker_layout.cpp)
target_link_libraries(cm-ui-kit-checks PRIVATE cm_form_layout cm_yoga)
target_compile_options(cm-ui-kit-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME ui_kit_geometry COMMAND cm-ui-kit-checks)
add_executable(cm-presentation-checks presentation_checks.cpp presentation.cpp)
target_compile_options(cm-presentation-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_presentation_geometry COMMAND cm-presentation-checks)
add_executable(cm-adaptive-gui-checks adaptive_gui_checks.cpp)
# A career's competition overrides: the custom database file, the save member, the apply points (competition_overrides.hpp).
add_executable(cm-competition-overrides-checks competition_overrides_checks.cpp)
target_link_libraries(cm-competition-overrides-checks PRIVATE cm_aot)
target_compile_options(cm-competition-overrides-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    add_test(NAME competition_overrides COMMAND cm-competition-overrides-checks "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
else()
    add_test(NAME competition_overrides COMMAND cm-competition-overrides-checks)
endif()
add_executable(cm-database-seasons-checks database_seasons_checks.cpp)
target_link_libraries(cm-database-seasons-checks PRIVATE cm_aot)
target_compile_options(cm-database-seasons-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
    set(CM_CRO_CUP_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/croatian_cup_reference.cpp")
    add_custom_command(OUTPUT "${CM_CRO_CUP_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_croatian_cup_reference.py"
                "${CM_ORACLE_DIR}" "${CM_CRO_CUP_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_croatian_cup_reference.py"
                "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py" "${CMAKE_SOURCE_DIR}/../tools/croatian_cup_audit.py"
                "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json" VERBATIM)
    target_sources(cm-database-seasons-checks PRIVATE "${CM_CRO_CUP_REFERENCE}")
    target_compile_definitions(cm-database-seasons-checks PRIVATE CM_CROATIAN_CUP_REFERENCE=1)
    add_test(NAME croatian_cup_inventory COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/../tools/croatian_cup_audit.py" --export "${CM_ORACLE_DIR}"
        --production-page "${CM_GENERATED_DIR}/page_106bf.cpp")
endif()
# The season checks run in parallel: each works in its own temporary runtime
# (check_season_databases.py) and reads the game folder without writing to it.
add_test(NAME database_season_pack_validation COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_season_databases.py")
if(EXISTS "${CMAKE_SOURCE_DIR}/../.local/database-packs/si-3968/pack.json" AND EXISTS "${CM_MATCH_DEBUGGER_GAME_DIR}/Data/index.dam")
    if(EXISTS "${CMAKE_SOURCE_DIR}/../.local/database-packs/si-389/pack.json")
        add_test(NAME database_season_conversion_and_persistence COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}")
        set_tests_properties(database_season_conversion_and_persistence PROPERTIES TIMEOUT 180)
        foreach(pack 2000 2001 2002 missing)
            add_test(NAME setup_creation_${pack} COMMAND "${Python3_EXECUTABLE}"
                "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
                "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" --create-world "${pack}")
            set_tests_properties(setup_creation_${pack} PROPERTIES TIMEOUT 180 ENVIRONMENT "CM_SCREEN_MANAGER_ORIGINAL=1")
        endforeach()
        add_test(NAME database_season_2000_english_competitions COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" --english-2000)
        set_tests_properties(database_season_2000_english_competitions PROPERTIES TIMEOUT 90)
        # The new-game defaults (new_game_defaults.cpp) on: no Conference toggle for England, its flag forced.
        add_test(NAME database_season_new_game_defaults_layout COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}")
        set_tests_properties(database_season_new_game_defaults_layout PROPERTIES TIMEOUT 180 ENVIRONMENT "CM_NEW_GAME_DEFAULTS=1")
        add_test(NAME database_season_new_game_defaults_english COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" --english-2000)
        set_tests_properties(database_season_new_game_defaults_english PROPERTIES TIMEOUT 90 ENVIRONMENT "CM_NEW_GAME_DEFAULTS=1")
        add_test(NAME database_season_2000_croatian_first COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" --croatia-first-2000)
        set_tests_properties(database_season_2000_croatian_first PROPERTIES TIMEOUT 180)
        add_test(NAME database_season_2000_croatian_second COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" --croatia-second-2000)
        set_tests_properties(database_season_2000_croatian_second PROPERTIES TIMEOUT 180)
        add_test(NAME database_season_2000_croatian_cup COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" --croatia-cup-2000)
        set_tests_properties(database_season_2000_croatian_cup PROPERTIES TIMEOUT 180)
        add_test(NAME database_season_2002_croatian_super_cup COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
            "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" --croatia-super-cup)
        set_tests_properties(database_season_2002_croatian_super_cup PROPERTIES TIMEOUT 300)
    endif()
    add_test(NAME database_season_history_2002 COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-database-seasons-checks>"
        "${CM_ORACLE_DIR}" "${CM_MATCH_DEBUGGER_GAME_DIR}" --history-2002)
    set_tests_properties(database_season_history_2002 PROPERTIES TIMEOUT 180)
endif()
target_link_libraries(cm-adaptive-gui-checks PRIVATE cm_aot "-framework CoreGraphics")
target_compile_options(cm-adaptive-gui-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME adaptive_gui_memory COMMAND cm-adaptive-gui-checks)
add_test(NAME adaptive_gui_tactics_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
add_test(NAME adaptive_gui_roster_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --roster)
add_test(NAME adaptive_gui_roster_input COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --roster-input)
add_test(NAME adaptive_gui_club_tables_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --club-lists)
# The text-fit audit (adaptive_text_fit.hpp) must refuse labels cut by a narrowed cell.
add_test(NAME adaptive_gui_text_fit_mutant COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --club-lists)
set_tests_properties(adaptive_gui_text_fit_mutant PROPERTIES ENVIRONMENT "CM_TEXT_FIT_MUTANT=1" PASS_REGULAR_EXPRESSION "Labels the layout cuts:")
add_test(NAME adaptive_gui_player_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --player)
add_test(NAME adaptive_gui_player_tabs_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --player-tabs)
add_test(NAME adaptive_gui_player_injuries_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --player-injuries)
cm_add_sharded_test(NAME adaptive_gui_player_history_state TARGET cm-adaptive-gui-checks SHARDS 8 ARGS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --player-history)
add_test(NAME adaptive_gui_search_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --search)
add_test(NAME adaptive_gui_recruitment_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --recruitment)
add_test(NAME adaptive_gui_filter_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --filters)
add_test(NAME adaptive_gui_proposal_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --proposal)
add_test(NAME adaptive_gui_contract_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --contract)
add_test(NAME adaptive_gui_negotiation_dialog_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --negotiation-dialogs)
add_test(NAME adaptive_gui_transfer_status_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --transfer-status)
add_test(NAME adaptive_gui_previous_offers_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --previous-offers)
add_test(NAME adaptive_gui_message_screens_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --message-screens)
add_test(NAME adaptive_gui_board_confidence_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --board-confidence)
add_test(NAME adaptive_gui_manager_statistics_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --manager-statistics)
add_test(NAME adaptive_gui_world_rankings_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --world-rankings)
add_test(NAME adaptive_gui_uefa_coefficients_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --uefa-coefficients)
add_test(NAME adaptive_gui_hall_of_fame_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --hall-of-fame)
add_test(NAME adaptive_gui_manager_status_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --manager-status)
add_test(NAME adaptive_gui_job_information_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --job-information)
if(EXISTS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
    add_test(NAME holiday_digest_inbox COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --holiday-digest)
endif()
cm_add_sharded_test(NAME adaptive_gui_holiday_state TARGET cm-adaptive-gui-checks ARGS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --holiday)
add_test(NAME adaptive_gui_friendly_countries_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --friendly-countries)
add_test(NAME adaptive_gui_friendly_dates_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --friendly-dates)
add_test(NAME adaptive_gui_friendly_clubs_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --friendly-clubs)
add_test(NAME adaptive_gui_report_requests_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --report-requests)
add_test(NAME adaptive_gui_proposal_players_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --proposal-players)
add_test(NAME adaptive_gui_save_info_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --save-info)
add_test(NAME adaptive_gui_credits_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --credits)
add_test(NAME adaptive_gui_web_sites_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --web-sites)
add_test(NAME adaptive_gui_text_entry_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --text-entry)
add_test(NAME adaptive_gui_bid_rejection_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --bid-rejection)
add_test(NAME adaptive_gui_head_to_head_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --head-to-head)
add_test(NAME adaptive_gui_tabbed_pages_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --tabbed-pages)
add_test(NAME adaptive_gui_centered_dialog_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --centered-dialog)
add_test(NAME adaptive_gui_squad_numbers_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --squad-numbers)
add_test(NAME adaptive_gui_setup_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --setup)
# Keep the legacy screen manager's progress calls observable without a live cursor.
add_test(NAME setup_archive_writer COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --setup-writer)
set_tests_properties(setup_archive_writer PROPERTIES ENVIRONMENT "CM_SCREEN_MANAGER_ORIGINAL=1")
if(EXISTS "${CMAKE_SOURCE_DIR}/../.local/database-packs/si-3968/pack.json" AND EXISTS "${CM_MATCH_DEBUGGER_GAME_DIR}/Data/index.dam")
    add_test(NAME setup_archive_roundtrip COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/../tools/check_season_databases.py" "$<TARGET_FILE:cm-adaptive-gui-checks>"
        "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" "${CM_MATCH_DEBUGGER_GAME_DIR}" --setup-roundtrip)
    set_tests_properties(setup_archive_roundtrip PROPERTIES TIMEOUT 180 ENVIRONMENT "CM_SCREEN_MANAGER_ORIGINAL=1")
endif()
add_test(NAME adaptive_gui_team_selection COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --team-selection)
add_test(NAME adaptive_gui_club_confirmation COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --club-confirmation)
add_test(NAME adaptive_gui_invited_clubs_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --invited-clubs)
add_test(NAME adaptive_gui_awards_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --awards)
add_test(NAME adaptive_gui_disciplinary_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --disciplinary)
add_test(NAME adaptive_gui_news_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --news)
add_test(NAME adaptive_gui_finances_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --finances)
add_test(NAME adaptive_gui_club_info_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --club-info)
add_test(NAME adaptive_gui_chrome_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --chrome)
add_test(NAME adaptive_gui_next_match_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --next-match)
add_test(NAME adaptive_gui_league_standings_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --league-standings)
add_test(NAME adaptive_gui_group_stage_state COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_group_stage.py" $<TARGET_FILE:cm-adaptive-gui-checks> "${CM_BENCHMARK_DIR}/world/daily-sort/initial.snapshot" "${CM_BENCHMARK_DIR}/saves/All-Leagues-21Dec.sav")
add_test(NAME adaptive_gui_live_match_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/ui/live-kickoff/initial.snapshot" --live-match)
add_test(NAME adaptive_gui_archived_commentary_state COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_group_stage.py" $<TARGET_FILE:cm-adaptive-gui-checks> "${CM_BENCHMARK_DIR}/ui/match-tactics/initial.snapshot" "${CM_BENCHMARK_DIR}/saves/Perf-Pre-Match-10Feb.sav" --archived-commentary)
add_test(NAME adaptive_gui_knockout_rounds_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --knockout-rounds)
add_test(NAME adaptive_gui_competition_history_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --competition-history)
add_test(NAME adaptive_gui_competition_fixtures_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --competition-fixtures)
add_test(NAME adaptive_gui_competition_tabs_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --competition-tabs)
add_test(NAME adaptive_gui_daily_fixtures_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" --daily-fixtures)
add_test(NAME adaptive_gui_latest_scores_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --latest-scores)
add_test(NAME adaptive_gui_staff_profile_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --staff-profile)
add_test(NAME adaptive_gui_staff_pages_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --staff-pages)
add_test(NAME adaptive_gui_player_staff_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --player-staff)
add_test(NAME adaptive_gui_compare_players_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --compare-players)
add_test(NAME adaptive_gui_training_schedule_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --training-schedule)
add_test(NAME adaptive_gui_training_coaches_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --training-coaches)
add_test(NAME adaptive_gui_training_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --training)
add_test(NAME adaptive_gui_nations_and_clubs_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --nations-and-clubs)
add_test(NAME adaptive_gui_transfer_history_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --transfer-history)
add_test(NAME adaptive_gui_startup_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/ui/start-screen/initial.snapshot" --startup)
# Exercise adaptive layout over the original file grids. With the native
# file screens enabled the same opener builds the new saved-game browser,
# checked below both before a career and with a human manager.
set(CM_BROWSER_SNAPSHOT "${CM_BENCHMARK_DIR}/ui/game-load/initial.snapshot")
if(NOT EXISTS "${CM_BROWSER_SNAPSHOT}")
    set(CM_BROWSER_SNAPSHOT "${CM_BENCHMARK_DIR}/ui/start-screen/initial.snapshot")
endif()
add_test(NAME adaptive_gui_load_browser_state COMMAND cm-adaptive-gui-checks "${CM_BROWSER_SNAPSHOT}" --load-browser)
set_tests_properties(adaptive_gui_load_browser_state PROPERTIES ENVIRONMENT "CM_FILE_SCREENS_ORIGINAL=1")
add_test(NAME adaptive_gui_start_browser_state COMMAND cm-adaptive-gui-checks "${CM_BROWSER_SNAPSHOT}" --start-browser)
add_test(NAME adaptive_gui_save_browser_state COMMAND cm-adaptive-gui-checks "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --save-browser)
add_executable(cm-audio-checks audio_checks.cpp)
target_link_libraries(cm-audio-checks PRIVATE cm_audio)
target_compile_options(cm-audio-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_audio COMMAND cm-audio-checks)
add_executable(cm-sound-checks sound_checks.cpp)
target_link_libraries(cm-sound-checks PRIVATE cm_aot)
target_compile_options(cm-sound-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_bridges COMMAND cm-bridge-checks)
add_executable(cm-memory-checks memory_checks.cpp)
target_link_libraries(cm-memory-checks PRIVATE cm_aot)
target_compile_options(cm-memory-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_memory_bounds COMMAND cm-memory-checks)
add_executable(cm-stream-io-checks stream_io_checks.cpp)
target_link_libraries(cm-stream-io-checks PRIVATE cm_aot)
target_compile_options(cm-stream-io-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-stream-buffer-checks stream_buffer_checks.cpp)
target_link_libraries(cm-stream-buffer-checks PRIVATE cm_aot)
target_compile_options(cm-stream-buffer-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-allocator-equivalence-checks allocator_equivalence_checks.cpp)
target_link_libraries(cm-allocator-equivalence-checks PRIVATE cm_aot)
target_compile_options(cm-allocator-equivalence-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-allocator-checks allocator_checks.cpp)
target_link_libraries(cm-allocator-checks PRIVATE cm_aot)
target_compile_options(cm-allocator-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-floating-point-checks floating_point_checks.cpp)
target_link_libraries(cm-floating-point-checks PRIVATE cm_aot)
target_compile_options(cm-floating-point-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME original_float_conversion COMMAND cm-floating-point-checks)
add_executable(cm-decimal-checks decimal_checks.cpp decimal_input_checks.cpp)
target_link_libraries(cm-decimal-checks PRIVATE cm_aot)
target_compile_options(cm-decimal-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
if(EXISTS "${CM_ORACLE_DIR}/oracle.tsv")
    add_test(NAME original_routines COMMAND cm-aot-checks "${CM_ORACLE_DIR}" "${CM_ORACLE_DIR}/oracle.tsv")
    add_test(NAME original_sound_callbacks COMMAND cm-sound-checks "${CM_ORACLE_DIR}")
endif()
add_library(cm_resources STATIC resource_fork.cpp)
target_include_directories(cm_resources PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm_resources PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-resource-checks resource_checks.cpp)
target_link_libraries(cm-resource-checks PRIVATE cm_resources)
target_compile_options(cm-resource-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME resource_forks COMMAND cm-resource-checks)
add_executable(cm-platform-checks platform_checks.cpp)
target_link_libraries(cm-platform-checks PRIVATE cm_aot "-framework Carbon")
target_compile_options(cm-platform-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_filesystem COMMAND cm-platform-checks)
add_executable(cm-fork-io-checks fork_io_checks.cpp)
target_link_libraries(cm-fork-io-checks PRIVATE cm_aot)
target_compile_options(cm-fork-io-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-cpp-object-storage-checks cpp_object_storage_checks.cpp)
target_link_libraries(cm-cpp-object-storage-checks PRIVATE cm_aot)
target_compile_options(cm-cpp-object-storage-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-code-fragment-checks code_fragment_checks.cpp)
target_link_libraries(cm-code-fragment-checks PRIVATE cm_aot)
target_compile_options(cm-code-fragment-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-runtime-lifecycle-checks runtime_lifecycle_checks.cpp)
target_link_libraries(cm-runtime-lifecycle-checks PRIVATE cm_aot)
target_compile_options(cm-runtime-lifecycle-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-file-path-checks file_path_checks.cpp)
target_link_libraries(cm-file-path-checks PRIVATE cm_aot)
target_compile_options(cm-file-path-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-file-controller-checks file_controller_checks.cpp)
# The checker calls FSGetForkPosition and related functions directly.
# Shared-check builds do not propagate the runtime's private frameworks.
target_link_libraries(cm-file-controller-checks PRIVATE cm_aot "-framework CoreServices")
target_compile_options(cm-file-controller-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-file-reference-checks file_reference_checks.cpp)
target_link_libraries(cm-file-reference-checks PRIVATE cm_aot "-framework Carbon")
target_compile_options(cm-file-reference-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-resource-bridge-checks resource_bridge_checks.cpp)
target_link_libraries(cm-resource-bridge-checks PRIVATE cm_aot cm_resources)
target_compile_options(cm-resource-bridge-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-menu-checks menu_checks.cpp)
target_link_libraries(cm-menu-checks PRIVATE cm_ui cm_resources)
target_compile_options(cm-menu-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-printing-checks printing_checks.cpp)
target_link_libraries(cm-printing-checks PRIVATE cm_aot)
target_compile_options(cm-printing-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_printing COMMAND cm-printing-checks)
add_executable(cm-input-checks input_checks.mm)
target_link_libraries(cm-input-checks PRIVATE cm_ui)
target_compile_options(cm-input-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc)
add_test(NAME native_input_queue COMMAND cm-input-checks)
add_test(NAME validation_event_pointer COMMAND cm-input-checks --validation-pointer)
add_executable(cm-thread-host-checks thread_host_checks.mm)
target_link_libraries(cm-thread-host-checks PRIVATE cm_ui)
target_compile_options(cm-thread-host-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc)
add_test(NAME native_thread_host COMMAND cm-thread-host-checks)
add_test(NAME native_thread_host_ui COMMAND cm-thread-host-checks --appkit)
add_test(NAME native_thread_host_bootstrap COMMAND cm-thread-host-checks --bootstrap)
add_test(NAME native_ui_geometry COMMAND cm-thread-host-checks --geometry)
set_tests_properties(native_ui_geometry PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
set_tests_properties(native_thread_host PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
set_tests_properties(native_thread_host_ui PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
set_tests_properties(native_thread_host_bootstrap PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
add_executable(cm-callback-checks callback_checks.cpp)
target_link_libraries(cm-callback-checks PRIVATE cm_aot "-framework ApplicationServices")
target_compile_options(cm-callback-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_worker_fault COMMAND cm-callback-checks --worker-fault)
set_tests_properties(native_worker_fault PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
if(EXISTS "${CM_ORACLE_DIR}/oracle.tsv")
    add_test(NAME native_callbacks COMMAND cm-callback-checks "${CM_ORACLE_DIR}")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME native_worker_callbacks COMMAND cm-callback-checks --game-thread "${CM_ORACLE_DIR}")
    add_test(NAME native_worker_callback_abi COMMAND cm-callback-checks --game-thread --abi "${CM_ORACLE_DIR}")
    set_tests_properties(native_worker_callbacks PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)
endif()
add_executable(cm-event-checks event_checks.mm)
target_link_libraries(cm-event-checks PRIVATE cm_aot)
target_compile_options(cm-event-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc)
if(EXISTS "${CM_ORACLE_DIR}/oracle.tsv")
    add_test(NAME original_input_callbacks COMMAND cm-event-checks "${CM_ORACLE_DIR}")
endif()
add_executable(cm-background-checks background_checks.cpp)
target_link_libraries(cm-background-checks PRIVATE cm_aot)
target_compile_options(cm-background-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-background-selection-checks background_selection_checks.cpp)
target_link_libraries(cm-background-selection-checks PRIVATE cm_aot)
target_compile_options(cm-background-selection-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-floating-input-checks floating_input_checks.cpp)
target_link_libraries(cm-floating-input-checks PRIVATE cm_aot)
target_compile_options(cm-floating-input-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-formatted-output-checks formatted_output_checks.cpp)
target_link_libraries(cm-formatted-output-checks PRIVATE cm_aot)
target_compile_options(cm-formatted-output-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-character-conversion-checks character_conversion_checks.cpp)
target_link_libraries(cm-character-conversion-checks PRIVATE cm_aot)
target_compile_options(cm-character-conversion-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-formatted-input-checks formatted_input_checks.cpp)
target_link_libraries(cm-formatted-input-checks PRIVATE cm_aot)
target_compile_options(cm-formatted-input-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-integer-parsing-checks integer_parsing_checks.cpp)
target_link_libraries(cm-integer-parsing-checks PRIVATE cm_aot)
target_compile_options(cm-integer-parsing-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-memory-primitives-checks memory_primitives_checks.cpp)
target_link_libraries(cm-memory-primitives-checks PRIVATE cm_aot)
target_compile_options(cm-memory-primitives-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-string-core-checks string_core_checks.cpp)
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
    add_test(NAME utility_object_audit COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/../tools/test_utility_object_audit.py")
    add_test(NAME tree_mutation_audit COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/../tools/test_tree_mutation_audit.py")
    set_tests_properties(utility_object_audit tree_mutation_audit PROPERTIES ENVIRONMENT "CM_ORACLE_DIR=${CM_ORACLE_DIR}")
    add_test(NAME cpp_object_storage_audit COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/../tools/test_cpp_object_storage_audit.py")
    set_tests_properties(cpp_object_storage_audit PROPERTIES ENVIRONMENT "CM_ORACLE_DIR=${CM_ORACLE_DIR}")
    # Rebuild every stepped reference in one pass after a generator change.
    add_custom_target(cm-library-verification DEPENDS cm-library-route-checks)
    foreach(family IN ITEMS string_core formatted_output stream_buffer stream_io file_controller file_path allocator integer_parsing floating_input)
        string(REPLACE "_" "-" component "${family}")
        if(family STREQUAL "allocator")
            set(component "allocator-equivalence")
        endif()
        set(reference "${CMAKE_BINARY_DIR}/${family}_fault_reference.cpp")
        add_custom_command(OUTPUT "${reference}"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_fault_reference.py"
                "${family}" "${CM_ORACLE_DIR}" "${reference}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_fault_reference.py"
                "${CMAKE_CURRENT_SOURCE_DIR}/../tools/${family}_audit.py" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
                "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            VERBATIM)
        target_sources(cm-${component}-checks PRIVATE "${reference}")
        target_compile_definitions(cm-${component}-checks PRIVATE CM_INSTRUCTION_FAULT_REFERENCE)
        add_dependencies(cm-library-verification cm-${component}-checks)
        add_test(NAME ${family}_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/test_${family}_audit.py")
    endforeach()
endif()
target_link_libraries(cm-string-core-checks PRIVATE cm_aot)
target_compile_options(cm-string-core-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-collection-lookup-checks collection_lookup_checks.cpp)
target_link_libraries(cm-collection-lookup-checks PRIVATE cm_aot)
target_compile_options(cm-collection-lookup-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-network-platform-checks network_checks.cpp)
target_link_libraries(cm-network-platform-checks PRIVATE cm_aot)
target_compile_options(cm-network-platform-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-day-advance-checks day_advance_checks.cpp)
target_link_libraries(cm-day-advance-checks PRIVATE cm_aot)
target_compile_options(cm-day-advance-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-match-arithmetic-checks match_arithmetic_checks.cpp)
target_link_libraries(cm-match-arithmetic-checks PRIVATE cm_aot)
target_compile_options(cm-match-arithmetic-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_executable(cm-match-replay-checks match_replay_checks.cpp)
target_link_libraries(cm-match-replay-checks PRIVATE cm_aot)
target_compile_options(cm-match-replay-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME private_match_replay COMMAND cm-match-replay-checks)
add_executable(cm-match-scheduler-checks match_scheduler_checks.cpp)
target_link_libraries(cm-match-scheduler-checks PRIVATE cm_aot)
target_compile_options(cm-match-scheduler-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME original_match_scheduler COMMAND cm-match-scheduler-checks)
add_executable(cm-control-cursor-checks control_cursor_checks.cpp)
target_link_libraries(cm-control-cursor-checks PRIVATE cm_aot)
target_compile_options(cm-control-cursor-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME original_control_cursor COMMAND cm-control-cursor-checks)
add_executable(cm-unsigned-division-checks unsigned_division_checks.cpp)
target_link_libraries(cm-unsigned-division-checks PRIVATE cm_aot)
target_compile_options(cm-unsigned-division-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME original_unsigned_division COMMAND cm-unsigned-division-checks)
add_executable(cm-match-presentation-checks match_presentation_checks.cpp)
target_link_libraries(cm-match-presentation-checks PRIVATE cm_aot)
target_compile_options(cm-match-presentation-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME original_match_presentation COMMAND cm-match-presentation-checks)
add_executable(cm-find-screens-checks find_screens_checks.cpp)
target_link_libraries(cm-find-screens-checks PRIVATE cm_aot)
target_compile_options(cm-find-screens-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME original_find_screens_null_nation COMMAND cm-find-screens-checks)
add_executable(cm-staff-screens-fixups-checks staff_screens_fixups_checks.cpp)
target_link_libraries(cm-staff-screens-fixups-checks PRIVATE cm_aot)
target_compile_options(cm-staff-screens-fixups-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME original_staff_screens_ended_offer COMMAND cm-staff-screens-fixups-checks)
add_executable(cm-match-speed-checks match_speed_checks.cpp)
target_link_libraries(cm-match-speed-checks PRIVATE cm_aot)
target_compile_options(cm-match-speed-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_match_speed COMMAND cm-match-speed-checks)
add_executable(cm-native-record-field-checks native_record_fields_checks.cpp)
target_link_libraries(cm-native-record-field-checks PRIVATE cm_aot)
target_compile_options(cm-native-record-field-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_record_field_equivalence COMMAND cm-native-record-field-checks)
add_test(NAME original_record_field_profile COMMAND "${CMAKE_COMMAND}" -E env
    CM_AOT_MATCH_PC_PROFILE=1 $<TARGET_FILE:cm-native-record-field-checks> --profile)
add_executable(cm-native-sort8-checks native_sort8_checks.cpp)
target_link_libraries(cm-native-sort8-checks PRIVATE cm_aot)
target_compile_options(cm-native-sort8-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_sort8_equivalence COMMAND cm-native-sort8-checks)
# Compare the fused path's accounting with the original generated comparators
# normally owned by SHORTLIST_MANAGER.CPP and PLAYER_STATS.CPP.
# The fused sort is compared with the generated pair sort, instruction counts included,
# so the sort family runs its original here too.
set_tests_properties(native_sort8_equivalence PROPERTIES ENVIRONMENT "CM_SHORTLIST_MANAGER_ORIGINAL=1;CM_PLAYER_STATS_ORIGINAL=1;CM_QSORT4X_ORIGINAL=1")
add_test(NAME original_sort8_profile COMMAND "${CMAKE_COMMAND}" -E env
    CM_AOT_MATCH_PC_PROFILE=1 CM_QSORT4X_ORIGINAL=1 $<TARGET_FILE:cm-native-sort8-checks> --profile)
add_executable(cm-shutdown-checks shutdown_checks.cpp)
target_link_libraries(cm-shutdown-checks PRIVATE cm_probe_host)
target_compile_options(cm-shutdown-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
set(CM_GAME_DIR "" CACHE PATH "Verified original Mac game files for resource lifecycle checks")
if(TARGET cm-vector-context-checks)
    add_test(NAME original_vector_context_storage COMMAND cm-vector-context-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_exception_frame_equivalence COMMAND cm-exception-frame-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_exception_cleanup_equivalence COMMAND cm-exception-cleanup-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_exception_matching_equivalence COMMAND cm-exception-matching-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_exception_search_equivalence COMMAND cm-exception-search-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_exception_transfer_equivalence COMMAND cm-exception-transfer-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_exception_capture_equivalence COMMAND cm-exception-capture-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_exception_handler_equivalence COMMAND cm-exception-handler-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_exception_production_integration COMMAND cm-exception-integration-checks "${CM_ORACLE_DIR}")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME modern_rng_core_equivalence COMMAND cm-rng-core-checks "${CM_ORACLE_DIR}" "${CMAKE_BINARY_DIR}/rng-core-private")
    add_test(NAME modern_stream_io_equivalence COMMAND cm-stream-io-checks "${CM_ORACLE_DIR}")
    add_test(NAME native_fork_io COMMAND cm-fork-io-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_file_controller_equivalence COMMAND cm-file-controller-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_cpp_object_storage_equivalence COMMAND cm-cpp-object-storage-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_code_fragment_equivalence COMMAND cm-code-fragment-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_runtime_lifecycle_equivalence COMMAND cm-runtime-lifecycle-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_file_path_equivalence COMMAND cm-file-path-checks "${CM_ORACLE_DIR}")
    add_test(NAME native_file_references COMMAND cm-file-reference-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_stream_buffer_equivalence COMMAND cm-stream-buffer-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_allocator_equivalence COMMAND cm-allocator-equivalence-checks "${CM_ORACLE_DIR}")
    add_test(NAME original_allocator_replenishment COMMAND cm-allocator-checks "${CM_ORACLE_DIR}")
    add_test(NAME original_background_selection COMMAND cm-background-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_background_selection_equivalence COMMAND cm-background-selection-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_floating_input_equivalence COMMAND cm-floating-input-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_formatted_output_equivalence COMMAND cm-formatted-output-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_character_conversion_equivalence COMMAND cm-character-conversion-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_formatted_input_equivalence COMMAND cm-formatted-input-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_integer_parsing_equivalence COMMAND cm-integer-parsing-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_memory_primitives_equivalence COMMAND cm-memory-primitives-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_string_core_equivalence COMMAND cm-string-core-checks "${CM_ORACLE_DIR}")
    add_test(NAME modern_collection_lookup_equivalence COMMAND cm-collection-lookup-checks "${CM_ORACLE_DIR}")
    add_test(NAME original_decimal_formatting COMMAND cm-decimal-checks "${CM_ORACLE_DIR}")
    add_test(NAME original_network_unavailable COMMAND cm-network-platform-checks "${CM_ORACLE_DIR}")
    add_test(NAME private_season_transcript COMMAND cm-season-reference-checks "${CM_ORACLE_DIR}")
    add_test(NAME shortlist_links_insertion COMMAND cm-shortlist-links-insert-checks "${CM_ORACLE_DIR}")
    add_test(NAME original_competition_dispatch COMMAND cm-competition-dispatch-checks "${CM_ORACLE_DIR}")
    add_test(NAME original_day_advance_arithmetic COMMAND cm-day-advance-checks "${CM_ORACLE_DIR}")
    add_test(NAME original_match_arithmetic COMMAND cm-match-arithmetic-checks "${CM_ORACLE_DIR}")
    if(EXISTS "${CM_GAME_DIR}/CM 01-02")
        add_test(NAME original_application_shutdown COMMAND cm-shutdown-checks "${CM_ORACLE_DIR}" "${CM_GAME_DIR}")
    endif()
endif()

add_executable(cm-list-search-checks list_search_checks.cpp)
target_link_libraries(cm-list-search-checks PRIVATE cm_aot)
target_compile_options(cm-list-search-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
if(CM_ORACLE_DIR)
    add_test(NAME list_search_equivalence COMMAND cm-list-search-checks "${CM_ORACLE_DIR}")
endif()
add_executable(cm-automation-checks automation_checks.cpp)
target_link_libraries(cm-automation-checks PRIVATE cm_aot)
target_compile_options(cm-automation-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_automation_channel COMMAND cm-automation-checks)
# Opaque save IO timing only; this standalone tool never loads a career.
add_executable(cm-save-io-benchmark save_io_benchmark.cpp data_forks.cpp quick_save_transaction.cpp)
target_link_libraries(cm-save-io-benchmark PRIVATE "-framework CoreServices")
target_compile_options(cm-save-io-benchmark PRIVATE -Wall -Wextra -Werror -Wpedantic)

add_executable(cm-quick-save-checks quick_save_checks.cpp)
target_compile_options(cm-quick-save-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME native_quick_save_destination COMMAND cm-quick-save-checks)
add_executable(cm-direct-command-checks direct_command_checks.cpp)
target_link_libraries(cm-direct-command-checks PRIVATE cm_aot)
target_compile_options(cm-direct-command-checks PRIVATE -Wall -Wextra -Werror -Wpedantic)
if(CM_ORACLE_DIR)
    add_test(NAME native_direct_commands COMMAND cm-direct-command-checks "${CM_ORACLE_DIR}")
endif()

add_executable(cm-presentation-frame-checks presentation_frame_checks.mm)
target_link_libraries(cm-presentation-frame-checks PRIVATE cm_ui "-framework ImageIO")
target_compile_options(cm-presentation-frame-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc)
add_test(NAME native_presentation_frames COMMAND cm-presentation-frame-checks)
set_tests_properties(native_presentation_frames PROPERTIES TIMEOUT 30 RUN_SERIAL TRUE)

add_executable(cm-presentation-ui-checks presentation_ui_checks.mm)
target_link_libraries(cm-presentation-ui-checks PRIVATE cm_ui)
target_compile_options(cm-presentation-ui-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc)
add_test(NAME native_presentation_ui COMMAND cm-presentation-ui-checks)
add_test(NAME native_best_xi_menu COMMAND cm-presentation-ui-checks --best-xi-menu)

add_executable(cm-native-drawing-checks native_drawing_checks.mm)
target_link_libraries(cm-native-drawing-checks PRIVATE cm_aot "-framework CoreGraphics")
target_compile_options(cm-native-drawing-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -fobjc-arc)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME native_vector_drawing COMMAND cm-native-drawing-checks "${CM_ORACLE_DIR}")
endif()

add_executable(cm-contract-review-production-checks contract_review_production_checks.cpp)
target_link_libraries(cm-contract-review-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-contract-review-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-transfer-offer-production-checks transfer_offer_production_checks.cpp)
target_link_libraries(cm-transfer-offer-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-transfer-offer-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-club-shortlist-storage-production-checks club_shortlist_storage_production_checks.cpp)
target_link_libraries(cm-club-shortlist-storage-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-club-shortlist-storage-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-shortlist-category-production-checks shortlist_category_production_checks.cpp)
target_link_libraries(cm-shortlist-category-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-shortlist-category-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-shortlist-links-production-checks shortlist_links_production_checks.cpp)
target_link_libraries(cm-shortlist-links-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-shortlist-links-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-shortlist-recruitment-production-checks shortlist_recruitment_production_checks.cpp)
target_link_libraries(cm-shortlist-recruitment-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-shortlist-recruitment-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-shortlist-assessment-production-checks shortlist_assessment_production_checks.cpp)
target_link_libraries(cm-shortlist-assessment-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-shortlist-assessment-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-shortlist-quotation-production-checks shortlist_quotation_production_checks.cpp)
target_link_libraries(cm-shortlist-quotation-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-shortlist-quotation-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-shortlist-policy-production-checks shortlist_policy_production_checks.cpp)
target_link_libraries(cm-shortlist-policy-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-shortlist-policy-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-profile-qualification-production-checks profile_qualification_production_checks.cpp)
target_link_libraries(cm-profile-qualification-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-profile-qualification-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-contract-draft-production-checks contract_draft_production_checks.cpp)
target_link_libraries(cm-contract-draft-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-contract-draft-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-money-presentation-production-checks money_presentation_production_checks.cpp)
target_link_libraries(cm-money-presentation-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-money-presentation-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-preferences-ui-production-checks preferences_ui_production_checks.cpp)
target_link_libraries(cm-preferences-ui-production-checks PRIVATE cm_match_debugger_factory)
target_include_directories(cm-preferences-ui-production-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_compile_options(cm-preferences-ui-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite" AND EXISTS "${CM_ORACLE_DIR}/program.json")
    # The ordered memory comparison includes each instruction address. Link
    # stepped reference pages into this checker only, ahead of the archive.
    set(CM_PREFERENCES_UI_PAGES "${CMAKE_BINARY_DIR}/preferences_ui_reference.cpp")
    add_custom_command(OUTPUT "${CM_PREFERENCES_UI_PAGES}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_preferences_ui_reference.py"
            "${CM_ORACLE_DIR}" "${CM_PREFERENCES_UI_PAGES}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/../tools/make_preferences_ui_reference.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/preferences_actions_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/setup_start_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/preferences_screen_audit.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-preferences-ui-production-checks PRIVATE "${CM_PREFERENCES_UI_PAGES}")
    if(EXISTS "${CM_MATCH_DEBUGGER_GAME_DIR}/Data/index.dam")
        add_test(NAME preferences_ui_fresh_world COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/../tools/check_preferences_ui.py"
            "$<TARGET_FILE:cm-preferences-ui-production-checks>" "${CM_ORACLE_DIR}"
            "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_BINARY_DIR}")
    endif()
endif()

add_executable(cm-localization-production-checks localization_production_checks.cpp)
target_link_libraries(cm-localization-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-localization-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-localization-catalog-production-checks localization_catalog_production_checks.cpp)
target_link_libraries(cm-localization-catalog-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-localization-catalog-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-range-sampling-production-checks range_sampling_production_checks.cpp)
target_link_libraries(cm-range-sampling-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-range-sampling-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-match-target-production-checks match_target_production_checks.cpp)
target_link_libraries(cm-match-target-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-target-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-match-selection-production-checks match_selection_production_checks.cpp)
target_link_libraries(cm-match-selection-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-selection-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-match-selection-support-production-checks match_selection_support_production_checks.cpp)
target_link_libraries(cm-match-selection-support-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-selection-support-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-actor-encounter-production-checks actor_encounter_production_checks.cpp)
target_link_libraries(cm-actor-encounter-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-encounter-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-match-event-production-checks match_event_production_checks.cpp)
target_link_libraries(cm-match-event-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-match-event-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
    add_test(NAME match_event_production COMMAND cm-match-event-production-checks --play
        "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
    add_test(NAME match_event_original_profile COMMAND cm-match-event-production-checks --play
        "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot" --profile)
    set_tests_properties(match_event_original_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
endif()

add_executable(cm-actor-flags-production-checks actor_flags_production_checks.cpp)
target_link_libraries(cm-actor-flags-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-flags-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-actor-effects-production-checks actor_effects_production_checks.cpp)
target_link_libraries(cm-actor-effects-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-effects-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-target-acceptance-production-checks target_acceptance_production_checks.cpp)
target_link_libraries(cm-target-acceptance-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-target-acceptance-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-actor-action-production-checks actor_action_production_checks.cpp)
target_link_libraries(cm-actor-action-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-action-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

add_executable(cm-actor-policy-production-checks actor_policy_production_checks.cpp)
target_link_libraries(cm-actor-policy-production-checks PRIVATE cm_match_debugger_factory)
target_compile_options(cm-actor-policy-production-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)

if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_POL_CUP_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/pol_cup_reference.cpp")
    add_custom_command(OUTPUT "${CM_POL_CUP_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_pol_cup_reference.py"
            "${CM_ORACLE_DIR}" "${CM_POL_CUP_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_pol_cup_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/pol_cup_audit.py"
            "${CMAKE_SOURCE_DIR}/pol_cup_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-pol-cup-checks PRIVATE "${CM_POL_CUP_REFERENCE}")
    add_test(NAME pol_cup_equivalence COMMAND cm-pol-cup-checks "${CM_ORACLE_DIR}")
    add_test(NAME pol_cup_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_pol_cup_audit.py")
    if(IS_DIRECTORY "${CM_MATCH_DEBUGGER_GAME_DIR}" AND
       EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        # dev.sh checks absolute inputs before selecting runnable tests.
        file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/pol-cup-native")
        add_test(NAME pol_cup_career_state COMMAND cm-pol-cup-checks "${CM_ORACLE_DIR}"
            "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot"
            "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/pol-cup-native")
    endif()
endif()

# SCRMAN comparisons use private hook-free reference pages.
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
    set(CM_SCREEN_MANAGER_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/screen_manager_reference.cpp")
    add_custom_command(OUTPUT "${CM_SCREEN_MANAGER_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_screen_manager_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SCREEN_MANAGER_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_screen_manager_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/screen_manager_audit.py"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
            "${CMAKE_CURRENT_SOURCE_DIR}/screen_manager_routines.inc"
        VERBATIM)
    add_executable(cm-screen-manager-checks screen_manager_checks.cpp "${CM_SCREEN_MANAGER_REFERENCE}")
    target_link_libraries(cm-screen-manager-checks PRIVATE cm_aot)
    target_compile_options(cm-screen-manager-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME screen_manager_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_screen_manager_audit.py")
    add_test(NAME screen_manager_component_equivalence COMMAND cm-screen-manager-checks "${CM_ORACLE_DIR}")
    set_tests_properties(screen_manager_component_equivalence PROPERTIES TIMEOUT 300)
endif()

# NEWS.CPP reconstruction and independent hook-free reference.
file(GLOB CM_NEWS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/news*.cpp")
list(FILTER CM_NEWS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
list(FILTER CM_NEWS_SOURCES EXCLUDE REGEX "/news_screens_[^/]*$")
target_sources(cm_aot PRIVATE ${CM_NEWS_SOURCES})
add_executable(cm-news-checks news_checks.cpp news_queue_storage_checks.cpp news_sampling_checks.cpp news_queue_checks.cpp news_action_checks.cpp news_message_checks.cpp)
target_link_libraries(cm-news-checks PRIVATE cm_aot)
target_compile_options(cm-news-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
option(CM_NEWS_COVERAGE "Instrument NEWS.CPP rewrite in its checker" OFF)
if(CM_NEWS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/news-coverage")
    set(CM_NEWS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/news-coverage/check-%p.profraw")
    # Only owned C++ is instrumented. The hook-free generated reference and
    # fixture machinery would otherwise dominate every child profile.
    add_library(cm_news_coverage OBJECT ${CM_NEWS_SOURCES})
    target_link_libraries(cm_news_coverage PRIVATE cm_aot)
    target_compile_options(cm_news_coverage PRIVATE "-fprofile-instr-generate=${CM_NEWS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_news_coverage PRIVATE CM_NEWS_COVERAGE=1)
    target_sources(cm-news-checks PRIVATE $<TARGET_OBJECTS:cm_news_coverage>)
    target_link_options(cm-news-checks PRIVATE "-fprofile-instr-generate=${CM_NEWS_PROFILE}")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_NEWS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/news_reference.cpp")
    add_custom_command(OUTPUT "${CM_NEWS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_news_reference.py"
            "${CM_ORACLE_DIR}" "${CM_NEWS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_news_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/news_audit.py"
            "${CMAKE_SOURCE_DIR}/news_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-news-checks PRIVATE "${CM_NEWS_REFERENCE}")
    cm_add_sharded_test(NAME news_equivalence TARGET cm-news-checks ARGS "${CM_ORACLE_DIR}")
    add_test(NAME news_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_news_audit.py")
endif()

file(GLOB CM_OCEANIA_NATIONS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/oceania_nations*.cpp")
list(FILTER CM_OCEANIA_NATIONS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_OCEANIA_NATIONS_SOURCES})
add_executable(cm-oceania-nations-checks oceania_nations_checks.cpp)
target_link_libraries(cm-oceania-nations-checks PRIVATE cm_aot)
target_compile_options(cm-oceania-nations-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_OCEANIA_NATIONS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/oceania_nations_reference.cpp")
    add_custom_command(OUTPUT "${CM_OCEANIA_NATIONS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_oceania_nations_reference.py"
            "${CM_ORACLE_DIR}" "${CM_OCEANIA_NATIONS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_oceania_nations_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/oceania_nations_audit.py"
            "${CMAKE_SOURCE_DIR}/oceania_nations_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-oceania-nations-checks PRIVATE "${CM_OCEANIA_NATIONS_REFERENCE}")
    add_test(NAME oceania_nations_equivalence COMMAND cm-oceania-nations-checks "${CM_ORACLE_DIR}")
    add_test(NAME oceania_nations_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_oceania_nations_audit.py")
endif()
option(CM_OCEANIA_NATIONS_COVERAGE "Instrument OCEANIA_NATIONS.CPP checker only" OFF)
if(CM_OCEANIA_NATIONS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/oceania-nations-coverage")
    set(CM_OCEANIA_NATIONS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/oceania-nations-coverage/check-%p.profraw")
    add_library(cm_oceania_nations_coverage OBJECT ${CM_OCEANIA_NATIONS_SOURCES})
    target_link_libraries(cm_oceania_nations_coverage PRIVATE cm_aot)
    target_compile_options(cm_oceania_nations_coverage PRIVATE "-fprofile-instr-generate=${CM_OCEANIA_NATIONS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_oceania_nations_coverage PRIVATE CM_OCEANIA_NATIONS_COVERAGE=1)
    target_sources(cm-oceania-nations-checks PRIVATE $<TARGET_OBJECTS:cm_oceania_nations_coverage>)
    target_compile_definitions(cm-oceania-nations-checks PRIVATE CM_OCEANIA_NATIONS_COVERAGE=1)
    target_link_options(cm-oceania-nations-checks PRIVATE "-fprofile-instr-generate=${CM_OCEANIA_NATIONS_PROFILE}")
endif()

file(GLOB CM_CLUB_RECORDS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/club_records*.cpp")
list(FILTER CM_CLUB_RECORDS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_CLUB_RECORDS_SOURCES})
add_executable(cm-club-records-checks club_records_checks.cpp)
target_link_libraries(cm-club-records-checks PRIVATE cm_aot)
target_compile_options(cm-club-records-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_CLUB_RECORDS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/club_records_reference.cpp")
    add_custom_command(OUTPUT "${CM_CLUB_RECORDS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_club_records_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CLUB_RECORDS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_club_records_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/club_records_audit.py"
            "${CMAKE_SOURCE_DIR}/club_records_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-club-records-checks PRIVATE "${CM_CLUB_RECORDS_REFERENCE}")
    add_test(NAME club_records_equivalence COMMAND cm-club-records-checks "${CM_ORACLE_DIR}")
    add_test(NAME club_records_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_club_records_audit.py")
endif()
option(CM_CLUB_RECORDS_COVERAGE "Instrument CLUB_RECORDS.CPP checker only" OFF)
if(CM_CLUB_RECORDS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/club-records-coverage")
    set(CM_CLUB_RECORDS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/club-records-coverage/check-%p.profraw")
    add_library(cm_club_records_coverage OBJECT ${CM_CLUB_RECORDS_SOURCES})
    target_link_libraries(cm_club_records_coverage PRIVATE cm_aot)
    target_compile_options(cm_club_records_coverage PRIVATE "-fprofile-instr-generate=${CM_CLUB_RECORDS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_club_records_coverage PRIVATE CM_CLUB_RECORDS_COVERAGE=1)
    target_sources(cm-club-records-checks PRIVATE $<TARGET_OBJECTS:cm_club_records_coverage>)
    target_compile_definitions(cm-club-records-checks PRIVATE CM_CLUB_RECORDS_COVERAGE=1)
    target_link_options(cm-club-records-checks PRIVATE "-fprofile-instr-generate=${CM_CLUB_RECORDS_PROFILE}")
endif()

file(GLOB CM_INTER_AMER_CUP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/inter_amer_cup*.cpp")
list(FILTER CM_INTER_AMER_CUP_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_INTER_AMER_CUP_SOURCES})
add_subdirectory(engine/inter_amer_cup)
target_link_libraries(cm_aot PRIVATE cm_inter_amer_cup_rules)
add_executable(cm-inter-amer-cup-checks inter_amer_cup_checks.cpp inter_amer_cup_native_checks.cpp
    inter_amer_cup_retirement_checks.cpp ../Tests/inter_amer_cup/fixtures.cpp ../Tests/inter_amer_cup/seasons.cpp)
target_include_directories(cm-inter-amer-cup-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_link_libraries(cm-inter-amer-cup-checks PRIVATE cm_aot)
target_compile_options(cm-inter-amer-cup-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_INTER_AMER_CUP_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/inter_amer_cup_reference.cpp")
    add_custom_command(OUTPUT "${CM_INTER_AMER_CUP_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_inter_amer_cup_reference.py"
            "${CM_ORACLE_DIR}" "${CM_INTER_AMER_CUP_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_inter_amer_cup_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/inter_amer_cup_audit.py"
            "${CMAKE_SOURCE_DIR}/inter_amer_cup_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-inter-amer-cup-checks PRIVATE "${CM_INTER_AMER_CUP_REFERENCE}")
    set(CM_COMPETITION_RETIREMENT_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/competition_retirement_reference.cpp")
    add_custom_command(OUTPUT "${CM_COMPETITION_RETIREMENT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_competition_retirement_reference.py"
            "${CM_ORACLE_DIR}" "${CM_COMPETITION_RETIREMENT_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_competition_retirement_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-inter-amer-cup-checks PRIVATE "${CM_COMPETITION_RETIREMENT_REFERENCE}")

    add_test(NAME inter_amer_cup_equivalence COMMAND cm-inter-amer-cup-checks "${CM_ORACLE_DIR}")
    add_test(NAME inter_amer_cup_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_inter_amer_cup_audit.py")
    add_test(NAME competition_retirement_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_competition_retirement.py")
    # Both older captures and ref-week include the legacy registration.
    # The latter can resume on an event import with the caller's TOC on the stack.
    set(inter_amer_menu "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot")
    set(inter_amer_legacy "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    foreach(snapshot IN ITEMS inter_amer_menu inter_amer_legacy)
        if(NOT EXISTS "${${snapshot}}")
            set(${snapshot} "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
        endif()
    endforeach()
    if(EXISTS "${inter_amer_menu}")
        add_test(NAME inter_amer_cup_sidebar COMMAND cm-inter-amer-cup-checks --sidebar "${inter_amer_menu}")
    endif()
    if(IS_DIRECTORY "${CM_MATCH_DEBUGGER_GAME_DIR}")
        if(EXISTS "${inter_amer_legacy}")
            add_test(NAME inter_amer_cup_native_constructor COMMAND cm-inter-amer-cup-checks "${CM_ORACLE_DIR}"
                "${inter_amer_legacy}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/inter-amer-cup-native")
            add_test(NAME inter_amer_cup_retirement COMMAND cm-inter-amer-cup-checks "${CM_ORACLE_DIR}"
                --retirement "${inter_amer_legacy}" "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/inter-amer-cup-retirement")
        endif()
        # Unregistered cups in 2000 and 2001. Their database IDs differ.
        foreach(capture IN ITEMS awards-alert multi-week)
            set(current_career "${CM_BENCHMARK_DIR}/world/${capture}/initial.snapshot")
            if(EXISTS "${current_career}")
                add_test(NAME inter_amer_cup_without_archive_${capture} COMMAND cm-inter-amer-cup-checks "${CM_ORACLE_DIR}"
                    --without-archive "${current_career}" "${CM_MATCH_DEBUGGER_GAME_DIR}"
                    "${CMAKE_CURRENT_BINARY_DIR}/inter-amer-cup-${capture}")
            endif()
        endforeach()
    endif()
endif()
option(CM_INTER_AMER_CUP_COVERAGE "Instrument INTER_AMER_CUP.CPP checker only" OFF)
if(CM_INTER_AMER_CUP_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/inter-amer-cup-coverage")
    set(CM_INTER_AMER_CUP_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/inter-amer-cup-coverage/check-%p.profraw")
    add_library(cm_inter_amer_cup_coverage OBJECT ${CM_INTER_AMER_CUP_SOURCES})
    target_link_libraries(cm_inter_amer_cup_coverage PRIVATE cm_aot)
    target_compile_options(cm_inter_amer_cup_coverage PRIVATE "-fprofile-instr-generate=${CM_INTER_AMER_CUP_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_inter_amer_cup_coverage PRIVATE CM_INTER_AMER_CUP_COVERAGE=1)
    target_sources(cm-inter-amer-cup-checks PRIVATE $<TARGET_OBJECTS:cm_inter_amer_cup_coverage>)
    target_compile_definitions(cm-inter-amer-cup-checks PRIVATE CM_INTER_AMER_CUP_COVERAGE=1)
    target_link_options(cm-inter-amer-cup-checks PRIVATE "-fprofile-instr-generate=${CM_INTER_AMER_CUP_PROFILE}")
endif()

file(GLOB CM_EURO_CHAMP_QUAL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/euro_champ_qual*.cpp")
list(FILTER CM_EURO_CHAMP_QUAL_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_EURO_CHAMP_QUAL_SOURCES})
add_executable(cm-euro-champ-qual-checks euro_champ_qual_checks.cpp)
target_link_libraries(cm-euro-champ-qual-checks PRIVATE cm_aot)
target_compile_options(cm-euro-champ-qual-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_EURO_CHAMP_QUAL_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/euro_champ_qual_reference.cpp")
    add_custom_command(OUTPUT "${CM_EURO_CHAMP_QUAL_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_euro_champ_qual_reference.py"
            "${CM_ORACLE_DIR}" "${CM_EURO_CHAMP_QUAL_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_euro_champ_qual_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/euro_champ_qual_audit.py"
            "${CMAKE_SOURCE_DIR}/euro_champ_qual_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-euro-champ-qual-checks PRIVATE "${CM_EURO_CHAMP_QUAL_REFERENCE}")
    add_test(NAME euro_champ_qual_equivalence COMMAND cm-euro-champ-qual-checks "${CM_ORACLE_DIR}")
    add_test(NAME euro_champ_qual_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_euro_champ_qual_audit.py")

endif()
option(CM_EURO_CHAMP_QUAL_COVERAGE "Instrument EURO_CHAMP_QUAL.CPP checker only" OFF)
if(CM_EURO_CHAMP_QUAL_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/euro-champ-qual-coverage")
    set(CM_EURO_CHAMP_QUAL_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/euro-champ-qual-coverage/check-%p.profraw")
    add_library(cm_euro_champ_qual_coverage OBJECT ${CM_EURO_CHAMP_QUAL_SOURCES})
    target_link_libraries(cm_euro_champ_qual_coverage PRIVATE cm_aot)
    target_compile_options(cm_euro_champ_qual_coverage PRIVATE "-fprofile-instr-generate=${CM_EURO_CHAMP_QUAL_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_euro_champ_qual_coverage PRIVATE CM_EURO_CHAMP_QUAL_COVERAGE=1)
    target_sources(cm-euro-champ-qual-checks PRIVATE $<TARGET_OBJECTS:cm_euro_champ_qual_coverage>)
    target_compile_definitions(cm-euro-champ-qual-checks PRIVATE CM_EURO_CHAMP_QUAL_COVERAGE=1)
    target_link_options(cm-euro-champ-qual-checks PRIVATE "-fprofile-instr-generate=${CM_EURO_CHAMP_QUAL_PROFILE}")
endif()

add_subdirectory(engine/ruling_body)
target_link_libraries(cm_aot PRIVATE cm_ruling_body_rules)
add_subdirectory(engine/fixture_filter)
target_link_libraries(cm_aot PRIVATE cm_fixture_filter_rules)
add_subdirectory(engine/key_nation)
target_link_libraries(cm_aot PRIVATE cm_key_nation_rules)
add_subdirectory(engine/squad_manager)
target_link_libraries(cm_aot PRIVATE cm_squad_manager_rules)

add_subdirectory(engine/virtual_staff)
target_link_libraries(cm_aot PRIVATE cm_virtual_staff_rules)

add_subdirectory(engine/records)
target_link_libraries(cm_aot PRIVATE cm_record_list_rules cm_record_utils_rules)
add_subdirectory(engine/linked_text)
target_link_libraries(cm_aot PRIVATE cm_linked_text_rules)
add_subdirectory(engine/officials_manager)
target_link_libraries(cm_aot PRIVATE cm_officials_manager_rules)
add_subdirectory(engine/archive)
target_link_libraries(cm_aot PRIVATE cm_archive_rules)
add_subdirectory(engine/training)
target_link_libraries(cm_aot PRIVATE cm_training_rules)
add_subdirectory(engine/match)
target_link_libraries(cm_aot PRIVATE cm_match_rules)
if(TARGET cm-commentary-checks)
    # Consumers of the event diagnostics must agree on the route array
    # dimensions, including when the checks share the runtime library.
    add_custom_target(cm-match-event-verification DEPENDS
        cm-world-replay cm-production-route-checks cm-match-event-production-checks
        cm-match-event-checks cm-match-event-world-checks cm-match-events-rule-checks
        cm-commentary-checks cm-commentary-route-checks cm-commentary-world-checks
        cm-match-commentary-rule-checks cm-match-catalog-rule-checks cm-match-expansion-rule-checks)
endif()
file(GLOB CM_MATCH_ENG_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/match_eng_*.cpp")
list(FILTER CM_MATCH_ENG_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_MATCH_ENG_SOURCES})
file(GLOB CM_MATCH_ENG_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/match_eng_*checks.cpp")
list(FILTER CM_MATCH_ENG_CHECK_SOURCES EXCLUDE REGEX "/match_eng_tendency_checks\\.cpp$")
add_executable(cm-match-eng-checks ${CM_MATCH_ENG_CHECK_SOURCES})
target_link_libraries(cm-match-eng-checks PRIVATE cm_aot)
target_compile_options(cm-match-eng-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
# Existing mid-play world capture at 0x1021b860. The directed cases and
# route probes here are independent of the standalone match/2262 tests.
if(EXISTS "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
    set(CM_MATCH_PLAY_WORLD --world "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
    string(JOIN "," CM_MATCH_SPACE_ENTRIES
        0x101e28b0 0x101e3060 0x101e31a0 0x101e32e0 0x101e3d50 0x101e3de0
        0x101e3e70 0x101e3f10 0x101e4020 0x101e4130 0x101e4e10 0x101e4ed0)
    add_test(NAME match_eng_space_world_equivalence COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block space --only "${CM_MATCH_SPACE_ENTRIES}" --call-trace --mutate 4 --mutated-calls 3)
    add_test(NAME match_eng_sweeps_world_equivalence COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block tactics_a --only 0x101d9080,0x101d93b0,0x101d9460 --call-trace --mutate 4 --mutated-calls 3)
    add_test(NAME match_eng_forwards_world_equivalence COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block contact --only 0x101f5050,0x101f50c0,0x101f5110,0x101f5180,0x101f51e0,0x101f5230
        --call-trace --mutate 4 --mutated-calls 3)
    add_test(NAME match_eng_world_production COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --production --require-all)
    add_test(NAME match_eng_tendencies_world_equivalence COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block shots --only 0x101df110 --call-trace --mutate 8 --mutated-calls 4)
    add_test(NAME match_eng_draw_world_equivalence COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block setup --only 0x101d3c90 --call-trace --mutate 8 --mutated-calls 4)
    add_test(NAME match_eng_draw_result_control COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block setup --only 0x101d3c90 --corrupt)
    add_test(NAME match_eng_setup_world_equivalence COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block setup --only 0x101d16a0,0x101d1760,0x101d3b60,0x101d3e50 --call-trace --mutate 4 --mutated-calls 3)
    add_test(NAME match_eng_setup_trace_control COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block setup --only 0x101d1760 --corrupt-trace)
    add_test(NAME match_eng_setup_result_control COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block setup --only 0x101d1760 --corrupt)
    add_test(NAME match_eng_tendencies_result_control COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block shots --only 0x101df110 --corrupt)
    add_test(NAME match_eng_tendencies_trace_control COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block shots --only 0x101df110 --corrupt-trace)
    add_test(NAME match_eng_space_result_control COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --block space --only 0x101e4130 --corrupt)
    add_test(NAME match_eng_world_trace_control COMMAND cm-match-eng-checks ${CM_MATCH_PLAY_WORLD}
        --only 0x101e4130,0x101f5110 --corrupt-trace)
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME match_eng_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_eng_audit.py")
endif()
if(EXISTS "${CM_BENCHMARK_DIR}/match/2262/initial.snapshot" AND EXISTS "${CM_BENCHMARK_DIR}/match/2262/match.txt")
    add_test(NAME match_eng_equivalence COMMAND cm-match-eng-checks
        "${CM_BENCHMARK_DIR}/match/2262" --mutate 8 --mutated-calls 3 --require-all)
    add_test(NAME match_eng_production COMMAND cm-match-eng-checks
        "${CM_BENCHMARK_DIR}/match/2262" --production)
    add_test(NAME match_eng_negative_controls COMMAND cm-match-eng-checks
        "${CM_BENCHMARK_DIR}/match/2262" --corrupt --only 0x101d91b0)
    add_test(NAME match_eng_trace_control COMMAND cm-match-eng-checks
        "${CM_BENCHMARK_DIR}/match/2262" --corrupt-trace --no-live --mutate 1 --mutated-calls 1 --only 0x101d1760)
endif()
option(CM_MATCH_ENG_COVERAGE "Instrument MATCH_ENG.CPP checker only" OFF)
if(CM_MATCH_ENG_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/match_eng-coverage")
    set(CM_MATCH_ENG_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/match_eng-coverage/check-%p.profraw")
    add_library(cm_match_eng_coverage OBJECT ${CM_MATCH_ENG_SOURCES})
    target_link_libraries(cm_match_eng_coverage PRIVATE cm_aot)
    target_compile_options(cm_match_eng_coverage PRIVATE "-fprofile-instr-generate=${CM_MATCH_ENG_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_match_eng_coverage PRIVATE CM_MATCH_ENG_COVERAGE=1)
    target_sources(cm-match-eng-checks PRIVATE $<TARGET_OBJECTS:cm_match_eng_coverage>)
    target_compile_definitions(cm-match-eng-checks PRIVATE CM_MATCH_ENG_COVERAGE=1
        CM_MATCH_ENG_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/match_eng-coverage")
    target_link_options(cm-match-eng-checks PRIVATE "-fprofile-instr-generate=${CM_MATCH_ENG_PROFILE}")
endif()

file(GLOB CM_MATCH_PL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/match_pl*.cpp")
list(FILTER CM_MATCH_PL_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_MATCH_PL_SOURCES})
add_executable(cm-match-pl-checks match_pl_checks.cpp)
target_link_libraries(cm-match-pl-checks PRIVATE cm_aot)
target_compile_options(cm-match-pl-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-match-pl-replay-checks match_pl_replay_checks.cpp)
target_link_libraries(cm-match-pl-replay-checks PRIVATE cm_aot)
target_compile_options(cm-match-pl-replay-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_MATCH_PL_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/match_pl_reference.cpp")
    add_custom_command(OUTPUT "${CM_MATCH_PL_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_match_pl_reference.py"
            "${CM_ORACLE_DIR}" "${CM_MATCH_PL_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_match_pl_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/match_pl_audit.py"
            "${CMAKE_SOURCE_DIR}/match_pl_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-match-pl-checks PRIVATE "${CM_MATCH_PL_REFERENCE}")
    cm_add_sharded_test(NAME match_pl_equivalence TARGET cm-match-pl-checks ARGS "${CM_ORACLE_DIR}")
    cm_add_sharded_test(NAME match_pl_production TARGET cm-match-pl-checks ARGS "${CM_ORACLE_DIR}" --production)
    add_test(NAME match_pl_shot_selection_prefix COMMAND cm-match-pl-checks "${CM_ORACLE_DIR}" --shot-selection-prefix)
    add_test(NAME match_pl_shot_rating_prefix COMMAND cm-match-pl-checks "${CM_ORACLE_DIR}" --shot-rating-prefix)
    add_test(NAME match_pl_shot_context_prefix COMMAND cm-match-pl-checks "${CM_ORACLE_DIR}" --shot-context-prefix)
    add_test(NAME match_pl_balance_initial_prefix COMMAND cm-match-pl-checks "${CM_ORACLE_DIR}" --balance-initial-prefix)
    # Completed construction uses returned comparisons; prefix modes remain diagnostic CLI options.
    add_test(NAME match_pl_construction_returned COMMAND cm-match-pl-checks "${CM_ORACLE_DIR}" --construction-returned)
    add_test(NAME match_pl_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_pl_audit.py")
endif()
if(EXISTS "${CM_BENCHMARK_DIR}/match/2262/initial.snapshot" AND EXISTS "${CM_BENCHMARK_DIR}/match/2262/match.txt")
    add_test(NAME match_pl_match_replay COMMAND cm-match-pl-replay-checks
        "${CM_BENCHMARK_DIR}/match/2262")
    add_test(NAME match_pl_shot_event_replay COMMAND cm-match-pl-replay-checks
        "${CM_BENCHMARK_DIR}/match/2262" --shot-event)
    add_test(NAME match_pl_construction_replay COMMAND cm-match-pl-replay-checks
        "${CM_BENCHMARK_DIR}/match/2262" --construction)
endif()
option(CM_MATCH_PL_COVERAGE "Instrument MATCH_PL.CPP checker only" OFF)
if(CM_MATCH_PL_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/match-pl-coverage")
    set(CM_MATCH_PL_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/match-pl-coverage/check-%p.profraw")
    add_library(cm_match_pl_coverage OBJECT ${CM_MATCH_PL_SOURCES})
    target_link_libraries(cm_match_pl_coverage PRIVATE cm_aot)
    target_compile_options(cm_match_pl_coverage PRIVATE "-fprofile-instr-generate=${CM_MATCH_PL_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_match_pl_coverage PRIVATE CM_MATCH_PL_COVERAGE=1)
    target_sources(cm-match-pl-checks PRIVATE $<TARGET_OBJECTS:cm_match_pl_coverage>)
    target_compile_definitions(cm-match-pl-checks PRIVATE CM_MATCH_PL_COVERAGE=1)
    target_link_options(cm-match-pl-checks PRIVATE "-fprofile-instr-generate=${CM_MATCH_PL_PROFILE}")
endif()

file(GLOB CM_DISPUTE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/dispute*.cpp")
list(FILTER CM_DISPUTE_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_DISPUTE_SOURCES})
add_executable(cm-dispute-checks dispute_checks.cpp)
target_link_libraries(cm-dispute-checks PRIVATE cm_aot)
target_compile_options(cm-dispute-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_DISPUTE_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/dispute_reference.cpp")
    add_custom_command(OUTPUT "${CM_DISPUTE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_dispute_reference.py"
            "${CM_ORACLE_DIR}" "${CM_DISPUTE_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_dispute_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/dispute_audit.py"
            "${CMAKE_SOURCE_DIR}/dispute_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-dispute-checks PRIVATE "${CM_DISPUTE_REFERENCE}")
    add_test(NAME dispute_equivalence COMMAND cm-dispute-checks "${CM_ORACLE_DIR}")
    add_test(NAME dispute_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_dispute_audit.py")
endif()
option(CM_DISPUTE_COVERAGE "Instrument DISPUTE.CPP checker only" OFF)
if(CM_DISPUTE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/dispute-coverage")
    set(CM_DISPUTE_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/dispute-coverage/check-%p.profraw")
    add_library(cm_dispute_coverage OBJECT ${CM_DISPUTE_SOURCES})
    target_link_libraries(cm_dispute_coverage PRIVATE cm_aot)
    target_compile_options(cm_dispute_coverage PRIVATE "-fprofile-instr-generate=${CM_DISPUTE_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_dispute_coverage PRIVATE CM_DISPUTE_COVERAGE=1)
    target_sources(cm-dispute-checks PRIVATE $<TARGET_OBJECTS:cm_dispute_coverage>)
    target_compile_definitions(cm-dispute-checks PRIVATE CM_DISPUTE_COVERAGE=1)
    target_link_options(cm-dispute-checks PRIVATE "-fprofile-instr-generate=${CM_DISPUTE_PROFILE}")
endif()

file(GLOB CM_TRANSFER_SCREENS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/transfer_screens*.cpp")
list(FILTER CM_TRANSFER_SCREENS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_TRANSFER_SCREENS_SOURCES})
add_executable(cm-transfer-screens-checks transfer_screens_checks.cpp)
target_link_libraries(cm-transfer-screens-checks PRIVATE cm_aot)
target_compile_options(cm-transfer-screens-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_TRANSFER_SCREENS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/transfer_screens_reference.cpp")
    add_custom_command(OUTPUT "${CM_TRANSFER_SCREENS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_transfer_screens_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TRANSFER_SCREENS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_transfer_screens_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/transfer_screens_audit.py"
            "${CMAKE_SOURCE_DIR}/transfer_screens_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-transfer-screens-checks PRIVATE "${CM_TRANSFER_SCREENS_REFERENCE}")
    add_test(NAME transfer_screens_equivalence COMMAND cm-transfer-screens-checks "${CM_ORACLE_DIR}")
    add_test(NAME transfer_screens_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_transfer_screens_audit.py")
endif()
option(CM_TRANSFER_SCREENS_COVERAGE "Instrument TRANSFER_SCREENS.CPP checker only" OFF)
if(CM_TRANSFER_SCREENS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/transfer-screens-coverage")
    set(CM_TRANSFER_SCREENS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/transfer-screens-coverage/check-%p.profraw")
    add_library(cm_transfer_screens_coverage OBJECT ${CM_TRANSFER_SCREENS_SOURCES})
    target_link_libraries(cm_transfer_screens_coverage PRIVATE cm_aot)
    target_compile_options(cm_transfer_screens_coverage PRIVATE "-fprofile-instr-generate=${CM_TRANSFER_SCREENS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_transfer_screens_coverage PRIVATE CM_TRANSFER_SCREENS_COVERAGE=1)
    target_sources(cm-transfer-screens-checks PRIVATE $<TARGET_OBJECTS:cm_transfer_screens_coverage>)
    target_compile_definitions(cm-transfer-screens-checks PRIVATE CM_TRANSFER_SCREENS_COVERAGE=1)
    target_link_options(cm-transfer-screens-checks PRIVATE "-fprofile-instr-generate=${CM_TRANSFER_SCREENS_PROFILE}")
endif()

file(GLOB CM_INTERNATIONAL_AWARDS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/international_awards*.cpp")
list(FILTER CM_INTERNATIONAL_AWARDS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_INTERNATIONAL_AWARDS_SOURCES})
add_executable(cm-international-awards-checks international_awards_checks.cpp)
target_link_libraries(cm-international-awards-checks PRIVATE cm_aot)
target_compile_options(cm-international-awards-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_INTERNATIONAL_AWARDS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/international_awards_reference.cpp")
    add_custom_command(OUTPUT "${CM_INTERNATIONAL_AWARDS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_international_awards_reference.py"
            "${CM_ORACLE_DIR}" "${CM_INTERNATIONAL_AWARDS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_international_awards_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/international_awards_audit.py"
            "${CMAKE_SOURCE_DIR}/international_awards_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-international-awards-checks PRIVATE "${CM_INTERNATIONAL_AWARDS_REFERENCE}")
    add_test(NAME international_awards_equivalence COMMAND cm-international-awards-checks "${CM_ORACLE_DIR}")
    add_test(NAME international_awards_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_international_awards_audit.py")
endif()
option(CM_INTERNATIONAL_AWARDS_COVERAGE "Instrument INTERNATIONAL_AWARDS.CPP checker only" OFF)
if(CM_INTERNATIONAL_AWARDS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/international-awards-coverage")
    set(CM_INTERNATIONAL_AWARDS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/international-awards-coverage/check-%p.profraw")
    add_library(cm_international_awards_coverage OBJECT ${CM_INTERNATIONAL_AWARDS_SOURCES})
    target_link_libraries(cm_international_awards_coverage PRIVATE cm_aot)
    target_compile_options(cm_international_awards_coverage PRIVATE "-fprofile-instr-generate=${CM_INTERNATIONAL_AWARDS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_international_awards_coverage PRIVATE CM_INTERNATIONAL_AWARDS_COVERAGE=1)
    target_sources(cm-international-awards-checks PRIVATE $<TARGET_OBJECTS:cm_international_awards_coverage>)
    target_compile_definitions(cm-international-awards-checks PRIVATE CM_INTERNATIONAL_AWARDS_COVERAGE=1)
    target_link_options(cm-international-awards-checks PRIVATE "-fprofile-instr-generate=${CM_INTERNATIONAL_AWARDS_PROFILE}")
endif()


file(GLOB CM_NATION_AWARDS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/nation_awards*.cpp")
list(FILTER CM_NATION_AWARDS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_NATION_AWARDS_SOURCES})
add_executable(cm-nation-awards-checks nation_awards_checks.cpp)
target_link_libraries(cm-nation-awards-checks PRIVATE cm_aot)
target_compile_options(cm-nation-awards-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_NATION_AWARDS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/nation_awards_reference.cpp")
    add_custom_command(OUTPUT "${CM_NATION_AWARDS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_nation_awards_reference.py"
            "${CM_ORACLE_DIR}" "${CM_NATION_AWARDS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_nation_awards_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/nation_awards_audit.py"
            "${CMAKE_SOURCE_DIR}/nation_awards_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-nation-awards-checks PRIVATE "${CM_NATION_AWARDS_REFERENCE}")
    add_test(NAME nation_awards_equivalence COMMAND cm-nation-awards-checks "${CM_ORACLE_DIR}")
    add_test(NAME nation_awards_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_nation_awards_audit.py")
endif()
option(CM_NATION_AWARDS_COVERAGE "Instrument NATION_AWARDS.CPP checker only" OFF)
if(CM_NATION_AWARDS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/nation-awards-coverage")
    set(CM_NATION_AWARDS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/nation-awards-coverage/check-%p.profraw")
    add_library(cm_nation_awards_coverage OBJECT ${CM_NATION_AWARDS_SOURCES})
    target_link_libraries(cm_nation_awards_coverage PRIVATE cm_aot)
    target_compile_options(cm_nation_awards_coverage PRIVATE "-fprofile-instr-generate=${CM_NATION_AWARDS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_nation_awards_coverage PRIVATE CM_NATION_AWARDS_COVERAGE=1)
    target_sources(cm-nation-awards-checks PRIVATE $<TARGET_OBJECTS:cm_nation_awards_coverage>)
    target_compile_definitions(cm-nation-awards-checks PRIVATE CM_NATION_AWARDS_COVERAGE=1)
    target_link_options(cm-nation-awards-checks PRIVATE "-fprofile-instr-generate=${CM_NATION_AWARDS_PROFILE}")
endif()

file(GLOB CM_FIFA_RANKINGS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fifa_rankings*.cpp")
list(FILTER CM_FIFA_RANKINGS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_FIFA_RANKINGS_SOURCES})
add_executable(cm-fifa-rankings-checks fifa_rankings_checks.cpp)
target_link_libraries(cm-fifa-rankings-checks PRIVATE cm_aot)
target_compile_options(cm-fifa-rankings-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_FIFA_RANKINGS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/fifa_rankings_reference.cpp")
    add_custom_command(OUTPUT "${CM_FIFA_RANKINGS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_fifa_rankings_reference.py"
            "${CM_ORACLE_DIR}" "${CM_FIFA_RANKINGS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_fifa_rankings_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/fifa_rankings_audit.py"
            "${CMAKE_SOURCE_DIR}/fifa_rankings_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-fifa-rankings-checks PRIVATE "${CM_FIFA_RANKINGS_REFERENCE}")
    add_test(NAME fifa_rankings_equivalence COMMAND cm-fifa-rankings-checks "${CM_ORACLE_DIR}")
    add_test(NAME fifa_rankings_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_fifa_rankings_audit.py")
endif()
option(CM_FIFA_RANKINGS_COVERAGE "Instrument FIFA_RANKINGS.CPP checker only" OFF)
if(CM_FIFA_RANKINGS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/fifa-rankings-coverage")
    set(CM_FIFA_RANKINGS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/fifa-rankings-coverage/check-%p.profraw")
    add_library(cm_fifa_rankings_coverage OBJECT ${CM_FIFA_RANKINGS_SOURCES})
    target_link_libraries(cm_fifa_rankings_coverage PRIVATE cm_aot)
    target_compile_options(cm_fifa_rankings_coverage PRIVATE "-fprofile-instr-generate=${CM_FIFA_RANKINGS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_fifa_rankings_coverage PRIVATE CM_FIFA_RANKINGS_COVERAGE=1)
    target_sources(cm-fifa-rankings-checks PRIVATE $<TARGET_OBJECTS:cm_fifa_rankings_coverage>)
    target_compile_definitions(cm-fifa-rankings-checks PRIVATE CM_FIFA_RANKINGS_COVERAGE=1)
    target_link_options(cm-fifa-rankings-checks PRIVATE "-fprofile-instr-generate=${CM_FIFA_RANKINGS_PROFILE}")
endif()

file(GLOB CM_CASH_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cash*.cpp")
list(FILTER CM_CASH_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_CASH_SOURCES})
add_executable(cm-cash-checks cash_checks.cpp)
target_link_libraries(cm-cash-checks PRIVATE cm_aot)
target_compile_options(cm-cash-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_CASH_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/cash_reference.cpp")
    add_custom_command(OUTPUT "${CM_CASH_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_cash_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CASH_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_cash_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/cash_audit.py"
            "${CMAKE_SOURCE_DIR}/cash_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-cash-checks PRIVATE "${CM_CASH_REFERENCE}")
    add_test(NAME cash_equivalence COMMAND cm-cash-checks "${CM_ORACLE_DIR}")
    add_test(NAME cash_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_cash_audit.py")
endif()
option(CM_CASH_COVERAGE "Instrument CASH.CPP checker only" OFF)
if(CM_CASH_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/cash-coverage/verified")
    set(CM_CASH_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/cash-coverage/verified/check-%m.profraw")
    add_library(cm_cash_coverage OBJECT ${CM_CASH_SOURCES})
    target_link_libraries(cm_cash_coverage PRIVATE cm_aot)
    target_compile_options(cm_cash_coverage PRIVATE "-fprofile-instr-generate=${CM_CASH_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_cash_coverage PRIVATE CM_CASH_COVERAGE=1)
    target_sources(cm-cash-checks PRIVATE $<TARGET_OBJECTS:cm_cash_coverage>)
    target_compile_definitions(cm-cash-checks PRIVATE CM_CASH_COVERAGE=1)
    target_link_options(cm-cash-checks PRIVATE "-fprofile-instr-generate=${CM_CASH_PROFILE}")
endif()

set(CM_AWOL_SOURCES awol_adapter.cpp awol_random.cpp awol_records.cpp awol_status.cpp
    awol_absence.cpp awol_text.cpp awol_review.cpp awol_discipline.cpp)
target_sources(cm_aot PRIVATE ${CM_AWOL_SOURCES})
add_executable(cm-awol-checks awol_checks.cpp)
target_link_libraries(cm-awol-checks PRIVATE cm_aot)
target_compile_options(cm-awol-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_AWOL_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/awol_reference.cpp")
    add_custom_command(OUTPUT "${CM_AWOL_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_awol_reference.py"
            "${CM_ORACLE_DIR}" "${CM_AWOL_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_awol_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/awol_audit.py"
            "${CMAKE_SOURCE_DIR}/awol_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-awol-checks PRIVATE "${CM_AWOL_REFERENCE}")
    add_test(NAME awol_equivalence COMMAND cm-awol-checks "${CM_ORACLE_DIR}")
    add_test(NAME awol_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_awol_audit.py")
endif()
option(CM_AWOL_COVERAGE "Instrument AWOL.CPP checker only" OFF)
if(CM_AWOL_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/awol-coverage")
    set(CM_AWOL_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/awol-coverage/check-%m.profraw")
    add_library(cm_awol_coverage OBJECT ${CM_AWOL_SOURCES})
    target_link_libraries(cm_awol_coverage PRIVATE cm_aot)
    target_compile_options(cm_awol_coverage PRIVATE "-fprofile-instr-generate=${CM_AWOL_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_awol_coverage PRIVATE CM_AWOL_COVERAGE=1)
    target_sources(cm-awol-checks PRIVATE $<TARGET_OBJECTS:cm_awol_coverage>)
    target_compile_definitions(cm-awol-checks PRIVATE CM_AWOL_COVERAGE=1)
    target_link_options(cm-awol-checks PRIVATE "-fprofile-instr-generate=${CM_AWOL_PROFILE}")
endif()

file(GLOB CM_AWARD_SHORTLIST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/award_shortlist*.cpp")
list(FILTER CM_AWARD_SHORTLIST_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_AWARD_SHORTLIST_SOURCES})
add_executable(cm-award-shortlist-checks award_shortlist_checks.cpp)
target_link_libraries(cm-award-shortlist-checks PRIVATE cm_aot)
target_compile_options(cm-award-shortlist-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_AWARD_SHORTLIST_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/award_shortlist_reference.cpp")
    add_custom_command(OUTPUT "${CM_AWARD_SHORTLIST_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_award_shortlist_reference.py"
            "${CM_ORACLE_DIR}" "${CM_AWARD_SHORTLIST_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_award_shortlist_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/award_shortlist_audit.py"
            "${CMAKE_SOURCE_DIR}/award_shortlist_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-award-shortlist-checks PRIVATE "${CM_AWARD_SHORTLIST_REFERENCE}")
    add_test(NAME award_shortlist_equivalence COMMAND cm-award-shortlist-checks "${CM_ORACLE_DIR}")
    add_test(NAME award_shortlist_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_award_shortlist_audit.py")
endif()
option(CM_AWARD_SHORTLIST_COVERAGE "Instrument AWARD_SHORTLIST.CPP checker only" OFF)
if(CM_AWARD_SHORTLIST_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/award_shortlist-coverage")
    set(CM_AWARD_SHORTLIST_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/award_shortlist-coverage/check-%p.profraw")
    add_library(cm_award_shortlist_coverage OBJECT ${CM_AWARD_SHORTLIST_SOURCES})
    target_link_libraries(cm_award_shortlist_coverage PRIVATE cm_aot)
    target_compile_options(cm_award_shortlist_coverage PRIVATE "-fprofile-instr-generate=${CM_AWARD_SHORTLIST_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_award_shortlist_coverage PRIVATE CM_AWARD_SHORTLIST_COVERAGE=1)
    target_sources(cm-award-shortlist-checks PRIVATE $<TARGET_OBJECTS:cm_award_shortlist_coverage>)
    target_compile_definitions(cm-award-shortlist-checks PRIVATE CM_AWARD_SHORTLIST_COVERAGE=1)
    target_link_options(cm-award-shortlist-checks PRIVATE "-fprofile-instr-generate=${CM_AWARD_SHORTLIST_PROFILE}")
endif()


file(GLOB CM_AWARD_MANAGER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/award_manager*.cpp")
list(FILTER CM_AWARD_MANAGER_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_AWARD_MANAGER_SOURCES})
add_executable(cm-award-manager-checks award_manager_checks.cpp)
target_link_libraries(cm-award-manager-checks PRIVATE cm_aot)
target_compile_options(cm-award-manager-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_AWARD_MANAGER_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/award_manager_reference.cpp")
    add_custom_command(OUTPUT "${CM_AWARD_MANAGER_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_award_manager_reference.py"
            "${CM_ORACLE_DIR}" "${CM_AWARD_MANAGER_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_award_manager_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/award_manager_audit.py"
            "${CMAKE_SOURCE_DIR}/award_manager_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-award-manager-checks PRIVATE "${CM_AWARD_MANAGER_REFERENCE}")
    add_test(NAME award_manager_equivalence COMMAND cm-award-manager-checks "${CM_ORACLE_DIR}")
    add_test(NAME award_manager_production COMMAND cm-award-manager-checks "${CM_ORACLE_DIR}" --production)
    add_test(NAME award_manager_original_control COMMAND cm-award-manager-checks "${CM_ORACLE_DIR}" --original-control)
    set_tests_properties(award_manager_original_control PROPERTIES ENVIRONMENT "CM_AWARD_MANAGER_ORIGINAL=1")
    add_test(NAME award_manager_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_award_manager_audit.py")
endif()
option(CM_AWARD_MANAGER_COVERAGE "Instrument AWARD_MANAGER.CPP checker only" OFF)
if(CM_AWARD_MANAGER_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/award_manager-coverage")
    set(CM_AWARD_MANAGER_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/award_manager-coverage/check-%p.profraw")
    add_library(cm_award_manager_coverage OBJECT ${CM_AWARD_MANAGER_SOURCES})
    target_link_libraries(cm_award_manager_coverage PRIVATE cm_aot)
    target_compile_options(cm_award_manager_coverage PRIVATE "-fprofile-instr-generate=${CM_AWARD_MANAGER_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_award_manager_coverage PRIVATE CM_AWARD_MANAGER_COVERAGE=1)
    target_sources(cm-award-manager-checks PRIVATE $<TARGET_OBJECTS:cm_award_manager_coverage>)
    target_compile_definitions(cm-award-manager-checks PRIVATE CM_AWARD_MANAGER_COVERAGE=1
        CM_AWARD_MANAGER_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/award_manager-coverage")
    target_link_options(cm-award-manager-checks PRIVATE "-fprofile-instr-generate=${CM_AWARD_MANAGER_PROFILE}")
endif()


set(CM_TRANSFER_MANAGER_SOURCES
    transfer_manager_adapter.cpp transfer_manager_pending.cpp transfer_manager_valuation.cpp
    transfer_manager_callbacks.cpp transfer_manager_collections.cpp transfer_manager_selection.cpp
    transfer_manager_rejection.cpp transfer_manager_permissions.cpp transfer_manager_approval.cpp
    transfer_manager_offer_contracts.cpp transfer_manager_approval_bootstrap.cpp transfer_manager_fees.cpp
    transfer_manager_installments.cpp transfer_manager_future.cpp transfer_manager_history.cpp
    transfer_manager_lifecycle.cpp transfer_manager_save.cpp transfer_manager_load.cpp
    transfer_manager_nations.cpp transfer_manager_construct.cpp transfer_manager_offer_state.cpp
    transfer_manager_schedule.cpp transfer_manager_nation_rules.cpp transfer_manager_candidate_clubs.cpp
    transfer_manager_squad_quotas.cpp transfer_manager_offer_news.cpp)
target_sources(cm_aot PRIVATE ${CM_TRANSFER_MANAGER_SOURCES})
option(CM_TRANSFER_MANAGER_COVERAGE "Instrument transfer-manager checker objects only" OFF)
if(EXISTS "${CM_ORACLE_DIR}/instructions.sqlite")
    set(CM_TRANSFER_MANAGER_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/transfer_manager_reference.cpp")
    add_custom_command(OUTPUT "${CM_TRANSFER_MANAGER_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_transfer_manager_reference.py"
            "${CM_ORACLE_DIR}" "${CM_TRANSFER_MANAGER_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_transfer_manager_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/transfer_manager_audit.py"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/transfer_manager_routines.inc"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-transfer-manager-checks transfer_manager_checks.cpp "${CM_TRANSFER_MANAGER_REFERENCE}")
    target_link_libraries(cm-transfer-manager-checks PRIVATE cm_aot)
    target_compile_options(cm-transfer-manager-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    set(CM_TRANSFER_MANAGER_TESTS)
    foreach(block pending valuation callbacks collections selection rejection permissions approvals offer_contracts
                  approval_bootstrap fees installments future history lifecycle save_section load_section nations construct
                  offer_state schedule nation_rules candidate_clubs squad_quotas offer_news)
        target_sources(cm-transfer-manager-checks PRIVATE transfer_manager_${block}_checks.cpp)
        add_test(NAME transfer_manager_${block}_equivalence COMMAND cm-transfer-manager-checks ${block})
        if(block STREQUAL "callbacks")
            add_test(NAME transfer_manager_callbacks_vectors COMMAND cm-transfer-manager-checks callbacks --vectors)
            list(APPEND CM_TRANSFER_MANAGER_TESTS transfer_manager_callbacks_vectors)
        else()
            add_test(NAME transfer_manager_${block}_production COMMAND cm-transfer-manager-checks ${block} --production)
            list(APPEND CM_TRANSFER_MANAGER_TESTS transfer_manager_${block}_production)
        endif()
        list(APPEND CM_TRANSFER_MANAGER_TESTS transfer_manager_${block}_equivalence)
    endforeach()
    add_test(NAME transfer_manager_pending_original COMMAND cm-transfer-manager-checks pending --forced-original)
    list(APPEND CM_TRANSFER_MANAGER_TESTS transfer_manager_pending_original)
    set_tests_properties(transfer_manager_pending_original PROPERTIES ENVIRONMENT "CM_TRANSFER_MANAGER_ORIGINAL=1")
    add_test(NAME transfer_manager_audit COMMAND "${Python3_EXECUTABLE}"
        "${CMAKE_SOURCE_DIR}/../tools/test_transfer_manager_audit.py")
    if(CM_TRANSFER_MANAGER_COVERAGE)
        set(CM_TRANSFER_MANAGER_PROFILE_DIR "${CMAKE_CURRENT_BINARY_DIR}/transfer-manager-coverage")
        file(MAKE_DIRECTORY "${CM_TRANSFER_MANAGER_PROFILE_DIR}")
        add_library(cm_transfer_manager_coverage OBJECT ${CM_TRANSFER_MANAGER_SOURCES})
        target_link_libraries(cm_transfer_manager_coverage PRIVATE cm_aot)
        target_compile_options(cm_transfer_manager_coverage PRIVATE
            -fprofile-instr-generate -fcoverage-mapping -ffp-contract=off)
        target_sources(cm-transfer-manager-checks PRIVATE $<TARGET_OBJECTS:cm_transfer_manager_coverage>)
        target_compile_definitions(cm-transfer-manager-checks PRIVATE CM_TRANSFER_MANAGER_COVERAGE=1
            CM_TRANSFER_MANAGER_PROFILE_DIR="${CM_TRANSFER_MANAGER_PROFILE_DIR}")
        target_link_options(cm-transfer-manager-checks PRIVATE -fprofile-instr-generate)
        set_property(TEST ${CM_TRANSFER_MANAGER_TESTS}
            APPEND PROPERTY ENVIRONMENT "LLVM_PROFILE_FILE=${CM_TRANSFER_MANAGER_PROFILE_DIR}/main-%p.profraw")
    endif()
endif()

file(GLOB CM_DATABASE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/database*.cpp")
list(FILTER CM_DATABASE_SOURCES EXCLUDE REGEX "_checks(_[a-z_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_DATABASE_SOURCES})
file(GLOB CM_DATABASE_ROUTINE_LISTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/database_routines*.inc")
file(GLOB CM_DATABASE_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/database_checks*.cpp")
add_executable(cm-database-checks ${CM_DATABASE_CHECK_SOURCES})
target_link_libraries(cm-database-checks PRIVATE cm_aot)
target_compile_options(cm-database-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_DATABASE_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/database_reference.cpp")
    add_custom_command(OUTPUT "${CM_DATABASE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_database_reference.py"
            "${CM_ORACLE_DIR}" "${CM_DATABASE_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_database_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/database_audit.py"
            "${CMAKE_SOURCE_DIR}/../tools/tactics_audit.py"
            ${CM_DATABASE_ROUTINE_LISTS}
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-database-checks PRIVATE "${CM_DATABASE_REFERENCE}")
    add_test(NAME database_equivalence COMMAND cm-database-checks "${CM_ORACLE_DIR}")
    # Reference pages call other modules' C++ owners in place, past the
    # fixtures' stubs; UTILS, DB_FILES, SCREEN_MANAGER and SHORTLIST_MANAGER
    # decline so their calls reach the stubs on both sides.
    set_tests_properties(database_equivalence PROPERTIES ENVIRONMENT "CM_UTILS_ORIGINAL=1;CM_DB_FILES_ORIGINAL=1;CM_SCREEN_MANAGER_ORIGINAL=1;CM_SHORTLIST_MANAGER_ORIGINAL=1")
    add_test(NAME database_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_database_audit.py")
endif()

# MATCH_MAN.CPP (tools/match_man_audit.py): lineups, player ratings, team selection.
file(GLOB CM_MATCH_MAN_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/match_man*.cpp")
list(FILTER CM_MATCH_MAN_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_MATCH_MAN_SOURCES})
file(GLOB CM_MATCH_MAN_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/match_man_checks*.cpp")
add_executable(cm-match-man-checks ${CM_MATCH_MAN_CHECK_SOURCES})
target_link_libraries(cm-match-man-checks PRIVATE cm_aot)
target_compile_options(cm-match-man-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-captain-selection-checks ../Tests/match/captain_selection.cpp)
target_link_libraries(cm-captain-selection-checks PRIVATE cm_aot)
target_compile_options(cm-captain-selection-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME captain_selection_corrected COMMAND cm-captain-selection-checks corrected)
add_test(NAME captain_selection_original COMMAND cm-captain-selection-checks original)
set_tests_properties(captain_selection_corrected PROPERTIES ENVIRONMENT "CM_RULE_FIXES=1")
set_tests_properties(captain_selection_original PROPERTIES ENVIRONMENT "CM_RULE_FIXES=0")
add_executable(cm-substitution-order-checks substitution_order_checks.cpp)
target_link_libraries(cm-substitution-order-checks PRIVATE cm_aot)
target_compile_options(cm-substitution-order-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/match/2262/initial.snapshot" AND EXISTS "${CM_BENCHMARK_DIR}/match/2262/match.txt")
    add_test(NAME substitution_order COMMAND cm-substitution-order-checks "${CM_BENCHMARK_DIR}/match/2262")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME match_man_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_man_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot" AND EXISTS "${CM_BENCHMARK_DIR}/match/2262/initial.snapshot" AND EXISTS "${CM_BENCHMARK_DIR}/match/2262/match.txt")
        set(CM_MATCH_MAN_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot" --match "${CM_BENCHMARK_DIR}/match/2262")
        add_test(NAME match_man_equivalence COMMAND cm-match-man-checks ${CM_MATCH_MAN_INPUTS} --mutate 4 --require-all)
        # A routine under check is never answered: with only these two checked, the cases' answers for the
        # classifier, the arranger and the pick reach both sides (tactic kind 5, the pick's announcement).
        add_test(NAME match_man_equivalence_answered COMMAND cm-match-man-checks --match "${CM_BENCHMARK_DIR}/match/2262" --only 0x10206ea0,0x102104d0 --mutate 4)
        add_test(NAME match_man_production COMMAND cm-match-man-checks ${CM_MATCH_MAN_INPUTS} --production)
    endif()
endif()
option(CM_MATCH_MAN_COVERAGE "Instrument MATCH_MAN.CPP checker only" OFF)
if(CM_MATCH_MAN_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/match-man-coverage")
    set(CM_MATCH_MAN_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/match-man-coverage/check-%p.profraw")
    add_library(cm_match_man_coverage OBJECT ${CM_MATCH_MAN_SOURCES})
    target_link_libraries(cm_match_man_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_match_man_coverage PRIVATE "-fprofile-instr-generate=${CM_MATCH_MAN_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_match_man_coverage PRIVATE CM_MATCH_MAN_COVERAGE=1)
    target_sources(cm-match-man-checks PRIVATE $<TARGET_OBJECTS:cm_match_man_coverage>)
    target_compile_definitions(cm-match-man-checks PRIVATE CM_MATCH_MAN_COVERAGE=1)
    target_link_options(cm-match-man-checks PRIVATE "-fprofile-instr-generate=${CM_MATCH_MAN_PROFILE}" -fsanitize=undefined)
endif()

# MANAGER_MANAGER.CPP (tools/manager_manager_audit.py): manager records, jobs, result tables.
add_executable(cm-club-job-rules ../Tests/management/club_jobs.cpp)
target_include_directories(cm-club-job-rules PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(cm-club-job-rules PRIVATE -Wall -Wextra -Werror -Wpedantic)
add_test(NAME club_job_rules COMMAND cm-club-job-rules)
add_executable(cm-club-hiring-checks ../Tests/management/club_hiring.cpp)
target_link_libraries(cm-club-hiring-checks PRIVATE cm_aot)
target_compile_options(cm-club-hiring-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME club_hiring_history COMMAND cm-club-hiring-checks)
set_tests_properties(club_hiring_history PROPERTIES ENVIRONMENT "CM_RULE_FIXES=1")
if(EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
    foreach(mode IN ITEMS original corrected)
        add_test(NAME club_hiring_${mode} COMMAND cm-club-hiring-checks
            "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot" ${mode})
    endforeach()
    set_tests_properties(club_hiring_corrected PROPERTIES ENVIRONMENT "CM_RULE_FIXES=1")
    set_tests_properties(club_hiring_original PROPERTIES ENVIRONMENT "CM_RULE_FIXES=0")
endif()

file(GLOB CM_MANAGER_MANAGER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/manager_manager*.cpp")
list(FILTER CM_MANAGER_MANAGER_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_MANAGER_MANAGER_SOURCES})
file(GLOB CM_MANAGER_MANAGER_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/manager_manager_checks*.cpp")
add_executable(cm-manager-manager-checks ${CM_MANAGER_MANAGER_CHECK_SOURCES})
target_link_libraries(cm-manager-manager-checks PRIVATE cm_aot)
target_compile_options(cm-manager-manager-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME manager_manager_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_manager_manager_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
        # The reference week's world (the season-day fixture is gone); it has no live capture of the module.
        set(CM_MANAGER_MANAGER_INPUTS --world "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --no-live)
        # The callees' argument registers (tools/call_arguments.py), so the trace compares arguments too.
        set(CM_MANAGER_MANAGER_TRACE --call-trace)
        if(EXISTS "${CMAKE_SOURCE_DIR}/../.local/rewrites/manager_manager/masks.txt")
            list(APPEND CM_MANAGER_MANAGER_TRACE --argument-masks "${CMAKE_SOURCE_DIR}/../.local/rewrites/manager_manager/masks.txt")
        endif()
        cm_add_sharded_test(NAME manager_manager_equivalence TARGET cm-manager-manager-checks REACHED
            ARGS ${CM_MANAGER_MANAGER_INPUTS} --mutate 4 ${CM_MANAGER_MANAGER_TRACE})
        add_test(NAME manager_manager_production COMMAND cm-manager-manager-checks ${CM_MANAGER_MANAGER_INPUTS} --production --require-all)
    endif()
endif()
option(CM_MANAGER_MANAGER_COVERAGE "Instrument MANAGER_MANAGER.CPP checker only" OFF)
if(CM_MANAGER_MANAGER_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/manager-manager-coverage")
    set(CM_MANAGER_MANAGER_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/manager-manager-coverage/check-%p.profraw")
    add_library(cm_manager_manager_coverage OBJECT ${CM_MANAGER_MANAGER_SOURCES})
    target_link_libraries(cm_manager_manager_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_manager_manager_coverage PRIVATE "-fprofile-instr-generate=${CM_MANAGER_MANAGER_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_manager_manager_coverage PRIVATE CM_MANAGER_MANAGER_COVERAGE=1)
    target_sources(cm-manager-manager-checks PRIVATE $<TARGET_OBJECTS:cm_manager_manager_coverage>)
    target_compile_definitions(cm-manager-manager-checks PRIVATE CM_MANAGER_MANAGER_COVERAGE=1)
    target_link_options(cm-manager-manager-checks PRIVATE "-fprofile-instr-generate=${CM_MANAGER_MANAGER_PROFILE}" -fsanitize=undefined)
endif()

include(discipline.cmake)

file(GLOB CM_SIPRINT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/siprint*.cpp")
list(FILTER CM_SIPRINT_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_SIPRINT_SOURCES})
add_executable(cm-siprint-checks siprint_checks.cpp)
target_link_libraries(cm-siprint-checks PRIVATE cm_aot)
target_compile_options(cm-siprint-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_SIPRINT_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/siprint_reference.cpp")
    add_custom_command(OUTPUT "${CM_SIPRINT_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_siprint_reference.py"
            "${CM_ORACLE_DIR}" "${CM_SIPRINT_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_siprint_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/siprint_audit.py"
            "${CMAKE_SOURCE_DIR}/siprint_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-siprint-checks PRIVATE "${CM_SIPRINT_REFERENCE}")
    add_test(NAME siprint_equivalence COMMAND cm-siprint-checks "${CM_ORACLE_DIR}")
    add_test(NAME siprint_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_siprint_audit.py")
endif()

option(CM_SIPRINT_COVERAGE "Instrument SIPRINT.CPP checker only" OFF)
if(CM_SIPRINT_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/siprint-coverage")
    set(CM_SIPRINT_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/siprint-coverage/check-%p.profraw")
    add_library(cm_siprint_coverage OBJECT ${CM_SIPRINT_SOURCES})
    target_link_libraries(cm_siprint_coverage PRIVATE cm_aot)
    target_compile_options(cm_siprint_coverage PRIVATE "-fprofile-instr-generate=${CM_SIPRINT_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_siprint_coverage PRIVATE CM_SIPRINT_COVERAGE=1)
    target_sources(cm-siprint-checks PRIVATE $<TARGET_OBJECTS:cm_siprint_coverage>)
    target_compile_definitions(cm-siprint-checks PRIVATE CM_SIPRINT_COVERAGE=1
        CM_SIPRINT_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/siprint-coverage")
    target_link_options(cm-siprint-checks PRIVATE "-fprofile-instr-generate=${CM_SIPRINT_PROFILE}")
endif()


add_executable(cm-staff-contracts-checks staff_contracts_checks.cpp staff_contracts_wage_checks.cpp
    staff_contracts_initialize_checks.cpp staff_contracts_proposal_checks.cpp)
target_link_libraries(cm-staff-contracts-checks PRIVATE cm_aot)
target_compile_options(cm-staff-contracts-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME staff_contracts_equivalence COMMAND cm-staff-contracts-checks)
if(Python3_EXECUTABLE)
    add_test(NAME staff_contracts_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_staff_contracts_audit.py")
endif()
option(CM_STAFF_CONTRACTS_COVERAGE "Instrument only the staff-contract checker owners" OFF)
if(CM_STAFF_CONTRACTS_COVERAGE)
    set(CM_STAFF_CONTRACTS_PROFILE_DIR "${CMAKE_CURRENT_BINARY_DIR}/staff-contracts-coverage")
    file(MAKE_DIRECTORY "${CM_STAFF_CONTRACTS_PROFILE_DIR}")
    set(CM_STAFF_CONTRACTS_PROFILE "${CM_STAFF_CONTRACTS_PROFILE_DIR}/check-%p.profraw")
    add_library(cm_staff_contracts_coverage OBJECT ${CM_STAFF_CONTRACTS_SOURCES})
    target_link_libraries(cm_staff_contracts_coverage PRIVATE cm_aot)
    target_compile_options(cm_staff_contracts_coverage PRIVATE
        "-fprofile-instr-generate=${CM_STAFF_CONTRACTS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_sources(cm-staff-contracts-checks PRIVATE $<TARGET_OBJECTS:cm_staff_contracts_coverage>)
    target_compile_definitions(cm-staff-contracts-checks PRIVATE
        CM_STAFF_CONTRACTS_PROFILE_DIR="${CM_STAFF_CONTRACTS_PROFILE_DIR}")
    target_link_options(cm-staff-contracts-checks PRIVATE "-fprofile-instr-generate=${CM_STAFF_CONTRACTS_PROFILE}")
endif()

file(GLOB CM_EUROPEAN_CUP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/european_cup*.cpp")
list(FILTER CM_EUROPEAN_CUP_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_EUROPEAN_CUP_SOURCES})
add_executable(cm-european-cup-checks european_cup_checks.cpp)
target_link_libraries(cm-european-cup-checks PRIVATE cm_aot)
target_compile_options(cm-european-cup-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_EUROPEAN_CUP_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/european_cup_reference.cpp")
    add_custom_command(OUTPUT "${CM_EUROPEAN_CUP_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_european_cup_reference.py"
            "${CM_ORACLE_DIR}" "${CM_EUROPEAN_CUP_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_european_cup_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/european_cup_audit.py"
            "${CMAKE_SOURCE_DIR}/european_cup_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-european-cup-checks PRIVATE "${CM_EUROPEAN_CUP_REFERENCE}")
    add_test(NAME european_cup_equivalence COMMAND cm-european-cup-checks "${CM_ORACLE_DIR}")
    add_test(NAME european_cup_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_european_cup_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME european_cup_career_state COMMAND cm-european-cup-checks "${CM_ORACLE_DIR}"
            "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    endif()
endif()
option(CM_EUROPEAN_CUP_COVERAGE "Instrument european_cup.cpp checker only" OFF)
if(CM_EUROPEAN_CUP_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/european-cup-coverage")
    # %m: forked children merge into one file (LLVM expands %p before fork).
    set(CM_EUROPEAN_CUP_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/european-cup-coverage/check-%m.profraw")
    add_library(cm_european_cup_coverage OBJECT ${CM_EUROPEAN_CUP_SOURCES})
    target_link_libraries(cm_european_cup_coverage PRIVATE cm_aot)
    target_compile_options(cm_european_cup_coverage PRIVATE "-fprofile-instr-generate=${CM_EUROPEAN_CUP_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_european_cup_coverage PRIVATE CM_EUROPEAN_CUP_COVERAGE=1)
    target_sources(cm-european-cup-checks PRIVATE $<TARGET_OBJECTS:cm_european_cup_coverage>)
    target_compile_definitions(cm-european-cup-checks PRIVATE CM_EUROPEAN_CUP_COVERAGE=1)
    target_link_options(cm-european-cup-checks PRIVATE "-fprofile-instr-generate=${CM_EUROPEAN_CUP_PROFILE}")
endif()


file(GLOB CM_MEDIA_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/media_*.cpp")
list(FILTER CM_MEDIA_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_MEDIA_SOURCES})
file(GLOB CM_MEDIA_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/media_*checks.cpp")
add_executable(cm-media-checks ${CM_MEDIA_CHECK_SOURCES})
target_link_libraries(cm-media-checks PRIVATE cm_aot)
target_compile_options(cm-media-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME media_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_media_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME media_equivalence COMMAND cm-media-checks "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot" --mutate 4 --require-all)
        add_test(NAME media_production COMMAND cm-media-checks "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot" --production)
        add_test(NAME media_injury_roster COMMAND cm-media-checks "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot" --injury-roster)
    endif()
endif()
option(CM_MEDIA_COVERAGE "Instrument media.cpp checker only" OFF)
if(CM_MEDIA_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/media-coverage")
    set(CM_MEDIA_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/media-coverage/check-%p.profraw")
    add_library(cm_media_coverage OBJECT ${CM_MEDIA_SOURCES})
    target_link_libraries(cm_media_coverage PRIVATE cm_aot)
    target_compile_options(cm_media_coverage PRIVATE "-fprofile-instr-generate=${CM_MEDIA_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_media_coverage PRIVATE CM_MEDIA_COVERAGE=1)
    target_sources(cm-media-checks PRIVATE $<TARGET_OBJECTS:cm_media_coverage>)
    target_compile_definitions(cm-media-checks PRIVATE CM_MEDIA_COVERAGE=1)
    target_link_options(cm-media-checks PRIVATE "-fprofile-instr-generate=${CM_MEDIA_PROFILE}")
endif()


file(GLOB CM_NEWS_SCREENS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/news_screens_*.cpp")
list(FILTER CM_NEWS_SCREENS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_NEWS_SCREENS_SOURCES})
add_executable(cm-news-screens-checks news_screens_checks.cpp)
target_link_libraries(cm-news-screens-checks PRIVATE cm_aot)
target_compile_options(cm-news-screens-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME news_screens_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_news_screens_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/ui/contract-offer/initial.snapshot")
        set(CM_NEWS_SCREENS_MASKS "${CMAKE_CURRENT_BINARY_DIR}/news_screens_masks.txt")
        add_custom_command(OUTPUT "${CM_NEWS_SCREENS_MASKS}"
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/call_arguments.py" 0x102ce710 0x102d0a50 --export "${CM_ORACLE_DIR}" > "${CM_NEWS_SCREENS_MASKS}"
            DEPENDS "${CMAKE_SOURCE_DIR}/../tools/call_arguments.py" VERBATIM)
        add_custom_target(cm-news-screens-masks DEPENDS "${CM_NEWS_SCREENS_MASKS}")
        add_dependencies(cm-news-screens-checks cm-news-screens-masks)
        add_test(NAME news_screens_equivalence COMMAND cm-news-screens-checks "${CM_BENCHMARK_DIR}/ui/contract-offer/initial.snapshot" --mutate 4 --require-all --call-trace --argument-masks "${CM_NEWS_SCREENS_MASKS}")
        add_test(NAME news_screens_production COMMAND cm-news-screens-checks "${CM_BENCHMARK_DIR}/ui/contract-offer/initial.snapshot" --production)
        add_test(NAME news_screens_controls COMMAND sh -c "\"$<TARGET_FILE:cm-news-screens-checks>\" \"$1\" --corrupt && \"$<TARGET_FILE:cm-news-screens-checks>\" \"$1\" --corrupt-trace --argument-masks \"$2\"" controls "${CM_BENCHMARK_DIR}/ui/contract-offer/initial.snapshot" "${CM_NEWS_SCREENS_MASKS}")
    endif()
endif()
add_executable(cm-news-inline-checks news_screens_inline_checks.cpp)
target_link_libraries(cm-news-inline-checks PRIVATE cm_aot)
target_compile_options(cm-news-inline-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME news_inline_answers COMMAND cm-news-inline-checks)
add_test(NAME news_inline_answers_controls COMMAND sh -c "! \"$<TARGET_FILE:cm-news-inline-checks>\" --corrupt")
option(CM_NEWS_SCREENS_COVERAGE "Instrument NEWS_SCREENS.CPP checker only" OFF)
if(CM_NEWS_SCREENS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/news-screens-coverage")
    set(CM_NEWS_SCREENS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/news-screens-coverage/check-%p.profraw")
    add_library(cm_news_screens_coverage OBJECT ${CM_NEWS_SCREENS_SOURCES})
    target_link_libraries(cm_news_screens_coverage PRIVATE cm_aot)
    target_compile_options(cm_news_screens_coverage PRIVATE "-fprofile-instr-generate=${CM_NEWS_SCREENS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_news_screens_coverage PRIVATE CM_NEWS_SCREENS_COVERAGE=1)
    target_sources(cm-news-screens-checks PRIVATE $<TARGET_OBJECTS:cm_news_screens_coverage>)
    target_compile_definitions(cm-news-screens-checks PRIVATE CM_NEWS_SCREENS_COVERAGE=1)
    target_link_options(cm-news-screens-checks PRIVATE "-fprofile-instr-generate=${CM_NEWS_SCREENS_PROFILE}")
endif()


file(GLOB CM_BRA_REG_CENTRAL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/bra_reg_central*.cpp")
list(FILTER CM_BRA_REG_CENTRAL_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_BRA_REG_CENTRAL_SOURCES})
add_executable(cm-bra-reg-central-checks bra_reg_central_checks.cpp)
target_link_libraries(cm-bra-reg-central-checks PRIVATE cm_aot)
target_compile_options(cm-bra-reg-central-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_BRA_REG_CENTRAL_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/bra_reg_central_reference.cpp")
    add_custom_command(OUTPUT "${CM_BRA_REG_CENTRAL_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_bra_reg_central_reference.py"
            "${CM_ORACLE_DIR}" "${CM_BRA_REG_CENTRAL_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_bra_reg_central_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/bra_reg_central_audit.py"
            "${CMAKE_SOURCE_DIR}/bra_reg_central_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-bra-reg-central-checks PRIVATE "${CM_BRA_REG_CENTRAL_REFERENCE}")
    add_test(NAME bra_reg_central_equivalence COMMAND cm-bra-reg-central-checks "${CM_ORACLE_DIR}")
    add_test(NAME bra_reg_central_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_bra_reg_central_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME bra_reg_central_career_state COMMAND cm-bra-reg-central-checks "${CM_ORACLE_DIR}"
            "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    endif()
endif()
option(CM_BRA_REG_CENTRAL_COVERAGE "Instrument bra_reg_central.cpp checker only" OFF)
if(CM_BRA_REG_CENTRAL_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bra-reg-central-coverage")
    set(CM_BRA_REG_CENTRAL_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/bra-reg-central-coverage/check-%p.profraw")
    add_library(cm_bra_reg_central_coverage OBJECT ${CM_BRA_REG_CENTRAL_SOURCES})
    target_link_libraries(cm_bra_reg_central_coverage PRIVATE cm_aot)
    target_compile_options(cm_bra_reg_central_coverage PRIVATE "-fprofile-instr-generate=${CM_BRA_REG_CENTRAL_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_bra_reg_central_coverage PRIVATE CM_BRA_REG_CENTRAL_COVERAGE=1)
    target_sources(cm-bra-reg-central-checks PRIVATE $<TARGET_OBJECTS:cm_bra_reg_central_coverage>)
    target_compile_definitions(cm-bra-reg-central-checks PRIVATE CM_BRA_REG_CENTRAL_COVERAGE=1)
    target_link_options(cm-bra-reg-central-checks PRIVATE "-fprofile-instr-generate=${CM_BRA_REG_CENTRAL_PROFILE}")
endif()

file(GLOB CM_BRA_REG_PARANA_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/bra_reg_parana*.cpp")
list(FILTER CM_BRA_REG_PARANA_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_BRA_REG_PARANA_SOURCES})
add_executable(cm-bra-reg-parana-checks bra_reg_parana_checks.cpp)
target_link_libraries(cm-bra-reg-parana-checks PRIVATE cm_aot)
target_compile_options(cm-bra-reg-parana-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_BRA_REG_PARANA_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/bra_reg_parana_reference.cpp")
    add_custom_command(OUTPUT "${CM_BRA_REG_PARANA_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_bra_reg_parana_reference.py"
            "${CM_ORACLE_DIR}" "${CM_BRA_REG_PARANA_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_bra_reg_parana_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/bra_reg_parana_audit.py"
            "${CMAKE_SOURCE_DIR}/bra_reg_parana_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-bra-reg-parana-checks PRIVATE "${CM_BRA_REG_PARANA_REFERENCE}")
    add_test(NAME bra_reg_parana_equivalence COMMAND cm-bra-reg-parana-checks "${CM_ORACLE_DIR}")
    add_test(NAME bra_reg_parana_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_bra_reg_parana_audit.py")
endif()
option(CM_BRA_REG_PARANA_COVERAGE "Instrument bra_reg_parana.cpp checker only" OFF)
add_library(cm_bra_reg_parana_checks OBJECT ${CM_BRA_REG_PARANA_SOURCES})
target_link_libraries(cm_bra_reg_parana_checks PRIVATE cm_aot)
target_compile_options(cm_bra_reg_parana_checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
target_compile_definitions(cm_bra_reg_parana_checks PRIVATE CM_BRA_REG_PARANA_CHECKS=1)
target_sources(cm-bra-reg-parana-checks PRIVATE $<TARGET_OBJECTS:cm_bra_reg_parana_checks>)
target_compile_definitions(cm-bra-reg-parana-checks PRIVATE CM_BRA_REG_PARANA_CHECKS=1)
if(CM_BRA_REG_PARANA_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bra-reg-parana-coverage")
    set(CM_BRA_REG_PARANA_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/bra-reg-parana-coverage/check-%p.profraw")
    target_compile_options(cm_bra_reg_parana_checks PRIVATE "-fprofile-instr-generate=${CM_BRA_REG_PARANA_PROFILE}" -fcoverage-mapping)
    target_compile_definitions(cm-bra-reg-parana-checks PRIVATE CM_BRA_REG_PARANA_COVERAGE=1
        CM_BRA_REG_PARANA_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/bra-reg-parana-coverage")
    target_link_options(cm-bra-reg-parana-checks PRIVATE "-fprofile-instr-generate=${CM_BRA_REG_PARANA_PROFILE}")
endif()


file(GLOB CM_BRA_REG_GAUCHO_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/bra_reg_gaucho*.cpp")
list(FILTER CM_BRA_REG_GAUCHO_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_BRA_REG_GAUCHO_SOURCES})
add_executable(cm-bra-reg-gaucho-checks bra_reg_gaucho_checks.cpp)
target_link_libraries(cm-bra-reg-gaucho-checks PRIVATE cm_aot)
target_compile_options(cm-bra-reg-gaucho-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_BRA_REG_GAUCHO_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/bra_reg_gaucho_reference.cpp")
    add_custom_command(OUTPUT "${CM_BRA_REG_GAUCHO_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_bra_reg_gaucho_reference.py"
            "${CM_ORACLE_DIR}" "${CM_BRA_REG_GAUCHO_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_bra_reg_gaucho_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/bra_reg_gaucho_audit.py"
            "${CMAKE_SOURCE_DIR}/bra_reg_gaucho_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-bra-reg-gaucho-checks PRIVATE "${CM_BRA_REG_GAUCHO_REFERENCE}")
    add_test(NAME bra_reg_gaucho_equivalence COMMAND cm-bra-reg-gaucho-checks "${CM_ORACLE_DIR}")
    add_test(NAME bra_reg_gaucho_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_bra_reg_gaucho_audit.py")
endif()
option(CM_BRA_REG_GAUCHO_COVERAGE "Instrument bra_reg_gaucho.cpp checker only" OFF)
add_library(cm_bra_reg_gaucho_checks OBJECT ${CM_BRA_REG_GAUCHO_SOURCES})
target_link_libraries(cm_bra_reg_gaucho_checks PRIVATE cm_aot)
target_compile_options(cm_bra_reg_gaucho_checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
target_compile_definitions(cm_bra_reg_gaucho_checks PRIVATE CM_BRA_REG_GAUCHO_CHECKS=1)
target_sources(cm-bra-reg-gaucho-checks PRIVATE $<TARGET_OBJECTS:cm_bra_reg_gaucho_checks>)
target_compile_definitions(cm-bra-reg-gaucho-checks PRIVATE CM_BRA_REG_GAUCHO_CHECKS=1)
if(CM_BRA_REG_GAUCHO_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bra-reg-gaucho-coverage")
    set(CM_BRA_REG_GAUCHO_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/bra-reg-gaucho-coverage/check-%p.profraw")
    target_compile_options(cm_bra_reg_gaucho_checks PRIVATE "-fprofile-instr-generate=${CM_BRA_REG_GAUCHO_PROFILE}" -fcoverage-mapping)
    target_compile_definitions(cm-bra-reg-gaucho-checks PRIVATE CM_BRA_REG_GAUCHO_COVERAGE=1
        CM_BRA_REG_GAUCHO_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/bra-reg-gaucho-coverage")
    target_link_options(cm-bra-reg-gaucho-checks PRIVATE "-fprofile-instr-generate=${CM_BRA_REG_GAUCHO_PROFILE}")
endif()


file(GLOB CM_DB_FILES_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/db_files*.cpp")
list(FILTER CM_DB_FILES_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_DB_FILES_SOURCES})
add_executable(cm-db-files-checks db_files_checks.cpp)
target_link_libraries(cm-db-files-checks PRIVATE cm_aot)
target_compile_options(cm-db-files-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_DB_FILES_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/db_files_reference.cpp")
    add_custom_command(OUTPUT "${CM_DB_FILES_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_db_files_reference.py"
            "${CM_ORACLE_DIR}" "${CM_DB_FILES_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_db_files_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/db_files_audit.py"
            "${CMAKE_SOURCE_DIR}/db_files_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-db-files-checks PRIVATE "${CM_DB_FILES_REFERENCE}")
    add_test(NAME db_files_equivalence COMMAND cm-db-files-checks "${CM_ORACLE_DIR}")
    add_test(NAME db_files_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_db_files_audit.py")
endif()
option(CM_DB_FILES_COVERAGE "Instrument DB_FILES.CPP checker only" OFF)
if(CM_DB_FILES_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/db_files-coverage")
    set(CM_DB_FILES_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/db_files-coverage/check-%p.profraw")
    add_library(cm_db_files_coverage OBJECT ${CM_DB_FILES_SOURCES})
    target_link_libraries(cm_db_files_coverage PRIVATE cm_aot)
    target_compile_options(cm_db_files_coverage PRIVATE "-fprofile-instr-generate=${CM_DB_FILES_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_db_files_coverage PRIVATE CM_DB_FILES_COVERAGE=1)
    target_sources(cm-db-files-checks PRIVATE $<TARGET_OBJECTS:cm_db_files_coverage>)
    target_compile_definitions(cm-db-files-checks PRIVATE CM_DB_FILES_COVERAGE=1
        CM_DB_FILES_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/db_files-coverage")
    target_link_options(cm-db-files-checks PRIVATE "-fprofile-instr-generate=${CM_DB_FILES_PROFILE}")
endif()


file(GLOB CM_UTILS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/utils_*.cpp")
list(FILTER CM_UTILS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_UTILS_SOURCES})
add_executable(cm-utils-checks utils_checks.cpp)
target_link_libraries(cm-utils-checks PRIVATE cm_aot)
target_compile_options(cm-utils-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_UTILS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/utils_reference.cpp")
    add_custom_command(OUTPUT "${CM_UTILS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_utils_reference.py"
            "${CM_ORACLE_DIR}" "${CM_UTILS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_utils_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/utils_audit.py"
            "${CMAKE_SOURCE_DIR}/utils_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-utils-checks PRIVATE "${CM_UTILS_REFERENCE}")
    add_test(NAME utils_equivalence COMMAND cm-utils-checks "${CM_ORACLE_DIR}")
    add_test(NAME utils_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_utils_audit.py")
endif()
option(CM_UTILS_COVERAGE "Instrument UTILS.CPP checker only" OFF)
if(CM_UTILS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/utils-coverage")
    set(CM_UTILS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/utils-coverage/check-%p.profraw")
    add_library(cm_utils_coverage OBJECT ${CM_UTILS_SOURCES})
    target_link_libraries(cm_utils_coverage PRIVATE cm_aot)
    target_compile_options(cm_utils_coverage PRIVATE "-fprofile-instr-generate=${CM_UTILS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    # The hook-free original too: which of its instructions the checks execute.
    set_source_files_properties("${CM_UTILS_REFERENCE}" PROPERTIES COMPILE_OPTIONS
        "-fprofile-instr-generate=${CM_UTILS_PROFILE};-fcoverage-mapping")
    target_compile_definitions(cm_utils_coverage PRIVATE CM_UTILS_COVERAGE=1)
    target_sources(cm-utils-checks PRIVATE $<TARGET_OBJECTS:cm_utils_coverage>)
    target_compile_definitions(cm-utils-checks PRIVATE CM_UTILS_COVERAGE=1
        CM_UTILS_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/utils-coverage")
    target_link_options(cm-utils-checks PRIVATE "-fprofile-instr-generate=${CM_UTILS_PROFILE}")
endif()


file(GLOB CM_FILE_SCREENS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/file_screens_*.cpp")
list(FILTER CM_FILE_SCREENS_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_FILE_SCREENS_SOURCES})
add_executable(cm-file-screens-checks file_screens_checks.cpp)
target_link_libraries(cm-file-screens-checks PRIVATE cm_aot)
target_compile_options(cm-file-screens-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_FILE_SCREENS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/file_screens_reference.cpp")
    add_custom_command(OUTPUT "${CM_FILE_SCREENS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_file_screens_reference.py"
            "${CM_ORACLE_DIR}" "${CM_FILE_SCREENS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_file_screens_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/file_screens_audit.py"
            "${CMAKE_SOURCE_DIR}/file_screens_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-file-screens-checks PRIVATE "${CM_FILE_SCREENS_REFERENCE}")
    if(EXISTS "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot" AND EXISTS "${CMAKE_SOURCE_DIR}/../saves/Mac-Teste-Validado-Pos-Jogo.sav")
        add_test(NAME file_screens_equivalence COMMAND cm-file-screens-checks "${CM_ORACLE_DIR}" "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot"
            "${CMAKE_SOURCE_DIR}/../saves/Mac-Teste-Validado-Pos-Jogo.sav")
    elseif(EXISTS "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot")
        add_test(NAME file_screens_equivalence COMMAND cm-file-screens-checks "${CM_ORACLE_DIR}" "${CM_BENCHMARK_DIR}/ui/game-save/initial.snapshot")
    else()
        add_test(NAME file_screens_equivalence COMMAND cm-file-screens-checks "${CM_ORACLE_DIR}")
    endif()
    add_test(NAME file_screens_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_file_screens_audit.py")
endif()
option(CM_FILE_SCREENS_COVERAGE "Instrument FILE_SCREENS.CPP checker only" OFF)
if(CM_FILE_SCREENS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/file_screens-coverage")
    set(CM_FILE_SCREENS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/file_screens-coverage/check-%p.profraw")
    add_library(cm_file_screens_coverage OBJECT ${CM_FILE_SCREENS_SOURCES})
    target_link_libraries(cm_file_screens_coverage PRIVATE cm_aot)
    target_compile_options(cm_file_screens_coverage PRIVATE "-fprofile-instr-generate=${CM_FILE_SCREENS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    # The hook-free original too: which of its instructions the checks execute.
    set_source_files_properties("${CM_FILE_SCREENS_REFERENCE}" PROPERTIES COMPILE_OPTIONS
        "-fprofile-instr-generate=${CM_FILE_SCREENS_PROFILE};-fcoverage-mapping")
    target_compile_definitions(cm_file_screens_coverage PRIVATE CM_FILE_SCREENS_COVERAGE=1)
    target_sources(cm-file-screens-checks PRIVATE $<TARGET_OBJECTS:cm_file_screens_coverage>)
    target_compile_definitions(cm-file-screens-checks PRIVATE CM_FILE_SCREENS_COVERAGE=1
        CM_FILE_SCREENS_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/file_screens-coverage")
    target_link_options(cm-file-screens-checks PRIVATE "-fprofile-instr-generate=${CM_FILE_SCREENS_PROFILE}")
endif()

file(GLOB CM_CUP_STAGE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cup_stage*.cpp")
list(FILTER CM_CUP_STAGE_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_CUP_STAGE_SOURCES})
add_executable(cm-cup-stage-checks cup_stage_checks.cpp)
target_link_libraries(cm-cup-stage-checks PRIVATE cm_aot)
target_compile_options(cm-cup-stage-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_CUP_STAGE_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/cup_stage_reference.cpp")
    add_custom_command(OUTPUT "${CM_CUP_STAGE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_cup_stage_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CUP_STAGE_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_cup_stage_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/cup_stage_audit.py"
            "${CMAKE_SOURCE_DIR}/cup_stage_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-cup-stage-checks PRIVATE "${CM_CUP_STAGE_REFERENCE}")
    add_test(NAME cup_stage_equivalence COMMAND cm-cup-stage-checks "${CM_ORACLE_DIR}")
    add_test(NAME cup_stage_production COMMAND cm-cup-stage-checks "${CM_ORACLE_DIR}" --production)
    add_test(NAME cup_stage_original_control COMMAND cm-cup-stage-checks "${CM_ORACLE_DIR}" --original-control)
    set_tests_properties(cup_stage_original_control PROPERTIES ENVIRONMENT "CM_CUP_STAGE_ORIGINAL=1")
    add_test(NAME cup_stage_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_cup_stage_audit.py")
endif()
option(CM_CUP_STAGE_COVERAGE "Instrument CUP_STAGE.CPP checker only" OFF)
if(CM_CUP_STAGE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/cup_stage-coverage")
    set(CM_CUP_STAGE_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/cup_stage-coverage/check-%p.profraw")
    add_library(cm_cup_stage_coverage OBJECT ${CM_CUP_STAGE_SOURCES})
    target_link_libraries(cm_cup_stage_coverage PRIVATE cm_aot)
    target_compile_options(cm_cup_stage_coverage PRIVATE "-fprofile-instr-generate=${CM_CUP_STAGE_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_cup_stage_coverage PRIVATE CM_CUP_STAGE_COVERAGE=1)
    target_sources(cm-cup-stage-checks PRIVATE $<TARGET_OBJECTS:cm_cup_stage_coverage>)
    target_compile_definitions(cm-cup-stage-checks PRIVATE CM_CUP_STAGE_COVERAGE=1
        CM_CUP_STAGE_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/cup_stage-coverage")
    target_link_options(cm-cup-stage-checks PRIVATE "-fprofile-instr-generate=${CM_CUP_STAGE_PROFILE}")
endif()

# The sort family (qsort4x.c, qsort8x.c, the byte sort and their entry) in C++.
file(GLOB CM_QSORT4X_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/qsort4x*.cpp")
list(FILTER CM_QSORT4X_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_QSORT4X_SOURCES})
add_executable(cm-qsort4x-checks qsort4x_checks.cpp)
target_link_libraries(cm-qsort4x-checks PRIVATE cm_aot)
target_compile_options(cm-qsort4x-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_QSORT4X_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/qsort4x_reference.cpp")
    add_custom_command(OUTPUT "${CM_QSORT4X_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_qsort4x_reference.py"
            "${CM_ORACLE_DIR}" "${CM_QSORT4X_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_qsort4x_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/qsort4x_audit.py"
            "${CMAKE_SOURCE_DIR}/qsort4x_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-qsort4x-checks PRIVATE "${CM_QSORT4X_REFERENCE}")
    add_test(NAME qsort4x_equivalence COMMAND cm-qsort4x-checks "${CM_ORACLE_DIR}")
    add_test(NAME qsort4x_original_override COMMAND "${CMAKE_COMMAND}" -E env CM_QSORT4X_ORIGINAL=1
        $<TARGET_FILE:cm-qsort4x-checks> "${CM_ORACLE_DIR}" --original-routing)
    add_test(NAME qsort4x_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_qsort4x_audit.py")
endif()
# The comparator glue called without the dispatcher (comparator_glue.cpp, in cm_aot) against the dispatcher path.
add_executable(cm-comparator-glue-checks comparator_glue_checks.cpp)
target_link_libraries(cm-comparator-glue-checks PRIVATE cm_aot)
target_compile_options(cm-comparator-glue-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME comparator_glue_equivalence COMMAND cm-comparator-glue-checks "${CM_ORACLE_DIR}")
    add_test(NAME comparator_glue_declining_owners COMMAND "${CMAKE_COMMAND}" -E env CM_PLAYER_STATS_ORIGINAL=1
        CM_SHORTLIST_MANAGER_ORIGINAL=1 $<TARGET_FILE:cm-comparator-glue-checks> "${CM_ORACLE_DIR}")
    add_test(NAME comparator_glue_profile_declines COMMAND "${CMAKE_COMMAND}" -E env CM_AOT_MATCH_PC_PROFILE=1
        $<TARGET_FILE:cm-comparator-glue-checks> "${CM_ORACLE_DIR}" --profile)
endif()

# FINANCE.CPP (tools/finance_audit.py): club accounts, budgets, the daily and seasonal passes and the finance news.
file(GLOB CM_FINANCE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/finance*.cpp")
list(FILTER CM_FINANCE_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_FINANCE_SOURCES})
file(GLOB CM_FINANCE_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/finance_checks*.cpp")
add_executable(cm-finance-checks ${CM_FINANCE_CHECK_SOURCES})
target_link_libraries(cm-finance-checks PRIVATE cm_aot)
target_compile_options(cm-finance-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME finance_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_finance_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_FINANCE_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME finance_equivalence COMMAND cm-finance-checks ${CM_FINANCE_INPUTS} --mutate 4 --call-trace --require-all)
        add_test(NAME finance_production COMMAND cm-finance-checks ${CM_FINANCE_INPUTS} --production --require-all)
    endif()
endif()
option(CM_FINANCE_COVERAGE "Instrument FINANCE.CPP checker only" OFF)
if(CM_FINANCE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/finance-coverage")
    set(CM_FINANCE_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/finance-coverage/check-%p.profraw")
    add_library(cm_finance_coverage OBJECT ${CM_FINANCE_SOURCES})
    target_link_libraries(cm_finance_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_finance_coverage PRIVATE "-fprofile-instr-generate=${CM_FINANCE_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_finance_coverage PRIVATE CM_FINANCE_COVERAGE=1)
    target_sources(cm-finance-checks PRIVATE $<TARGET_OBJECTS:cm_finance_coverage>)
    target_compile_definitions(cm-finance-checks PRIVATE CM_FINANCE_COVERAGE=1)
    target_link_options(cm-finance-checks PRIVATE "-fprofile-instr-generate=${CM_FINANCE_PROFILE}" -fsanitize=undefined)
endif()

# HUMAN_MANAGER.CPP (tools/human_manager_audit.py): the human managers' records, tactic slots, lists and file.
file(GLOB CM_HUMAN_MANAGER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/human_manager*.cpp")
list(FILTER CM_HUMAN_MANAGER_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_HUMAN_MANAGER_SOURCES})
file(GLOB CM_HUMAN_MANAGER_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/human_manager_checks*.cpp")
add_executable(cm-human-manager-checks ${CM_HUMAN_MANAGER_CHECK_SOURCES})
target_link_libraries(cm-human-manager-checks PRIVATE cm_aot)
target_compile_options(cm-human-manager-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME human_manager_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_human_manager_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
        add_test(NAME human_manager_club_control COMMAND cm-human-manager-checks
            --world "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot" --only 0x1014c2e0 --corrupt)
        set_tests_properties(human_manager_club_control PROPERTIES
            ENVIRONMENT "CM_HUMAN_MANAGER_BLOCK=records;CM_HUMAN_MANAGER_LABEL=manager below the humans")
    endif()
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_HUMAN_MANAGER_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME human_manager_equivalence COMMAND cm-human-manager-checks ${CM_HUMAN_MANAGER_INPUTS} --mutate 4 --call-trace --require-all)
        add_test(NAME human_manager_production COMMAND cm-human-manager-checks ${CM_HUMAN_MANAGER_INPUTS} --production --require-all)
    endif()
endif()
option(CM_HUMAN_MANAGER_COVERAGE "Instrument HUMAN_MANAGER.CPP checker only" OFF)
if(CM_HUMAN_MANAGER_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/human_manager-coverage")
    set(CM_HUMAN_MANAGER_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/human_manager-coverage/check-%p.profraw")
    add_library(cm_human_manager_coverage OBJECT ${CM_HUMAN_MANAGER_SOURCES})
    target_link_libraries(cm_human_manager_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_human_manager_coverage PRIVATE "-fprofile-instr-generate=${CM_HUMAN_MANAGER_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_human_manager_coverage PRIVATE CM_HUMAN_MANAGER_COVERAGE=1)
    target_sources(cm-human-manager-checks PRIVATE $<TARGET_OBJECTS:cm_human_manager_coverage>)
    target_compile_definitions(cm-human-manager-checks PRIVATE CM_HUMAN_MANAGER_COVERAGE=1)
    target_link_options(cm-human-manager-checks PRIVATE "-fprofile-instr-generate=${CM_HUMAN_MANAGER_PROFILE}" -fsanitize=undefined)
endif()

# fog_of_war.cpp (tools/fog_of_war_audit.py): what each human manager knows of every person.
file(GLOB CM_FOG_OF_WAR_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fog_of_war*.cpp")
list(FILTER CM_FOG_OF_WAR_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_FOG_OF_WAR_SOURCES})
file(GLOB CM_FOG_OF_WAR_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fog_of_war_checks*.cpp")
add_executable(cm-fog-of-war-checks ${CM_FOG_OF_WAR_CHECK_SOURCES})
target_link_libraries(cm-fog-of-war-checks PRIVATE cm_aot)
target_compile_options(cm-fog-of-war-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME fog_of_war_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_fog_of_war_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_FOG_OF_WAR_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME fog_of_war_equivalence COMMAND cm-fog-of-war-checks ${CM_FOG_OF_WAR_INPUTS} --mutate 4 --call-trace --require-all)
        add_test(NAME fog_of_war_production COMMAND cm-fog-of-war-checks ${CM_FOG_OF_WAR_INPUTS} --production --require-all)
    endif()
endif()
option(CM_FOG_OF_WAR_COVERAGE "Instrument fog_of_war.cpp checker only" OFF)
if(CM_FOG_OF_WAR_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/fog_of_war-coverage")
    set(CM_FOG_OF_WAR_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/fog_of_war-coverage/check-%p.profraw")
    add_library(cm_fog_of_war_coverage OBJECT ${CM_FOG_OF_WAR_SOURCES})
    target_link_libraries(cm_fog_of_war_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_fog_of_war_coverage PRIVATE "-fprofile-instr-generate=${CM_FOG_OF_WAR_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_fog_of_war_coverage PRIVATE CM_FOG_OF_WAR_COVERAGE=1)
    target_sources(cm-fog-of-war-checks PRIVATE $<TARGET_OBJECTS:cm_fog_of_war_coverage>)
    target_compile_definitions(cm-fog-of-war-checks PRIVATE CM_FOG_OF_WAR_COVERAGE=1)
    target_link_options(cm-fog-of-war-checks PRIVATE "-fprofile-instr-generate=${CM_FOG_OF_WAR_PROFILE}" -fsanitize=undefined)
endif()

# COMP.CPP (tools/comp_audit.py): the base competition class. The glob is comp_*.cpp: competition_*.cpp and
# compiler_*.cpp belong to other owners.
file(GLOB CM_COMP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp_*.cpp")
list(FILTER CM_COMP_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
list(FILTER CM_COMP_SOURCES EXCLUDE REGEX "/comp_util(_[a-z0-9_]+)?\\.cpp$")  # COMP_UTIL.CPP's own, below
target_sources(cm_aot PRIVATE ${CM_COMP_SOURCES})
file(GLOB CM_COMP_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp_checks*.cpp")
add_executable(cm-comp-checks ${CM_COMP_CHECK_SOURCES})
target_link_libraries(cm-comp-checks PRIVATE cm_aot)
target_compile_options(cm-comp-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_executable(cm-comp-delegation-checks ../Tests/comp/delegation.cpp)
    cm_adapter_checker(cm-comp-delegation-checks)
    add_test(NAME comp_delegation COMMAND cm-comp-delegation-checks)
    add_test(NAME comp_delegation_profile COMMAND cm-comp-delegation-checks)
    set_tests_properties(comp_delegation_profile PROPERTIES ENVIRONMENT "CM_AOT_MATCH_PC_PROFILE=1")
    add_test(NAME comp_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_comp_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_COMP_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME comp_equivalence COMMAND cm-comp-checks ${CM_COMP_INPUTS} --mutate 4 --call-trace --require-all)
        add_test(NAME comp_production COMMAND cm-comp-checks ${CM_COMP_INPUTS} --production --require-all)
    endif()
endif()
option(CM_COMP_COVERAGE "Instrument COMP.CPP checker only" OFF)
if(CM_COMP_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/comp-coverage")
    set(CM_COMP_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/comp-coverage/check-%p.profraw")
    add_library(cm_comp_coverage OBJECT ${CM_COMP_SOURCES})
    target_link_libraries(cm_comp_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_comp_coverage PRIVATE "-fprofile-instr-generate=${CM_COMP_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_comp_coverage PRIVATE CM_COMP_COVERAGE=1)
    target_sources(cm-comp-checks PRIVATE $<TARGET_OBJECTS:cm_comp_coverage>)
    target_compile_definitions(cm-comp-checks PRIVATE CM_COMP_COVERAGE=1)
    target_link_options(cm-comp-checks PRIVATE "-fprofile-instr-generate=${CM_COMP_PROFILE}" -fsanitize=undefined)
endif()

# LEAGUE.CPP (tools/league_audit.py): the base league class. The glob is league_base_*.cpp:
# league_selection_layout.cpp and league_standings_layout.cpp belong to other owners.
file(GLOB CM_LEAGUE_BASE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/league_base_*.cpp")
list(FILTER CM_LEAGUE_BASE_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_LEAGUE_BASE_SOURCES})
file(GLOB CM_LEAGUE_BASE_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/league_base_checks*.cpp")
add_executable(cm-league-base-checks ${CM_LEAGUE_BASE_CHECK_SOURCES})
target_link_libraries(cm-league-base-checks PRIVATE cm_aot)
target_compile_options(cm-league-base-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME league_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_league_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_LEAGUE_BASE_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        # --require-all joins these once every entry is routed (tools/league_audit.py COMPLETE).
        add_test(NAME league_equivalence COMMAND cm-league-base-checks ${CM_LEAGUE_BASE_INPUTS} --mutate 4 --call-trace)
        add_test(NAME league_production COMMAND cm-league-base-checks ${CM_LEAGUE_BASE_INPUTS} --production --require-all)
    endif()
endif()
option(CM_LEAGUE_BASE_COVERAGE "Instrument LEAGUE.CPP checker only" OFF)
if(CM_LEAGUE_BASE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/league-base-coverage")
    set(CM_LEAGUE_BASE_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/league-base-coverage/check-%p.profraw")
    add_library(cm_league_base_coverage OBJECT ${CM_LEAGUE_BASE_SOURCES})
    target_link_libraries(cm_league_base_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_league_base_coverage PRIVATE "-fprofile-instr-generate=${CM_LEAGUE_BASE_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_league_base_coverage PRIVATE CM_LEAGUE_BASE_COVERAGE=1)
    target_sources(cm-league-base-checks PRIVATE $<TARGET_OBJECTS:cm_league_base_coverage>)
    target_compile_definitions(cm-league-base-checks PRIVATE CM_LEAGUE_BASE_COVERAGE=1)
    target_link_options(cm-league-base-checks PRIVATE "-fprofile-instr-generate=${CM_LEAGUE_BASE_PROFILE}" -fsanitize=undefined)
endif()

# CUP.CPP (tools/cup_audit.py): the base cup class. The glob is cup_base_*.cpp: cup_stage*.cpp is CUP_STAGE.CPP.
file(GLOB CM_CUP_BASE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cup_base_*.cpp")
list(FILTER CM_CUP_BASE_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_CUP_BASE_SOURCES})
file(GLOB CM_CUP_BASE_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cup_base_checks*.cpp")
add_executable(cm-cup-base-checks ${CM_CUP_BASE_CHECK_SOURCES})
target_link_libraries(cm-cup-base-checks PRIVATE cm_aot)
target_compile_options(cm-cup-base-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME cup_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_cup_audit.py")
    # COMP_UTIL.CPP (tools/comp_util_audit.py): inventory only, nothing routed yet (ZERO_ROUTED).
    add_test(NAME comp_util_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_comp_util_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_CUP_BASE_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        # --require-all joins these once every entry is routed (tools/cup_audit.py COMPLETE). season-day predates
        # the English rule changes: its snapshot needs the original rules.
        add_test(NAME cup_equivalence COMMAND cm-cup-base-checks ${CM_CUP_BASE_INPUTS} --mutate 4 --call-trace)
        add_test(NAME cup_production COMMAND cm-cup-base-checks ${CM_CUP_BASE_INPUTS} --production --require-all)
        set_tests_properties(cup_equivalence cup_production PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1")
    endif()
endif()
option(CM_CUP_BASE_COVERAGE "Instrument CUP.CPP checker only" OFF)
if(CM_CUP_BASE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/cup-base-coverage")
    set(CM_CUP_BASE_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/cup-base-coverage/check-%m.profraw")
    add_library(cm_cup_base_coverage OBJECT ${CM_CUP_BASE_SOURCES})
    target_link_libraries(cm_cup_base_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_cup_base_coverage PRIVATE "-fprofile-instr-generate=${CM_CUP_BASE_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_cup_base_coverage PRIVATE CM_CUP_BASE_COVERAGE=1)
    target_sources(cm-cup-base-checks PRIVATE $<TARGET_OBJECTS:cm_cup_base_coverage>)
    target_compile_definitions(cm-cup-base-checks PRIVATE CM_CUP_BASE_COVERAGE=1)
    target_link_options(cm-cup-base-checks PRIVATE "-fprofile-instr-generate=${CM_CUP_BASE_PROFILE}" -fsanitize=undefined)
endif()

# COMP_UTIL.CPP (tools/comp_util_audit.py): competition utilities. Every entry is routed (COMPLETE), so the production
# test requires all 36 (the unit's 35 and the claimed neighbour 0x10462b80); comp_util_audit's test is registered with
# the cup's above.
file(GLOB CM_COMP_UTIL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp_util*.cpp")
list(FILTER CM_COMP_UTIL_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_COMP_UTIL_SOURCES})
file(GLOB CM_COMP_UTIL_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp_util_checks*.cpp")
add_executable(cm-comp-util-checks ${CM_COMP_UTIL_CHECK_SOURCES})
target_link_libraries(cm-comp-util-checks PRIVATE cm_aot)
target_include_directories(cm-comp-util-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_compile_options(cm-comp-util-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    set(CM_COMP_UTIL_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    # season-day predates the English rule changes: its snapshot needs the original rules.
    add_test(NAME comp_util_equivalence COMMAND cm-comp-util-checks ${CM_COMP_UTIL_INPUTS} --mutate 4 --call-trace)
    add_test(NAME comp_util_production COMMAND cm-comp-util-checks ${CM_COMP_UTIL_INPUTS} --production --require-all)
    set_tests_properties(comp_util_equivalence comp_util_production PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1")
endif()
option(CM_COMP_UTIL_COVERAGE "Instrument COMP_UTIL.CPP checker only" OFF)
if(CM_COMP_UTIL_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/comp-util-coverage")
    set(CM_COMP_UTIL_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/comp-util-coverage/check-%m.profraw")
    add_library(cm_comp_util_coverage OBJECT ${CM_COMP_UTIL_SOURCES})
    target_link_libraries(cm_comp_util_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_comp_util_coverage PRIVATE "-fprofile-instr-generate=${CM_COMP_UTIL_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_comp_util_coverage PRIVATE CM_COMP_UTIL_COVERAGE=1)
    target_sources(cm-comp-util-checks PRIVATE $<TARGET_OBJECTS:cm_comp_util_coverage>)
    target_compile_definitions(cm-comp-util-checks PRIVATE CM_COMP_UTIL_COVERAGE=1)
    target_link_options(cm-comp-util-checks PRIVATE "-fprofile-instr-generate=${CM_COMP_UTIL_PROFILE}" -fsanitize=undefined)
endif()

# PLAYER_REGEN.CPP (tools/player_regen_audit.py): retirements, newgen players and staff. The module is not complete: the
# production test names no --require-all until every entry is routed (COMPLETE).
file(GLOB CM_PLAYER_REGEN_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/player_regen*.cpp")
list(FILTER CM_PLAYER_REGEN_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_PLAYER_REGEN_SOURCES})
file(GLOB CM_PLAYER_REGEN_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/player_regen_checks*.cpp")
add_executable(cm-player-regen-checks ${CM_PLAYER_REGEN_CHECK_SOURCES})
target_link_libraries(cm-player-regen-checks PRIVATE cm_aot)
target_compile_options(cm-player-regen-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME player_regen_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_player_regen_audit.py")
    set(CM_PLAYER_REGEN_INPUTS "")
    foreach(capture season-day multi-week)
        if(EXISTS "${CM_BENCHMARK_DIR}/world/${capture}/initial.snapshot")
            set(CM_PLAYER_REGEN_INPUTS --world "${CM_BENCHMARK_DIR}/world/${capture}/initial.snapshot")
            break()
        endif()
    endforeach()
    if(CM_PLAYER_REGEN_INPUTS)
        # Both captures use the original English competition rules.
        add_test(NAME player_regen_equivalence COMMAND cm-player-regen-checks ${CM_PLAYER_REGEN_INPUTS} --mutate 4 --call-trace --require-all)
        add_test(NAME player_regen_production COMMAND cm-player-regen-checks ${CM_PLAYER_REGEN_INPUTS} --production)
        set_tests_properties(player_regen_equivalence player_regen_production PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1")
    endif()
endif()
option(CM_PLAYER_REGEN_COVERAGE "Instrument PLAYER_REGEN.CPP checker only" OFF)
if(CM_PLAYER_REGEN_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/player-regen-coverage")
    set(CM_PLAYER_REGEN_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/player-regen-coverage/check-%m.profraw")
    add_library(cm_player_regen_coverage OBJECT ${CM_PLAYER_REGEN_SOURCES})
    target_link_libraries(cm_player_regen_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_player_regen_coverage PRIVATE "-fprofile-instr-generate=${CM_PLAYER_REGEN_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_player_regen_coverage PRIVATE CM_PLAYER_REGEN_COVERAGE=1)
    target_sources(cm-player-regen-checks PRIVATE $<TARGET_OBJECTS:cm_player_regen_coverage>)
    target_compile_definitions(cm-player-regen-checks PRIVATE CM_PLAYER_REGEN_COVERAGE=1)
    target_link_options(cm-player-regen-checks PRIVATE "-fprofile-instr-generate=${CM_PLAYER_REGEN_PROFILE}" -fsanitize=undefined)
endif()

# GAME.CPP (tools/game_unit_audit.py): the application's game object (start-up, the daily loop and its helpers). The files are
# game_unit*; game_config* is GAME_CONFIG.CPP, another unit. The module is not complete: the production test names no
# --require-all until every entry is routed (COMPLETE).
file(GLOB CM_GAME_UNIT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game_unit*.cpp")
list(FILTER CM_GAME_UNIT_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_GAME_UNIT_SOURCES})
file(GLOB CM_GAME_UNIT_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game_unit_checks*.cpp")
add_executable(cm-game-unit-checks ${CM_GAME_UNIT_CHECK_SOURCES})
target_link_libraries(cm-game-unit-checks PRIVATE cm_aot)
target_compile_options(cm-game-unit-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME game_unit_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_game_unit_audit.py")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
    set(CM_GAME_UNIT_INPUTS --world "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
    cm_add_sharded_test(NAME game_unit_equivalence TARGET cm-game-unit-checks REACHED ARGS ${CM_GAME_UNIT_INPUTS} --mutate 4 --call-trace)
    add_test(NAME game_unit_production COMMAND cm-game-unit-checks ${CM_GAME_UNIT_INPUTS} --production)
endif()
option(CM_GAME_UNIT_COVERAGE "Instrument GAME.CPP checker only" OFF)
if(CM_GAME_UNIT_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/game-unit-coverage")
    set(CM_GAME_UNIT_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/game-unit-coverage/check-%m.profraw")
    add_library(cm_game_unit_coverage OBJECT ${CM_GAME_UNIT_SOURCES})
    target_link_libraries(cm_game_unit_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_game_unit_coverage PRIVATE "-fprofile-instr-generate=${CM_GAME_UNIT_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_game_unit_coverage PRIVATE CM_GAME_UNIT_COVERAGE=1)
    target_sources(cm-game-unit-checks PRIVATE $<TARGET_OBJECTS:cm_game_unit_coverage>)
    target_compile_definitions(cm-game-unit-checks PRIVATE CM_GAME_UNIT_COVERAGE=1)
    target_link_options(cm-game-unit-checks PRIVATE "-fprofile-instr-generate=${CM_GAME_UNIT_PROFILE}" -fsanitize=undefined)
endif()

# The league engine (tools/league_engine_audit.py): one engine for the Italian series ITA_SER_A/B/C1A/C1B/C2A/C2B/C2C.CPP and the
# English leagues (ENG_SECOND.CPP, ENG_THIRD.CPP), a profile per league. The module is not complete: the production test names no --require-all until every entry is routed (COMPLETE).
# The inputs are the 26-country career (multi-week), whose world holds Serie A, B, C1/A and C1/B; the checker builds the three C2
# series on fresh objects with the original constructors.
file(GLOB CM_LEAGUE_ENGINE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/league_engine*.cpp")
list(FILTER CM_LEAGUE_ENGINE_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_LEAGUE_ENGINE_SOURCES})
# The machinery the competition engines share: the sites helpers (in the app) and the checker harness (checkers only: it
# has no main of its own, each family's checker passes its descriptor to run_checks).
target_sources(cm_aot PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/competition_engine_common.cpp")
file(GLOB CM_LEAGUE_ENGINE_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/league_engine_checks*.cpp")
add_executable(cm-league-engine-checks ${CM_LEAGUE_ENGINE_CHECK_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/competition_engine_checks.cpp")
target_link_libraries(cm-league-engine-checks PRIVATE cm_aot)
target_compile_options(cm-league-engine-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME league_engine_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_league_engine_audit.py")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
    set(CM_LEAGUE_ENGINE_INPUTS --world "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
    # Against the original, under the shipped English rules (CM_ENGLISH_RULES_ORIGINAL), so every English entry is compared with
    # its generated body.
    # Under the shipped English rules (CM_ENGLISH_RULES_ORIGINAL), so every English entry is compared with its generated body.
    cm_add_sharded_test(NAME league_engine_equivalence TARGET cm-league-engine-checks REACHED
        ARGS ${CM_LEAGUE_ENGINE_INPUTS} --mutate 4 --call-trace ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1")
    # The English rules the cases pin (`verify`: the promotion places the registry resolves, the expanded First Division season kept by
    # its stored bytes, the Conference's edition flags, the Premier League's named reserves and the several-places exchange), checked on the C++ alone: the edition's rules (cm0102) and the 2000/01 data's.
    string(JOIN "," CM_LEAGUE_ENGINE_ENGLISH_ENTRIES
        0x10524600,0x10524940,0x10524a50,0x105262f0,0x10526460,0x10526520,0x105267c0,0x10526af0,0x10526c00,0x10528c60,0x10528e50
        0x10528f20,0x105291c0,0x10529280,0x10529470,0x105295f0,0x105296d0,0x1052c9d0,0x1052cd00,0x1052ce10,0x1052e770,0x1052e910
        0x1052e9e0,0x1052ec80,0x1052ed40,0x1052ef30,0x1052f0b0,0x1052f190,0x1052f300,0x1052f650,0x1052f760,0x105310c0,0x10531260
        0x10531350,0x105315f0,0x105316b0,0x105318a0,0x10531a20,0x10531b00
        0x10529840,0x10529b80,0x10529c20,0x1052bbc0,0x1052bd60,0x1052be10,0x1052c190,0x1052c420,0x1052c770
    )
    set(CM_LEAGUE_ENGINE_ENGLISH --only "${CM_LEAGUE_ENGINE_ENGLISH_ENTRIES}")
    add_test(NAME league_engine_english_rules COMMAND cm-league-engine-checks ${CM_LEAGUE_ENGINE_INPUTS} --verify-rewrite ${CM_LEAGUE_ENGINE_ENGLISH})
    add_test(NAME league_engine_english_rules_389 COMMAND cm-league-engine-checks ${CM_LEAGUE_ENGINE_INPUTS} --verify-rewrite
        ${CM_LEAGUE_ENGINE_ENGLISH})
    set_tests_properties(league_engine_english_rules_389 PROPERTIES ENVIRONMENT "CM_COMPETITION_EDITION=cm0001_389")
    add_test(NAME league_engine_production COMMAND cm-league-engine-checks ${CM_LEAGUE_ENGINE_INPUTS} --production)
endif()
# The cup engine (tools/cup_engine_audit.py): the English cups ENG_CHARITY.CPP and ENG_FA_TROPHY.CPP (with the 00/01 Conference
# Cup, a second object of the Trophy's class) as profiles of one engine, on the competition engines' shared machinery, routed:
# the production test proves every listed entry runs as C++. The checker builds the Trophy
# (and, under the 00/01 edition, the Conference Cup) with the original constructor, as SETUP's England builder does.
file(GLOB CM_CUP_ENGINE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cup_engine*.cpp")
list(FILTER CM_CUP_ENGINE_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_CUP_ENGINE_SOURCES})
file(GLOB CM_CUP_ENGINE_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/cup_engine_checks*.cpp")
add_executable(cm-cup-engine-checks ${CM_CUP_ENGINE_CHECK_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/competition_engine_checks.cpp")
target_link_libraries(cm-cup-engine-checks PRIVATE cm_aot)
target_compile_options(cm-cup-engine-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME cup_engine_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_cup_engine_audit.py")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
    set(CM_CUP_ENGINE_INPUTS --world "${CM_BENCHMARK_DIR}/world/multi-week/initial.snapshot")
    add_test(NAME cup_engine_equivalence COMMAND cm-cup-engine-checks ${CM_CUP_ENGINE_INPUTS} --mutate 4 --call-trace)
    # The 00/01 rules (the Conference Cup, the Trophy's qualifiers) against the generated pages with today's hooks, and their
    # expectations on the C++ alone.
    add_test(NAME cup_engine_equivalence_389 COMMAND cm-cup-engine-checks ${CM_CUP_ENGINE_INPUTS} --mutate 4 --call-trace)
    add_test(NAME cup_engine_rules_389 COMMAND cm-cup-engine-checks ${CM_CUP_ENGINE_INPUTS} --verify-rewrite)
    set_tests_properties(cup_engine_equivalence_389 cup_engine_rules_389 PROPERTIES ENVIRONMENT "CM_COMPETITION_EDITION=cm0001_389")
    add_test(NAME cup_engine_production COMMAND cm-cup-engine-checks ${CM_CUP_ENGINE_INPUTS} --production)
endif()
# MATCH_OFFICIAL.CPP's referee object (tools/match_official_audit.py), routed; cm-match-readers-checks is the family the match readers
# (MATCH_OFFICIAL, MATCH_STATS and WEATHER) share, on the competition engines' harness. Its worlds are runtime snapshots written by
# `cm-world-replay CAPTURE --relax --snapshot-at 0xENTRY#N FILE` under world/match-states/ (setup.snapshot at 0x1021b020#1, play.snapshot at
# a 0x1021b860 call, offside.snapshot at 0x10222290#300, the offside call's real rows, foul.snapshot at 0x1021c260#300, the foul judgement's real
# call); the tests run where those files exist.
file(GLOB CM_MATCH_OFFICIAL_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/match_official*.cpp")
list(FILTER CM_MATCH_OFFICIAL_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_MATCH_OFFICIAL_SOURCES})
# MATCH_STATS.CPP's match record store (tools/match_stats_audit.py): all twelve routines, the record (the entry after a match, the store, the bucket,
# the record build, the incidents' comparator) and the store's lifecycle (constructor, destructor, slot query, record reader, fixture lookup, the index's
# load and save); the checker's states stats_after (0x1029e9e0#1) and stats_build (0x1029f920#1, #200) join the family's.
file(GLOB CM_MATCH_STATS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/match_stats*.cpp")
list(FILTER CM_MATCH_STATS_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_MATCH_STATS_SOURCES})
# WEATHER.CPP (tools/weather_audit.py), all sixteen routines: the set-up (constructor, destructor, the file load and its parsers), the match-day weather (the daily
# drift, the weather of a fixture with its zone value, the postponement decision and the pitch code), the texts and the postponement news; the checker's states
# weather_postpone (0x10433da0#1) and weather_drift (0x10433080#1) join the family's. The checker reads the installed game's weather file when CM_WEATHER_CFG names
# it (the tests set it to ${CM_BENCHMARK_DIR}/world/weather.cfg, a copy of the game's Data/weather.cfg kept under .local, never committed).
file(GLOB CM_WEATHER_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/weather*.cpp")
list(FILTER CM_WEATHER_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_WEATHER_SOURCES})
# COMP_STATS.CPP (tools/comp_stats_audit.py), a competition's statistics object: block 1 (the statistic values, the lookups, the
# comparators and the leaders) is routed; the heapsort's native stretch answers the two comparators (qsort4x.cpp NativeOrder).
file(GLOB CM_COMP_STATS_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/comp_stats*.cpp")
list(FILTER CM_COMP_STATS_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_COMP_STATS_SOURCES})
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME comp_stats_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_comp_stats_audit.py")
endif()
# FIX_MAN.CPP (tools/fix_man_audit.py), the fixture manager: a store of the season's fixtures by day and slot, one object per
# season kept in a chain and spilled to fixtures_<year>.tmp, the clubs' last fixture dates and the fixtures' clash checks.
file(GLOB CM_FIX_MAN_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/fix_man*.cpp")
list(FILTER CM_FIX_MAN_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_FIX_MAN_SOURCES})
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME fix_man_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_fix_man_audit.py")
endif()
file(GLOB CM_MATCH_READERS_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/match_readers_checks*.cpp")
add_executable(cm-match-readers-checks ${CM_MATCH_READERS_CHECK_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/competition_engine_checks.cpp")
target_link_libraries(cm-match-readers-checks PRIVATE cm_aot)
target_compile_options(cm-match-readers-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME match_official_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_official_audit.py")
    add_test(NAME match_stats_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_match_stats_audit.py")
    add_test(NAME weather_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_weather_audit.py")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_BENCHMARK_DIR}/world/match-states/setup.snapshot"
   AND EXISTS "${CM_BENCHMARK_DIR}/world/match-states/play.snapshot")
    # Which of r3-r10 each call in MATCH_OFFICIAL.CPP's routines (0x1021b010..0x10223894), MATCH_STATS.CPP's (0x1029e610..0x102a1064) and WEATHER.CPP's (0x10432540..0x10435878) reads: the call trace compares them.
    set(CM_MATCH_READERS_MASKS "${CMAKE_CURRENT_BINARY_DIR}/match_readers_masks.txt")
    add_custom_command(OUTPUT "${CM_MATCH_READERS_MASKS}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/call_arguments.py" 0x1021b010 0x10223894 --also 0x1029e610 0x102a1064 --also 0x10432540 0x10435878 --export "${CM_ORACLE_DIR}" > "${CM_MATCH_READERS_MASKS}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/call_arguments.py" VERBATIM)
    add_custom_target(cm-match-readers-masks DEPENDS "${CM_MATCH_READERS_MASKS}")
    add_dependencies(cm-match-readers-checks cm-match-readers-masks)
    set(CM_MATCH_READERS_STATES setup play)
    if(EXISTS "${CM_BENCHMARK_DIR}/world/match-states/offside.snapshot")
        list(APPEND CM_MATCH_READERS_STATES offside)
    endif()
    if(EXISTS "${CM_BENCHMARK_DIR}/world/match-states/foul.snapshot")
        list(APPEND CM_MATCH_READERS_STATES foul)
    endif()
    foreach(state disc_bec0 disc_1e00 disc_3100 stats_after stats_build weather_postpone weather_drift)
        if(EXISTS "${CM_BENCHMARK_DIR}/world/match-states/${state}.snapshot")
            list(APPEND CM_MATCH_READERS_STATES ${state})
        endif()
    endforeach()
    foreach(state ${CM_MATCH_READERS_STATES})
        set(CM_MATCH_READERS_WORLD --world "${CM_BENCHMARK_DIR}/world/match-states/${state}.snapshot")
        add_test(NAME match_readers_equivalence_${state}
                 COMMAND cm-match-readers-checks ${CM_MATCH_READERS_WORLD} --mutate 8 --mutated-calls 4 --call-trace --argument-masks "${CM_MATCH_READERS_MASKS}")
        add_test(NAME match_readers_production_${state} COMMAND cm-match-readers-checks ${CM_MATCH_READERS_WORLD} --production)
        # The negative control (exit 0 when the deliberately wrong rewrite is caught).
        add_test(NAME match_readers_control_${state} COMMAND cm-match-readers-checks ${CM_MATCH_READERS_WORLD} --corrupt)
        set_tests_properties(match_readers_equivalence_${state} match_readers_production_${state} match_readers_control_${state}
                             PROPERTIES ENVIRONMENT "CM_WEATHER_CFG=${CM_BENCHMARK_DIR}/world/weather.cfg")
    endforeach()
    # The trace control: the destructor's call of delete, with its argument spoiled, must be a finding (the wrong order and count kinds
    # need two traced sites in one call, which these entries do not have: the control's own exit code is not asked).
    add_test(NAME match_readers_trace_control_setup COMMAND cm-match-readers-checks --world "${CM_BENCHMARK_DIR}/world/match-states/setup.snapshot"
             --corrupt-trace --argument-masks "${CM_MATCH_READERS_MASKS}")
    set_tests_properties(match_readers_trace_control_setup PROPERTIES PASS_REGULAR_EXPRESSION "call 0x1021b840 -> 0x107735a0 r3")
endif()
# Coverage of MATCH_OFFICIAL.CPP's C++ in its checker: configure with -DCM_MATCH_READERS_COVERAGE=ON, run cm-match-readers-checks on the
# snapshots (the profiles land in match-readers-coverage/), read them with llvm-profdata merge and llvm-cov show; then configure it OFF.
option(CM_MATCH_READERS_COVERAGE "Instrument the match readers' checker only" OFF)
if(CM_MATCH_READERS_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/match-readers-coverage")
    set(CM_MATCH_READERS_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/match-readers-coverage/check-%m.profraw")
    add_library(cm_match_readers_coverage OBJECT ${CM_MATCH_OFFICIAL_SOURCES} ${CM_MATCH_STATS_SOURCES} ${CM_WEATHER_SOURCES})
    target_link_libraries(cm_match_readers_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_match_readers_coverage PRIVATE "-fprofile-instr-generate=${CM_MATCH_READERS_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_match_readers_coverage PRIVATE CM_MATCH_READERS_COVERAGE=1)
    target_sources(cm-match-readers-checks PRIVATE $<TARGET_OBJECTS:cm_match_readers_coverage>)
    target_compile_definitions(cm-match-readers-checks PRIVATE CM_MATCH_READERS_COVERAGE=1)
    target_link_options(cm-match-readers-checks PRIVATE "-fprofile-instr-generate=${CM_MATCH_READERS_PROFILE}" -fsanitize=undefined)
endif()
option(CM_LEAGUE_ENGINE_COVERAGE "Instrument the league engine checker only" OFF)
if(CM_LEAGUE_ENGINE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/league-engine-coverage")
    set(CM_LEAGUE_ENGINE_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/league-engine-coverage/check-%m.profraw")
    add_library(cm_league_engine_coverage OBJECT ${CM_LEAGUE_ENGINE_SOURCES})
    target_link_libraries(cm_league_engine_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_league_engine_coverage PRIVATE "-fprofile-instr-generate=${CM_LEAGUE_ENGINE_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_league_engine_coverage PRIVATE CM_LEAGUE_ENGINE_COVERAGE=1)
    target_sources(cm-league-engine-checks PRIVATE $<TARGET_OBJECTS:cm_league_engine_coverage>)
    target_compile_definitions(cm-league-engine-checks PRIVATE CM_LEAGUE_ENGINE_COVERAGE=1)
    target_link_options(cm-league-engine-checks PRIVATE "-fprofile-instr-generate=${CM_LEAGUE_ENGINE_PROFILE}" -fsanitize=undefined)
endif()

# Both captures supply loaded outline fonts, cached glyphs and a display.
# Re-evaluate the preference on every configure and expose the actual path
# to the equivalence inventory, including when neither capture exists.
set(CM_TEXT_CHECK_SNAPSHOT "${CM_BENCHMARK_DIR}/ui/save-info/initial.snapshot" CACHE INTERNAL "State for font and graphics checks")
if(NOT EXISTS "${CM_TEXT_CHECK_SNAPSHOT}" AND EXISTS "${CM_BENCHMARK_DIR}/ui/start-screen/initial.snapshot")
    set(CM_TEXT_CHECK_SNAPSHOT "${CM_BENCHMARK_DIR}/ui/start-screen/initial.snapshot" CACHE INTERNAL "State for font and graphics checks")
endif()

# The font engine (tools/font_engine_audit.py). Compare all 263 entries and
# render the fonts held by the selected UI snapshot through the scaler.
file(GLOB CM_FONT_ENGINE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/font_engine*.cpp")
list(FILTER CM_FONT_ENGINE_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_FONT_ENGINE_SOURCES})
file(GLOB CM_FONT_ENGINE_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/font_engine_checks*.cpp")
add_executable(cm-font-engine-checks ${CM_FONT_ENGINE_CHECK_SOURCES})
target_include_directories(cm-font-engine-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_link_libraries(cm-font-engine-checks PRIVATE cm_aot)
target_compile_options(cm-font-engine-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME font_engine_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_font_engine_audit.py")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_TEXT_CHECK_SNAPSHOT}")
    set(CM_FONT_ENGINE_INPUTS --world "${CM_TEXT_CHECK_SNAPSHOT}")
    add_test(NAME font_engine_equivalence COMMAND cm-font-engine-checks ${CM_FONT_ENGINE_INPUTS} --mutate 4 --call-trace --require-all)
    add_test(NAME font_engine_production COMMAND cm-font-engine-checks ${CM_FONT_ENGINE_INPUTS} --production --require-all)
    # The equivalence gate of the module: the engine over every font file the snapshot holds, original against production routing (about a minute;
    # CM_FONT_ENGINE_EXHAUSTIVE=1 widens it to every style and size, minutes a file: .local/rewrites/font_engine/brief.md).
    add_test(NAME font_engine_end_to_end COMMAND cm-font-engine-checks ${CM_FONT_ENGINE_INPUTS} --end-to-end)
    # The same with the hinter on (the game never asks for it): renders every second mapped glyph through the grid-fitting commands, about a minute; exhaustive behind CM_FONT_ENGINE_EXHAUSTIVE=1.
    add_test(NAME font_engine_end_to_end_hinted COMMAND cm-font-engine-checks ${CM_FONT_ENGINE_INPUTS} --end-to-end-hinted)
    set_tests_properties(font_engine_equivalence font_engine_production font_engine_end_to_end font_engine_end_to_end_hinted PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1")
    add_test(NAME font_engine_errors COMMAND cm-font-engine-checks ${CM_FONT_ENGINE_INPUTS} --end-to-end)
    set_tests_properties(font_engine_errors PROPERTIES ENVIRONMENT
        "CM_ENGLISH_RULES_ORIGINAL=1;CM_FONT_ENGINE_E2E_FAULTS=oom:1-2,header:2-3,trailer:2-3,trailer2:2-3,slot:2-3,count:2-3,full:1-2")
    add_test(NAME font_engine_return_control COMMAND cm-font-engine-checks ${CM_FONT_ENGINE_INPUTS} --end-to-end-hinted --corrupt)
    set_tests_properties(font_engine_return_control PROPERTIES ENVIRONMENT
        "CM_ENGLISH_RULES_ORIGINAL=1;CM_FONT_ENGINE_E2E_FLAGS=0;CM_FONT_ENGINE_E2E_SIZES=9;CM_FONT_ENGINE_E2E_VARIANTS=0:02:5;CM_FONT_ENGINE_E2E_LIMIT=2")
    add_test(NAME font_engine_filtered_analysis COMMAND cm-font-engine-checks ${CM_FONT_ENGINE_INPUTS} --only 0x1075af60 --corrupt)
    set_tests_properties(font_engine_filtered_analysis PROPERTIES ENVIRONMENT
        "CM_ENGLISH_RULES_ORIGINAL=1;CM_FONT_ENGINE_BLOCK=ghints")
endif()
option(CM_FONT_ENGINE_COVERAGE "Instrument the font engine checker only" OFF)
if(CM_FONT_ENGINE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/font-engine-coverage")
    set(CM_FONT_ENGINE_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/font-engine-coverage/check-%m.profraw")
    add_library(cm_font_engine_coverage OBJECT ${CM_FONT_ENGINE_SOURCES})
    target_link_libraries(cm_font_engine_coverage PRIVATE cm_aot)
    target_compile_options(cm_font_engine_coverage PRIVATE "-fprofile-instr-generate=${CM_FONT_ENGINE_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_font_engine_coverage PRIVATE CM_FONT_ENGINE_COVERAGE=1)
    target_sources(cm-font-engine-checks PRIVATE $<TARGET_OBJECTS:cm_font_engine_coverage>)
    target_compile_definitions(cm-font-engine-checks PRIVATE CM_FONT_ENGINE_COVERAGE=1)
    target_link_options(cm-font-engine-checks PRIVATE "-fprofile-instr-generate=${CM_FONT_ENGINE_PROFILE}" -fsanitize=undefined)
endif()

# FONT.CPP (tools/font_cpp_audit.py) draws text and manages glyph caches over the font engine.
file(GLOB CM_FONT_CPP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/font_cpp*.cpp")
list(FILTER CM_FONT_CPP_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_FONT_CPP_SOURCES})
file(GLOB CM_FONT_CPP_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/font_cpp_checks*.cpp")
add_executable(cm-font-cpp-checks ${CM_FONT_CPP_CHECK_SOURCES})
target_link_libraries(cm-font-cpp-checks PRIVATE cm_aot)
target_compile_options(cm-font-cpp-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_executable(cm-glyph-list-checks "../Tests/compat/glyph_list.cpp")
target_include_directories(cm-glyph-list-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_link_libraries(cm-glyph-list-checks PRIVATE cm_aot)
target_compile_options(cm-glyph-list-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME font_cpp_glyph_list COMMAND cm-glyph-list-checks)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME font_cpp_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_font_cpp_audit.py")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_TEXT_CHECK_SNAPSHOT}")
    set(CM_FONT_CPP_INPUTS --world "${CM_TEXT_CHECK_SNAPSHOT}")
    add_test(NAME font_cpp_equivalence COMMAND cm-font-cpp-checks ${CM_FONT_CPP_INPUTS} --mutate 4 --call-trace --require-all)
    add_test(NAME font_cpp_production COMMAND cm-font-cpp-checks ${CM_FONT_CPP_INPUTS} --production --require-all)
    add_test(NAME font_cpp_filtered_drawer COMMAND cm-font-cpp-checks ${CM_FONT_CPP_INPUTS} --only 0x1074f800 --corrupt)
    set_tests_properties(font_cpp_filtered_drawer PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1;CM_FONT_CPP_LABEL=drawer: outline hello")
    set_tests_properties(font_cpp_equivalence font_cpp_production PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1")
endif()
option(CM_FONT_CPP_COVERAGE "Instrument the FONT.CPP checker only" OFF)
if(CM_FONT_CPP_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/font-cpp-coverage")
    set(CM_FONT_CPP_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/font-cpp-coverage/check-%m.profraw")
    add_library(cm_font_cpp_coverage OBJECT ${CM_FONT_CPP_SOURCES})
    target_link_libraries(cm_font_cpp_coverage PRIVATE cm_aot)
    target_compile_options(cm_font_cpp_coverage PRIVATE "-fprofile-instr-generate=${CM_FONT_CPP_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_font_cpp_coverage PRIVATE CM_FONT_CPP_COVERAGE=1)
    target_sources(cm-font-cpp-checks PRIVATE $<TARGET_OBJECTS:cm_font_cpp_coverage>)
    target_compile_definitions(cm-font-cpp-checks PRIVATE CM_FONT_CPP_COVERAGE=1)
    target_link_options(cm-font-cpp-checks PRIVATE "-fprofile-instr-generate=${CM_FONT_CPP_PROFILE}" -fsanitize=undefined)
endif()

# graph_carbon.cpp (tools/graph_carbon_audit.py): the game's drawing layer over the Mac (surfaces, rectangles, text entry points, the
# assertion box), rewritten as handwritten C++ (all 54 owned entries routed). graph_carbon_argument_masks.txt lists, for each routine the module
# calls, the argument registers it reads (tools/call_arguments.py 0x10768810 0x1076eaa0, merged with the blocks' own lists: 0xff for the module's
# own routines), so the call trace compares those arguments at every call.
file(GLOB CM_GRAPH_CARBON_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/graph_carbon*.cpp")
list(FILTER CM_GRAPH_CARBON_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_GRAPH_CARBON_SOURCES})
file(GLOB CM_GRAPH_CARBON_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/graph_carbon_checks*.cpp")
add_executable(cm-graph-carbon-checks ${CM_GRAPH_CARBON_CHECK_SOURCES})
target_link_libraries(cm-graph-carbon-checks PRIVATE cm_aot)
target_include_directories(cm-graph-carbon-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_compile_options(cm-graph-carbon-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME graph_carbon_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_graph_carbon_audit.py")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_TEXT_CHECK_SNAPSHOT}")
    set(CM_GRAPH_CARBON_INPUTS --world "${CM_TEXT_CHECK_SNAPSHOT}")
    add_test(NAME graph_carbon_equivalence COMMAND cm-graph-carbon-checks ${CM_GRAPH_CARBON_INPUTS} --mutate 4 --call-trace
             --argument-masks "${CMAKE_CURRENT_SOURCE_DIR}/graph_carbon_argument_masks.txt" --require-all)
    add_test(NAME graph_carbon_production COMMAND cm-graph-carbon-checks ${CM_GRAPH_CARBON_INPUTS} --production --require-all)
    add_test(NAME graph_carbon_filtered_text COMMAND cm-graph-carbon-checks ${CM_GRAPH_CARBON_INPUTS} --only 0x1076ca50 --corrupt)
    set_tests_properties(graph_carbon_filtered_text PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1;CM_GRAPH_CARBON_LABEL=text: draw outline outline arm 0")
    set_tests_properties(graph_carbon_equivalence graph_carbon_production PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1")
    # The same comparison on a wider canvas: the host's adaptive layout hook (tools/adaptive_gui_audit.py) answers at the message panel, the ellipse and the
    # assertion box, and the checker's boundary log compares each question and answer (CM_GUI_CANVAS stands in for the platform's canvas).
    add_test(NAME graph_carbon_adaptive COMMAND cm-graph-carbon-checks ${CM_GRAPH_CARBON_INPUTS} --mutate 2 --call-trace
             --argument-masks "${CMAKE_CURRENT_SOURCE_DIR}/graph_carbon_argument_masks.txt" --require-all)
    set_tests_properties(graph_carbon_adaptive PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1;CM_GUI_CANVAS=1280x800")
endif()
option(CM_GRAPH_CARBON_COVERAGE "Instrument the graph_carbon.cpp checker only" OFF)
if(CM_GRAPH_CARBON_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/graph-carbon-coverage")
    set(CM_GRAPH_CARBON_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/graph-carbon-coverage/check-%m.profraw")
    add_library(cm_graph_carbon_coverage OBJECT ${CM_GRAPH_CARBON_SOURCES})
    target_link_libraries(cm_graph_carbon_coverage PRIVATE cm_aot)
    target_compile_options(cm_graph_carbon_coverage PRIVATE "-fprofile-instr-generate=${CM_GRAPH_CARBON_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_graph_carbon_coverage PRIVATE CM_GRAPH_CARBON_COVERAGE=1)
    target_sources(cm-graph-carbon-checks PRIVATE $<TARGET_OBJECTS:cm_graph_carbon_coverage>)
    target_compile_definitions(cm-graph-carbon-checks PRIVATE CM_GRAPH_CARBON_COVERAGE=1)
    target_link_options(cm-graph-carbon-checks PRIVATE "-fprofile-instr-generate=${CM_GRAPH_CARBON_PROFILE}" -fsanitize=undefined)
endif()

# The assertion helpers (tools/assertion_audit.py): the file-name splitter 0x10739890 and the C assertion reporter 0x107755c0, rewritten as
# handwritten C++ (both routed). assertion_argument_masks.txt lists the argument registers each callee reads (tools/call_arguments.py), so the
# call trace compares them at every call.
file(GLOB CM_ASSERTION_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assertion*.cpp")
list(FILTER CM_ASSERTION_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_ASSERTION_SOURCES})
file(GLOB CM_ASSERTION_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/assertion_checks*.cpp")
add_executable(cm-assertion-checks ${CM_ASSERTION_CHECK_SOURCES})
target_link_libraries(cm-assertion-checks PRIVATE cm_aot)
target_compile_options(cm-assertion-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME assertion_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_assertion_audit.py")
endif()
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_TEXT_CHECK_SNAPSHOT}")
    set(CM_ASSERTION_INPUTS --world "${CM_TEXT_CHECK_SNAPSHOT}")
    add_test(NAME assertion_equivalence COMMAND cm-assertion-checks ${CM_ASSERTION_INPUTS} --mutate 4 --call-trace
             --argument-masks "${CMAKE_CURRENT_SOURCE_DIR}/assertion_argument_masks.txt" --require-all)
    add_test(NAME assertion_production COMMAND cm-assertion-checks ${CM_ASSERTION_INPUTS} --production --require-all)
    set_tests_properties(assertion_equivalence assertion_production PROPERTIES ENVIRONMENT "CM_ENGLISH_RULES_ORIGINAL=1")
endif()
option(CM_ASSERTION_COVERAGE "Instrument the assertion module checker only" OFF)
if(CM_ASSERTION_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/assertion-coverage")
    set(CM_ASSERTION_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/assertion-coverage/check-%m.profraw")
    add_library(cm_assertion_coverage OBJECT ${CM_ASSERTION_SOURCES})
    target_link_libraries(cm_assertion_coverage PRIVATE cm_aot)
    target_compile_options(cm_assertion_coverage PRIVATE "-fprofile-instr-generate=${CM_ASSERTION_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_assertion_coverage PRIVATE CM_ASSERTION_COVERAGE=1)
    target_sources(cm-assertion-checks PRIVATE $<TARGET_OBJECTS:cm_assertion_coverage>)
    target_compile_definitions(cm-assertion-checks PRIVATE CM_ASSERTION_COVERAGE=1)
    target_link_options(cm-assertion-checks PRIVATE "-fprofile-instr-generate=${CM_ASSERTION_PROFILE}" -fsanitize=undefined)
endif()

# DISPLAY.CPP (tools/display_audit.py): the display table, its controls, input, drawing and network form.
file(GLOB CM_DISPLAY_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/display_*.cpp")
list(FILTER CM_DISPLAY_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_DISPLAY_SOURCES})
file(GLOB CM_DISPLAY_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/display_checks*.cpp")
add_executable(cm-display-checks ${CM_DISPLAY_CHECK_SOURCES})
target_link_libraries(cm-display-checks PRIVATE cm_aot)
target_include_directories(cm-display-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../Tests")
target_compile_options(cm-display-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME display_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_display_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_DISPLAY_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME display_equivalence COMMAND cm-display-checks ${CM_DISPLAY_INPUTS} --mutate 4 --call-trace --require-all)
        add_test(NAME display_production COMMAND cm-display-checks ${CM_DISPLAY_INPUTS} --production --require-all)
    endif()
endif()
# A captured import has no game TOC in r2. These direct calls need both
# a valid transition into game code and memory clear of captured data.
if(EXISTS "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
    set(call_snapshot "${CM_BENCHMARK_DIR}/world/ref-week/initial.snapshot")
    add_test(NAME comp_util_round_news_world COMMAND cm-comp-util-checks
        --world "${call_snapshot}" --only 0x10469710 --call-trace)
    add_test(NAME comp_util_round_news_corruption COMMAND cm-comp-util-checks
        --world "${call_snapshot}" --only 0x10469710 --corrupt)
    set_tests_properties(comp_util_round_news_world comp_util_round_news_corruption PROPERTIES
        ENVIRONMENT "CM_COMP_UTIL_BLOCK=round_text;CM_COMP_UTIL_LABEL=competition news row 0 kind 2 club 0")

    add_test(NAME display_control_world COMMAND cm-display-checks
        --world "${call_snapshot}" --only 0x10719740 --call-trace)
    add_test(NAME display_control_corruption COMMAND cm-display-checks
        --world "${call_snapshot}" --only 0x10719740 --corrupt)
    set_tests_properties(display_control_world display_control_corruption PROPERTIES
        ENVIRONMENT "CM_DISPLAY_BLOCK=table")
    set_tests_properties(comp_util_round_news_world display_control_world PROPERTIES
        FAIL_REGULAR_EXPRESSION "case_returned=0 ;case_faults=[1-9];entries_compared=0;call_trace_pairs=0 ;truncated_traces=[1-9]")
endif()
option(CM_DISPLAY_COVERAGE "Instrument DISPLAY.CPP checker only" OFF)
if(CM_DISPLAY_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/display-coverage")
    set(CM_DISPLAY_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/display-coverage/check-%p.profraw")
    add_library(cm_display_coverage OBJECT ${CM_DISPLAY_SOURCES})
    target_link_libraries(cm_display_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_display_coverage PRIVATE "-fprofile-instr-generate=${CM_DISPLAY_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_display_coverage PRIVATE CM_DISPLAY_COVERAGE=1)
    target_sources(cm-display-checks PRIVATE $<TARGET_OBJECTS:cm_display_coverage>)
    target_compile_definitions(cm-display-checks PRIVATE CM_DISPLAY_COVERAGE=1)
    target_link_options(cm-display-checks PRIVATE "-fprofile-instr-generate=${CM_DISPLAY_PROFILE}" -fsanitize=undefined)
endif()

# INJURY.CPP (tools/injury_unit_audit.py): injuries and illnesses: records, daily course, news and file form.
file(GLOB CM_INJURY_UNIT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/injury_unit*.cpp")
list(FILTER CM_INJURY_UNIT_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_INJURY_UNIT_SOURCES})
file(GLOB CM_INJURY_UNIT_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/injury_unit_checks*.cpp")
add_executable(cm-injury-unit-checks ${CM_INJURY_UNIT_CHECK_SOURCES})
target_link_libraries(cm-injury-unit-checks PRIVATE cm_aot)
target_compile_options(cm-injury-unit-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME injury_unit_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_injury_unit_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_INJURY_UNIT_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        if(EXISTS "${CM_BENCHMARK_DIR}/match/2262/initial.snapshot" AND EXISTS "${CM_BENCHMARK_DIR}/match/2262/match.txt")
            add_test(NAME injury_unit_equivalence COMMAND cm-injury-unit-checks ${CM_INJURY_UNIT_INPUTS} --match "${CM_BENCHMARK_DIR}/match/2262" --mutate 4 --call-trace --require-all)
        endif()
        add_test(NAME injury_unit_production COMMAND cm-injury-unit-checks ${CM_INJURY_UNIT_INPUTS} --production --require-all)
    endif()
endif()
option(CM_INJURY_UNIT_COVERAGE "Instrument INJURY.CPP checker only" OFF)
if(CM_INJURY_UNIT_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/injury-unit-coverage")
    set(CM_INJURY_UNIT_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/injury-unit-coverage/check-%p.profraw")
    add_library(cm_injury_unit_coverage OBJECT ${CM_INJURY_UNIT_SOURCES})
    target_link_libraries(cm_injury_unit_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_injury_unit_coverage PRIVATE "-fprofile-instr-generate=${CM_INJURY_UNIT_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_injury_unit_coverage PRIVATE CM_INJURY_UNIT_COVERAGE=1)
    target_sources(cm-injury-unit-checks PRIVATE $<TARGET_OBJECTS:cm_injury_unit_coverage>)
    target_compile_definitions(cm-injury-unit-checks PRIVATE CM_INJURY_UNIT_COVERAGE=1)
    target_link_options(cm-injury-unit-checks PRIVATE "-fprofile-instr-generate=${CM_INJURY_UNIT_PROFILE}" -fsanitize=undefined)
endif()

# TRANSFER_OFFER.CPP (tools/transfer_offer_unit_audit.py): the transfer offer record, its terms and its value.
file(GLOB CM_TRANSFER_OFFER_UNIT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/transfer_offer_unit*.cpp")
list(FILTER CM_TRANSFER_OFFER_UNIT_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_TRANSFER_OFFER_UNIT_SOURCES})
file(GLOB CM_TRANSFER_OFFER_UNIT_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/transfer_offer_unit_checks*.cpp")
add_executable(cm-transfer-offer-unit-checks ${CM_TRANSFER_OFFER_UNIT_CHECK_SOURCES})
target_link_libraries(cm-transfer-offer-unit-checks PRIVATE cm_aot)
target_compile_options(cm-transfer-offer-unit-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME transfer_offer_unit_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_transfer_offer_unit_audit.py")
    set(CM_TRANSFER_OFFER_UNIT_INPUTS "")
    foreach(capture season-day multi-week)
        if(EXISTS "${CM_BENCHMARK_DIR}/world/${capture}/initial.snapshot")
            set(CM_TRANSFER_OFFER_UNIT_INPUTS --world "${CM_BENCHMARK_DIR}/world/${capture}/initial.snapshot")
            break()
        endif()
    endforeach()
    if(CM_TRANSFER_OFFER_UNIT_INPUTS)
        add_test(NAME transfer_offer_unit_equivalence COMMAND cm-transfer-offer-unit-checks ${CM_TRANSFER_OFFER_UNIT_INPUTS} --mutate 4 --call-trace --require-all)
        add_test(NAME transfer_offer_unit_production COMMAND cm-transfer-offer-unit-checks ${CM_TRANSFER_OFFER_UNIT_INPUTS} --production --require-all)
    endif()
endif()
option(CM_TRANSFER_OFFER_UNIT_COVERAGE "Instrument TRANSFER_OFFER.CPP checker only" OFF)
if(CM_TRANSFER_OFFER_UNIT_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/transfer-offer-unit-coverage")
    set(CM_TRANSFER_OFFER_UNIT_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/transfer-offer-unit-coverage/check-%p.profraw")
    add_library(cm_transfer_offer_unit_coverage OBJECT ${CM_TRANSFER_OFFER_UNIT_SOURCES})
    target_link_libraries(cm_transfer_offer_unit_coverage PRIVATE cm_aot)
    # Undefined behaviour the guest's wrapping arithmetic must never turn into: reported, not fatal.
    target_compile_options(cm_transfer_offer_unit_coverage PRIVATE "-fprofile-instr-generate=${CM_TRANSFER_OFFER_UNIT_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_transfer_offer_unit_coverage PRIVATE CM_TRANSFER_OFFER_UNIT_COVERAGE=1)
    target_sources(cm-transfer-offer-unit-checks PRIVATE $<TARGET_OBJECTS:cm_transfer_offer_unit_coverage>)
    target_compile_definitions(cm-transfer-offer-unit-checks PRIVATE CM_TRANSFER_OFFER_UNIT_COVERAGE=1)
    target_link_options(cm-transfer-offer-unit-checks PRIVATE "-fprofile-instr-generate=${CM_TRANSFER_OFFER_UNIT_PROFILE}" -fsanitize=undefined)
endif()

# TRANSFER_MANAGER.CPP routines written native-first (tools/transfer_manager_audit.py); the earlier
# blocks of the module are CM_TRANSFER_MANAGER_SOURCES above.
file(GLOB CM_TRANSFER_MANAGER_NATIVE_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/transfer_manager_native*.cpp")
list(FILTER CM_TRANSFER_MANAGER_NATIVE_SOURCES EXCLUDE REGEX "_checks(_[a-z0-9_]+)?\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_TRANSFER_MANAGER_NATIVE_SOURCES})
file(GLOB CM_TRANSFER_MANAGER_NATIVE_CHECK_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/transfer_manager_native_checks*.cpp")
add_executable(cm-transfer-manager-native-checks ${CM_TRANSFER_MANAGER_NATIVE_CHECK_SOURCES})
target_link_libraries(cm-transfer-manager-native-checks PRIVATE cm_aot)
target_compile_options(cm-transfer-manager-native-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json" AND EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    set(CM_TRANSFER_MANAGER_NATIVE_INPUTS --world "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    # The argument masks (tools/call_arguments.py over the module) are derived from the export, so they stay in .local.
    set(CM_TRANSFER_MANAGER_NATIVE_MASKS "${CMAKE_SOURCE_DIR}/../.local/rewrites/transfer_manager/native/masks.txt")
    if(EXISTS "${CM_TRANSFER_MANAGER_NATIVE_MASKS}")
        list(APPEND CM_TRANSFER_MANAGER_NATIVE_INPUTS --argument-masks "${CM_TRANSFER_MANAGER_NATIVE_MASKS}")
    endif()
    add_test(NAME transfer_manager_native_equivalence COMMAND cm-transfer-manager-native-checks ${CM_TRANSFER_MANAGER_NATIVE_INPUTS} --no-live --mutate 4 --null-page --call-trace)
    add_test(NAME transfer_manager_native_production COMMAND cm-transfer-manager-native-checks ${CM_TRANSFER_MANAGER_NATIVE_INPUTS} --production --require-all)
endif()
option(CM_TRANSFER_MANAGER_NATIVE_COVERAGE "Instrument the native TRANSFER_MANAGER.CPP checker only" OFF)
if(CM_TRANSFER_MANAGER_NATIVE_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/transfer-manager-native-coverage")
    set(CM_TRANSFER_MANAGER_NATIVE_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/transfer-manager-native-coverage/check-%4m.profraw")
    add_library(cm_transfer_manager_native_coverage OBJECT ${CM_TRANSFER_MANAGER_NATIVE_SOURCES})
    target_link_libraries(cm_transfer_manager_native_coverage PRIVATE cm_aot)
    target_compile_options(cm_transfer_manager_native_coverage PRIVATE "-fprofile-instr-generate=${CM_TRANSFER_MANAGER_NATIVE_PROFILE}" -fcoverage-mapping -ffp-contract=off
        -fsanitize=signed-integer-overflow,shift,integer-divide-by-zero,float-cast-overflow)
    target_compile_definitions(cm_transfer_manager_native_coverage PRIVATE CM_TRANSFER_MANAGER_NATIVE_COVERAGE=1)
    target_sources(cm-transfer-manager-native-checks PRIVATE $<TARGET_OBJECTS:cm_transfer_manager_native_coverage>)
    target_compile_definitions(cm-transfer-manager-native-checks PRIVATE CM_TRANSFER_MANAGER_NATIVE_COVERAGE=1)
    target_link_options(cm-transfer-manager-native-checks PRIVATE "-fprofile-instr-generate=${CM_TRANSFER_MANAGER_NATIVE_PROFILE}" -fsanitize=undefined)
endif()

# GAME_CONFIG.CPP (tools/game_config_audit.py): the preferences record and its file in C++.
file(GLOB CM_GAME_CONFIG_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/game_config*.cpp")
list(FILTER CM_GAME_CONFIG_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_GAME_CONFIG_SOURCES})
add_executable(cm-game-config-checks game_config_checks.cpp)
target_link_libraries(cm-game-config-checks PRIVATE cm_aot)
target_compile_options(cm-game-config-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_GAME_CONFIG_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/game_config_reference.cpp")
    add_custom_command(OUTPUT "${CM_GAME_CONFIG_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_game_config_reference.py"
            "${CM_ORACLE_DIR}" "${CM_GAME_CONFIG_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_game_config_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/game_config_audit.py"
            "${CMAKE_SOURCE_DIR}/game_config_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-game-config-checks PRIVATE "${CM_GAME_CONFIG_REFERENCE}")
    add_test(NAME game_config_equivalence COMMAND cm-game-config-checks "${CM_ORACLE_DIR}")
    add_test(NAME game_config_original_override COMMAND "${CMAKE_COMMAND}" -E env CM_GAME_CONFIG_ORIGINAL=1
        $<TARGET_FILE:cm-game-config-checks> "${CM_ORACLE_DIR}" --original-routing)
    add_test(NAME game_config_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_game_config_audit.py")
endif()
# The rb_*.cpp rulebooks (tools/ruling_bodies_audit.py), one family.
file(GLOB CM_RULING_BODIES_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ruling_bodies*.cpp")
list(FILTER CM_RULING_BODIES_SOURCES EXCLUDE REGEX "_checks\\.cpp$")
target_sources(cm_aot PRIVATE ${CM_RULING_BODIES_SOURCES})
add_executable(cm-ruling-bodies-checks ruling_bodies_checks.cpp)
target_link_libraries(cm-ruling-bodies-checks PRIVATE cm_aot)
target_compile_options(cm-ruling-bodies-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_RULING_BODIES_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/ruling_bodies_reference.cpp")
    add_custom_command(OUTPUT "${CM_RULING_BODIES_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_ruling_bodies_reference.py"
            "${CM_ORACLE_DIR}" "${CM_RULING_BODIES_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_ruling_bodies_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/ruling_bodies_audit.py"
            "${CMAKE_SOURCE_DIR}/ruling_bodies_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-ruling-bodies-checks PRIVATE "${CM_RULING_BODIES_REFERENCE}")
    add_test(NAME ruling_bodies_equivalence COMMAND cm-ruling-bodies-checks "${CM_ORACLE_DIR}")
    add_test(NAME ruling_bodies_original_override COMMAND "${CMAKE_COMMAND}" -E env CM_RULING_BODIES_ORIGINAL=1
        $<TARGET_FILE:cm-ruling-bodies-checks> "${CM_ORACLE_DIR}" --original-routing)
    add_test(NAME ruling_bodies_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_ruling_bodies_audit.py")
endif()
option(CM_GAME_CONFIG_COVERAGE "Instrument the GAME_CONFIG.CPP checker only" OFF)
if(CM_GAME_CONFIG_COVERAGE)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/game-config-coverage")
    set(CM_GAME_CONFIG_PROFILE "${CMAKE_CURRENT_BINARY_DIR}/game-config-coverage/check-%p.profraw")
    add_library(cm_game_config_coverage OBJECT ${CM_GAME_CONFIG_SOURCES})
    target_link_libraries(cm_game_config_coverage PRIVATE cm_aot)
    target_compile_options(cm_game_config_coverage PRIVATE "-fprofile-instr-generate=${CM_GAME_CONFIG_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_compile_definitions(cm_game_config_coverage PRIVATE CM_GAME_CONFIG_COVERAGE=1)
    target_sources(cm-game-config-checks PRIVATE $<TARGET_OBJECTS:cm_game_config_coverage>)
    target_compile_definitions(cm-game-config-checks PRIVATE CM_GAME_CONFIG_COVERAGE=1
        CM_GAME_CONFIG_PROFILE_DIR="${CMAKE_CURRENT_BINARY_DIR}/game-config-coverage")
    target_link_options(cm-game-config-checks PRIVATE "-fprofile-instr-generate=${CM_GAME_CONFIG_PROFILE}")
endif()

# DATE.CPP (tools/date_audit.py): the game's dates in C++.
target_sources(cm_aot PRIVATE date.cpp date_text.cpp date_adapter.cpp)
add_executable(cm-date-checks date_checks.cpp)
target_link_libraries(cm-date-checks PRIVATE cm_aot)
target_compile_options(cm-date-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_DATE_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/date_reference.cpp")
    add_custom_command(OUTPUT "${CM_DATE_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_date_reference.py"
            "${CM_ORACLE_DIR}" "${CM_DATE_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_date_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/date_audit.py"
            "${CMAKE_SOURCE_DIR}/date_routines.inc"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    target_sources(cm-date-checks PRIVATE "${CM_DATE_REFERENCE}")
    add_test(NAME date_audit COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_date_audit.py")
    if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        set(CM_DATE_WORLD "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME date_equivalence COMMAND cm-date-checks "${CM_DATE_WORLD}")
        add_test(NAME date_original_override COMMAND "${CMAKE_COMMAND}" -E env CM_DATE_ORIGINAL=1
            $<TARGET_FILE:cm-date-checks> "${CM_DATE_WORLD}" --original-routing)
    endif()
endif()

# Authorized English promotion/playoff preset, separate from equivalence tests.
add_executable(cm-english-rules-checks english_rules_checks.cpp english_bench_checks.cpp)
target_link_libraries(cm-english-rules-checks PRIVATE cm_aot)
target_compile_options(cm-english-rules-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    add_test(NAME english_competition_rules COMMAND cm-english-rules-checks "${CM_ORACLE_DIR}")
    if(IS_DIRECTORY "${CM_MATCH_DEBUGGER_GAME_DIR}" AND
       EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
        add_test(NAME english_premier_bench COMMAND cm-english-rules-checks --bench
            "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot"
            "${CM_MATCH_DEBUGGER_GAME_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/english-bench")
    endif()
endif()

target_sources(cm_aot PRIVATE contract_screens_adapter.cpp contract_screens_history.cpp
    contract_screens_candidates.cpp contract_screens_release.cpp contract_screens_database.cpp
    contract_screens_transfer_request.cpp contract_screens_transfer_command.cpp
    contract_screens_negotiation.cpp contract_screens_negotiation_draw.cpp contract_screens_choices.cpp
    contract_screens_basic_command.cpp
    contract_screens_basic_draw.cpp
    contract_screens_bonuses.cpp
    contract_screens_clauses.cpp
    contract_screens_offer_choice.cpp contract_screens_offer_news.cpp contract_screens_offer_details.cpp contract_screens_choice_draw.cpp)
if(EXISTS "${CM_ORACLE_DIR}/program.json")
    set(CM_CONTRACT_SCREENS_REFERENCE "${CMAKE_CURRENT_BINARY_DIR}/contract_screens_reference.cpp")
    add_custom_command(OUTPUT "${CM_CONTRACT_SCREENS_REFERENCE}"
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/make_contract_screens_reference.py"
            "${CM_ORACLE_DIR}" "${CM_CONTRACT_SCREENS_REFERENCE}"
        DEPENDS "${CMAKE_SOURCE_DIR}/../tools/make_contract_screens_reference.py"
            "${CMAKE_SOURCE_DIR}/../tools/contract_screens_audit.py"
            "${CMAKE_SOURCE_DIR}/../tools/compile_recomp.py"
            "${CMAKE_SOURCE_DIR}/contract_screens_routines.inc"
            "${CM_ORACLE_DIR}/instructions.sqlite" "${CM_ORACLE_DIR}/program.json"
        VERBATIM)
    add_executable(cm-contract-screens-checks contract_screens_checks.cpp "${CM_CONTRACT_SCREENS_REFERENCE}")
    target_link_libraries(cm-contract-screens-checks PRIVATE cm_aot)
    target_compile_options(cm-contract-screens-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
    add_test(NAME contract_screens_equivalence COMMAND cm-contract-screens-checks "${CM_ORACLE_DIR}")
    add_test(NAME contract_screens_database_equivalence COMMAND cm-contract-screens-checks "${CM_ORACLE_DIR}" --database)
    add_test(NAME contract_screens_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_contract_screens_audit.py")
endif()

add_executable(cm-simulated-stats-checks simulated_stats_checks.cpp)
target_link_libraries(cm-simulated-stats-checks PRIVATE cm_aot)
target_compile_options(cm-simulated-stats-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME simulated_stats_equivalence COMMAND cm-simulated-stats-checks)
if(Python3_EXECUTABLE)
    add_test(NAME simulated_stats_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_simulated_stats_audit.py")
endif()

option(CM_SIMULATED_STATS_COVERAGE "Instrument the simulated-stats checker owner only" OFF)
if(CM_SIMULATED_STATS_COVERAGE)
    set(CM_SIMULATED_STATS_PROFILE_DIR "${CMAKE_CURRENT_BINARY_DIR}/simulated-stats-coverage")
    file(MAKE_DIRECTORY "${CM_SIMULATED_STATS_PROFILE_DIR}")
    set(CM_SIMULATED_STATS_PROFILE "${CM_SIMULATED_STATS_PROFILE_DIR}/check-%p.profraw")
    add_library(cm_simulated_stats_coverage OBJECT simulated_stats.cpp)
    target_link_libraries(cm_simulated_stats_coverage PRIVATE cm_aot)
    target_compile_options(cm_simulated_stats_coverage PRIVATE
        "-fprofile-instr-generate=${CM_SIMULATED_STATS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_sources(cm-simulated-stats-checks PRIVATE $<TARGET_OBJECTS:cm_simulated_stats_coverage>)
    target_compile_definitions(cm-simulated-stats-checks PRIVATE
        CM_SIMULATED_STATS_PROFILE_DIR="${CM_SIMULATED_STATS_PROFILE_DIR}")
    target_link_options(cm-simulated-stats-checks PRIVATE "-fprofile-instr-generate=${CM_SIMULATED_STATS_PROFILE}")
endif()

add_executable(cm-por-second-checks por_second_checks.cpp)
target_link_libraries(cm-por-second-checks PRIVATE cm_aot)
target_compile_options(cm-por-second-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME por_second_equivalence COMMAND cm-por-second-checks)
if(Python3_EXECUTABLE)
    add_test(NAME por_second_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_por_second_audit.py")
endif()

option(CM_POR_SECOND_COVERAGE "Instrument the Portuguese Second Division checker owner only" OFF)
if(CM_POR_SECOND_COVERAGE)
    set(CM_POR_SECOND_PROFILE_DIR "${CMAKE_CURRENT_BINARY_DIR}/por-second-coverage")
    file(MAKE_DIRECTORY "${CM_POR_SECOND_PROFILE_DIR}")
    set(CM_POR_SECOND_PROFILE "${CM_POR_SECOND_PROFILE_DIR}/check-%p.profraw")
    add_library(cm_por_second_coverage OBJECT por_second.cpp)
    target_link_libraries(cm_por_second_coverage PRIVATE cm_aot)
    target_compile_options(cm_por_second_coverage PRIVATE
        "-fprofile-instr-generate=${CM_POR_SECOND_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_sources(cm-por-second-checks PRIVATE $<TARGET_OBJECTS:cm_por_second_coverage>)
    target_compile_definitions(cm-por-second-checks PRIVATE
        CM_POR_SECOND_PROFILE_DIR="${CM_POR_SECOND_PROFILE_DIR}")
    target_link_options(cm-por-second-checks PRIVATE "-fprofile-instr-generate=${CM_POR_SECOND_PROFILE}")
endif()

add_executable(cm-ger-first-checks ger_first_checks.cpp)
target_link_libraries(cm-ger-first-checks PRIVATE cm_aot)
target_compile_options(cm-ger-first-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME ger_first_equivalence COMMAND cm-ger-first-checks)
if(Python3_EXECUTABLE)
    add_test(NAME ger_first_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_ger_first_audit.py")
endif()

add_executable(cm-african-nations-checks african_nations_checks.cpp)
target_link_libraries(cm-african-nations-checks PRIVATE cm_aot)
target_compile_options(cm-african-nations-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME african_nations_equivalence COMMAND cm-african-nations-checks)
# The external CUP_STAGE constructor is modeled at its dispatch boundary.
# Its generated in-place owner call must decline on both comparison routes.
set_tests_properties(african_nations_equivalence PROPERTIES ENVIRONMENT "CM_CUP_STAGE_ORIGINAL=1")
if(Python3_EXECUTABLE)
    add_test(NAME african_nations_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_african_nations_audit.py")
endif()
option(CM_AFRICAN_NATIONS_COVERAGE "Instrument the African Nations checker owner only" OFF)
if(CM_AFRICAN_NATIONS_COVERAGE)
    set(CM_AFRICAN_NATIONS_PROFILE_DIR "${CMAKE_CURRENT_BINARY_DIR}/african-nations-coverage")
    file(MAKE_DIRECTORY "${CM_AFRICAN_NATIONS_PROFILE_DIR}")
    set(CM_AFRICAN_NATIONS_PROFILE "${CM_AFRICAN_NATIONS_PROFILE_DIR}/check-%p.profraw")
    add_library(cm_african_nations_coverage OBJECT african_nations.cpp)
    target_link_libraries(cm_african_nations_coverage PRIVATE cm_aot)
    target_compile_options(cm_african_nations_coverage PRIVATE
        "-fprofile-instr-generate=${CM_AFRICAN_NATIONS_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_sources(cm-african-nations-checks PRIVATE $<TARGET_OBJECTS:cm_african_nations_coverage>)
    target_compile_definitions(cm-african-nations-checks PRIVATE
        CM_AFRICAN_NATIONS_PROFILE_DIR="${CM_AFRICAN_NATIONS_PROFILE_DIR}")
    target_link_options(cm-african-nations-checks PRIVATE "-fprofile-instr-generate=${CM_AFRICAN_NATIONS_PROFILE}")
endif()

option(CM_GER_FIRST_COVERAGE "Instrument the German First Division checker owner only" OFF)
if(CM_GER_FIRST_COVERAGE)
    set(CM_GER_FIRST_PROFILE_DIR "${CMAKE_CURRENT_BINARY_DIR}/ger-first-coverage")
    file(MAKE_DIRECTORY "${CM_GER_FIRST_PROFILE_DIR}")
    set(CM_GER_FIRST_PROFILE "${CM_GER_FIRST_PROFILE_DIR}/check-%p.profraw")
    add_library(cm_ger_first_coverage OBJECT ger_first.cpp)
    target_link_libraries(cm_ger_first_coverage PRIVATE cm_aot)
    target_compile_options(cm_ger_first_coverage PRIVATE
        "-fprofile-instr-generate=${CM_GER_FIRST_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_sources(cm-ger-first-checks PRIVATE $<TARGET_OBJECTS:cm_ger_first_coverage>)
    target_compile_definitions(cm-ger-first-checks PRIVATE
        CM_GER_FIRST_PROFILE_DIR="${CM_GER_FIRST_PROFILE_DIR}")
    target_link_options(cm-ger-first-checks PRIVATE "-fprofile-instr-generate=${CM_GER_FIRST_PROFILE}")
endif()

add_executable(cm-bra-nat-second-checks bra_nat_second_checks.cpp)
target_link_libraries(cm-bra-nat-second-checks PRIVATE cm_aot)
target_compile_options(cm-bra-nat-second-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME bra_nat_second_equivalence COMMAND cm-bra-nat-second-checks)
# The playoff group constructor is modeled at its dispatch boundary.
set_tests_properties(bra_nat_second_equivalence PROPERTIES
    ENVIRONMENT "CM_CUP_STAGE_ORIGINAL=1;CM_BRA_NAT_SECOND_RULES_ORIGINAL=1")
add_test(NAME bra_nat_second_single_round COMMAND cm-bra-nat-second-checks --single-round)
if(Python3_EXECUTABLE)
    add_test(NAME bra_nat_second_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_bra_nat_second_audit.py")
endif()
option(CM_BRA_NAT_SECOND_COVERAGE "Instrument the Brazilian Second Division checker owner only" OFF)
if(CM_BRA_NAT_SECOND_COVERAGE)
    set(CM_BRA_NAT_SECOND_PROFILE_DIR "${CMAKE_CURRENT_BINARY_DIR}/bra-nat-second-coverage")
    set(CM_BRA_NAT_SECOND_PROFILE "${CM_BRA_NAT_SECOND_PROFILE_DIR}/check-%p.profraw")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/bra-nat-second-coverage")
    add_library(cm_bra_nat_second_coverage OBJECT bra_nat_second.cpp)
    target_link_libraries(cm_bra_nat_second_coverage PRIVATE cm_aot)
    target_compile_options(cm_bra_nat_second_coverage PRIVATE
        "-fprofile-instr-generate=${CM_BRA_NAT_SECOND_PROFILE}" -fcoverage-mapping -ffp-contract=off)
    target_sources(cm-bra-nat-second-checks PRIVATE $<TARGET_OBJECTS:cm_bra_nat_second_coverage>)
    target_compile_definitions(cm-bra-nat-second-checks PRIVATE
        CM_BRA_NAT_SECOND_PROFILE_DIR="${CM_BRA_NAT_SECOND_PROFILE_DIR}")
    target_link_options(cm-bra-nat-second-checks PRIVATE "-fprofile-instr-generate=${CM_BRA_NAT_SECOND_PROFILE}")
endif()

add_executable(cm-rb-greece-checks rb_greece_checks.cpp)
target_link_libraries(cm-rb-greece-checks PRIVATE cm_aot)
target_compile_options(cm-rb-greece-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME rb_greece_equivalence COMMAND cm-rb-greece-checks)
if(Python3_EXECUTABLE)
    add_test(NAME rb_greece_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_rb_greece_audit.py")
endif()
option(CM_RB_GREECE_COVERAGE "Instrument the Greek rulebook checker owner only" OFF)
if(CM_RB_GREECE_COVERAGE)
    add_library(cm_rb_greece_coverage OBJECT rb_greece.cpp)
    target_link_libraries(cm_rb_greece_coverage PRIVATE cm_aot)
    target_compile_options(cm_rb_greece_coverage PRIVATE
        -fprofile-instr-generate -fcoverage-mapping -ffp-contract=off)
    target_sources(cm-rb-greece-checks PRIVATE $<TARGET_OBJECTS:cm_rb_greece_coverage>)
    target_compile_definitions(cm-rb-greece-checks PRIVATE CM_RB_GREECE_COVERAGE)
    target_link_options(cm-rb-greece-checks PRIVATE -fprofile-instr-generate)
endif()

add_executable(cm-hall-of-fame-checks hall_of_fame_checks.cpp)
target_link_libraries(cm-hall-of-fame-checks PRIVATE cm_aot)
target_compile_options(cm-hall-of-fame-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME hall_of_fame_equivalence COMMAND cm-hall-of-fame-checks)
add_test(NAME hall_of_fame_persistence COMMAND cm-hall-of-fame-checks --persistence)
add_test(NAME hall_of_fame_import COMMAND cm-hall-of-fame-checks --import)
add_test(NAME hall_of_fame_categories COMMAND cm-hall-of-fame-checks --categories)
if(CM_ORACLE_DIR)
    add_test(NAME hall_of_fame_category_fallback COMMAND cm-hall-of-fame-checks --category-fallback "${CM_ORACLE_DIR}")
endif()
add_test(NAME hall_of_fame_report COMMAND cm-hall-of-fame-checks --report)
# Keep generated calls to names, ordinals and date formatting on the
# dispatch probe used by the synthetic Hall of Fame dependency models.
set_tests_properties(hall_of_fame_equivalence PROPERTIES ENVIRONMENT "CM_DATABASE_ORIGINAL=1")
set_tests_properties(hall_of_fame_persistence PROPERTIES ENVIRONMENT "CM_UTILS_ORIGINAL=1")
set_tests_properties(hall_of_fame_report PROPERTIES ENVIRONMENT "CM_UTILS_ORIGINAL=1;CM_DATE_ORIGINAL=1")
if(Python3_EXECUTABLE)
    add_test(NAME hall_of_fame_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_hall_of_fame_audit.py")
endif()

option(CM_HALL_OF_FAME_COVERAGE "Instrument the Hall of Fame checker owner only" OFF)
if(CM_HALL_OF_FAME_COVERAGE)
    add_library(cm_hall_of_fame_coverage OBJECT hall_of_fame.cpp)
    target_link_libraries(cm_hall_of_fame_coverage PRIVATE cm_aot)
    target_compile_options(cm_hall_of_fame_coverage PRIVATE
        -fprofile-instr-generate -fcoverage-mapping -ffp-contract=off)
    target_sources(cm-hall-of-fame-checks PRIVATE $<TARGET_OBJECTS:cm_hall_of_fame_coverage>)
    target_link_options(cm-hall-of-fame-checks PRIVATE -fprofile-instr-generate)
endif()

add_executable(cm-national-teams-checks national_teams_checks.cpp)
target_link_libraries(cm-national-teams-checks PRIVATE cm_aot)
target_compile_options(cm-national-teams-checks PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
add_test(NAME national_teams_equivalence COMMAND cm-national-teams-checks)
if(Python3_EXECUTABLE)
    add_test(NAME national_teams_audit
        COMMAND "${Python3_EXECUTABLE}" "${CMAKE_SOURCE_DIR}/../tools/test_national_teams_audit.py")
endif()

# Check binaries link one shared copy of the translated game instead of a static copy each (each static copy is
# 180-540 MB of code). The app, cm-world-replay (the timing reference) and any executable that must not see two
# copies of the runtime keep the static library: one that compiles a source of cm_aot or coverage objects into
# itself (its own definitions would only replace the dylib's for its own calls), or that links another library
# built on cm_aot (the dylib and that library's static copy would hold two runtime states).
option(CM_AOT_SHARED_CHECKS "Link check binaries against a shared copy of cm_aot" ON)
if(CM_AOT_SHARED_CHECKS)
    add_library(cm_aot_shared SHARED aot_shared.cpp)
    target_link_libraries(cm_aot_shared PRIVATE cm_aot)
    target_link_options(cm_aot_shared PRIVATE "LINKER:-force_load,$<TARGET_FILE:cm_aot>")
    target_include_directories(cm_aot_shared INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
    get_target_property(cm_aot_sources cm_aot SOURCES)
    function(cm_links_cm_aot library result)
        set(${result} FALSE PARENT_SCOPE)
        if(NOT TARGET ${library} OR library STREQUAL "cm_aot")
            return()
        endif()
        get_target_property(type ${library} TYPE)
        set(links "")
        foreach(property LINK_LIBRARIES INTERFACE_LINK_LIBRARIES)
            get_target_property(found ${library} ${property})
            if(found)
                list(APPEND links ${found})
            endif()
        endforeach()
        foreach(link IN LISTS links)
            if(link STREQUAL "cm_aot")
                set(${result} TRUE PARENT_SCOPE)
                return()
            endif()
            cm_links_cm_aot("${link}" nested)
            if(nested)
                set(${result} TRUE PARENT_SCOPE)
                return()
            endif()
        endforeach()
    endfunction()
    get_property(cm_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    set(cm_shared_count 0)
    foreach(target IN LISTS cm_targets)
        get_target_property(type ${target} TYPE)
        if(NOT type STREQUAL "EXECUTABLE" OR target STREQUAL "cm-world-replay")
            continue()
        endif()
        get_target_property(bundle ${target} MACOSX_BUNDLE)
        get_target_property(links ${target} LINK_LIBRARIES)
        if(bundle OR NOT links OR NOT "cm_aot" IN_LIST links)
            continue()
        endif()
        set(keep_static FALSE)
        foreach(link IN LISTS links)
            cm_links_cm_aot("${link}" nested)
            if(nested)
                set(keep_static TRUE)
            endif()
        endforeach()
        get_target_property(sources ${target} SOURCES)
        foreach(source IN LISTS sources)
            if(source MATCHES "TARGET_OBJECTS" OR source IN_LIST cm_aot_sources)
                set(keep_static TRUE)
            endif()
        endforeach()
        if(NOT keep_static)
            list(TRANSFORM links REPLACE "^cm_aot$" "cm_aot_shared")
            set_target_properties(${target} PROPERTIES LINK_LIBRARIES "${links}")
            math(EXPR cm_shared_count "${cm_shared_count} + 1")
        endif()
    endforeach()
    message(STATUS "Check binaries on the shared cm_aot: ${cm_shared_count}")
endif()

# The plain values of every competition of a world snapshot, as TOML (competition_values.hpp).
add_executable(cm-competition-values competition_values_main.cpp)
target_link_libraries(cm-competition-values PRIVATE cm_aot)
target_compile_options(cm-competition-values PRIVATE -Wall -Wextra -Werror -Wpedantic -ffp-contract=off)
if(EXISTS "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot")
    add_test(NAME competition_values
        COMMAND cm-competition-values "${CM_BENCHMARK_DIR}/world/season-day/initial.snapshot" --out "${CMAKE_CURRENT_BINARY_DIR}/competition-values.toml" --check)
endif()

# Profile-guided optimisation of everything the app and cm-world-replay link (docs/native-build-storage.md,
# "Profile-guided optimisation"; tools/dev.sh pgo). Both options are OFF by default and change no flag then.
#   CM_PGO_GENERATE      IR-level instrumentation (-fprofile-generate); a build for training runs only.
#   CM_PGO_PAGES=<file>  with it: of the generated pages, instrument only those listed (one page_XXXXX per line).
#                        Instrumenting all of them doubles their code and the executable no longer links (arm64
#                        branches reach 128 MB, the linker's islands add one hop, so about 250 MB of code at most).
#   CM_PGO_PROFILE=<f>   -fprofile-use=<f>, an indexed .profdata merged from those runs. Functions whose control
#                        flow changed since the training are ignored, so a stale profile still builds; the
#                        warnings about unprofiled, missing and out-of-date functions are off for that reason
#                        (the mismatch one is a backend error under -Werror, and `main` of every training
#                        executable shares one profile name, so even a fresh profile triggers it). Trained on the
#                        app, an inline function instantiated in Objective-C++ and C++ files (std::string in
#                        ui_bridge.mm) gets value sites that differ between them: -Wbackend-plugin, off too.
# Floating-point flags are untouched (-ffp-contract=off stays where it is, no -ffast-math).
option(CM_PGO_GENERATE "Instrument the game libraries and replay tools to record a PGO profile" OFF)
set(CM_PGO_PROFILE "" CACHE FILEPATH "Merged .profdata to optimise the game libraries and replay tools with")
set(CM_PGO_PAGES "" CACHE FILEPATH "With CM_PGO_GENERATE: the generated pages to instrument (default: all)")
if(CM_PGO_GENERATE AND CM_PGO_PROFILE)
    message(FATAL_ERROR "CM_PGO_GENERATE and CM_PGO_PROFILE are exclusive")
endif()
if(CM_PGO_PROFILE AND NOT EXISTS "${CM_PGO_PROFILE}")
    message(FATAL_ERROR "CM_PGO_PROFILE does not exist: ${CM_PGO_PROFILE}")
endif()
if(CM_PGO_GENERATE OR CM_PGO_PROFILE)
    set(cm_pgo_targets cm_yoga cm_form_layout cm_audio cm_ui cm_snapshot_stream cm_aot cm_probe_host
        cm-world-replay cm-match-replay cm-native-prototype)
    foreach(target IN LISTS cm_pgo_targets)
        if(NOT TARGET ${target})
            continue()
        endif()
        if(CM_PGO_GENERATE)
            target_link_options(${target} PUBLIC -fprofile-generate)
            target_compile_options(${target} PRIVATE -fprofile-generate)
        else()
            target_compile_options(${target} PRIVATE "-fprofile-use=${CM_PGO_PROFILE}"
                -Wno-profile-instr-unprofiled -Wno-profile-instr-out-of-date -Wno-profile-instr-missing
                -Wno-backend-plugin
                "SHELL:-mllvm -no-pgo-warn-mismatch" "SHELL:-mllvm -no-pgo-warn-mismatch-comdat-weak")
        endif()
    endforeach()
    get_target_property(cm_pgo_sources cm_aot SOURCES)
    if(CM_PGO_GENERATE AND CM_PGO_PAGES)
        # Handwritten code and the listed pages are instrumented; the other pages keep their normal code
        # (-fno-profile-generate after the target's -fprofile-generate).
        file(STRINGS "${CM_PGO_PAGES}" cm_pgo_listed)
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CM_PGO_PAGES}")
        foreach(source IN LISTS cm_pgo_sources)
            if(source MATCHES "(^|/)generated/page_[0-9a-f]+\\.cpp$")
                get_filename_component(page "${source}" NAME_WE)
                if(NOT page IN_LIST cm_pgo_listed)
                    set_property(SOURCE "${source}" APPEND PROPERTY COMPILE_OPTIONS -fno-profile-generate)
                endif()
                set_property(SOURCE "${source}" APPEND PROPERTY OBJECT_DEPENDS "${CM_PGO_PAGES}")
            endif()
        endforeach()
    endif()
    if(CM_PGO_PROFILE)
        # A refreshed profile of the same path must rebuild the objects that read it.
        set_property(SOURCE ${cm_pgo_sources} APPEND PROPERTY OBJECT_DEPENDS "${CM_PGO_PROFILE}")
    endif()
endif()

# The 600-advance match intervals of .local/benchmarks/match, run as the app runs them (initial.snapshot and
# match.txt of a capture directory; the harness is machine-local, so the target exists only where it does):
# training input for the match engine, which cm-world-replay's day and week captures hardly reach, and its timing.
if(EXISTS "${CM_BENCHMARK_DIR}/harness/match_benchmark_app.cpp")
    add_executable(cm-match-benchmark "${CM_BENCHMARK_DIR}/harness/match_benchmark_app.cpp")
    target_link_libraries(cm-match-benchmark PRIVATE cm_match_debugger_factory)
    target_compile_options(cm-match-benchmark PRIVATE -ffp-contract=off)
    if(CM_PGO_GENERATE)
        target_compile_options(cm-match-benchmark PRIVATE -fprofile-generate)
    endif()
endif()
