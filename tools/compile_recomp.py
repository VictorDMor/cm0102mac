#!/usr/bin/env python3
"""Translate selected, reachable original PowerPC P-code to build-time C++.

Unresolved indirect destinations stop the native program with an address. They
never fall back to interpreting instructions. Expand roots and rebuild offline.
"""
import argparse
import bisect
from collections import defaultdict, deque
from concurrent.futures import ProcessPoolExecutor
from contextlib import closing
import functools
import json
import hashlib
import inspect
from itertools import groupby
import multiprocessing
import os
import re
from pathlib import Path
import sqlite3
import struct
import generation_freshness
import production_routes
from generation_storage import seed_generated
from unsigned_division_audit import require_unsigned_division_routine
from match_presentation_audit import require_match_presentation_context
from match_speed_audit import require_match_speed_context, MATCH_SPEED_PAGES, MATCH_SPEED_HUMAN_ENTRIES
from local_temporaries import LocalTemporaries
from native_record_fields import CONTRACTS as NATIVE_RECORD_FIELDS, fingerprint as instruction_fingerprint, load_leaves, generate_native_record_fields
from native_sort8 import ENTRY as NATIVE_SORT8_ENTRY, load_sort8, require_sort8_page, generate_sort8
from vector_context_lowering import lower_vector_intrinsic
from calendar_audit import require_calendar_contract
from rng_core_audit import require_rng_core_contract, RNG_CORE_ENTRIES
from background_selection_audit import (require_background_selection_contract, BACKGROUND_SELECTION_ENTRIES,
                                        BACKGROUND_SELECTION_ACCESS_INSTRUCTIONS)
from collection_lookup_audit import require_collection_lookup_contract, COLLECTION_LOOKUP_ENTRIES
from string_core_audit import require_string_core_contract, STRING_CORE_ENTRIES
from memory_primitives_audit import (require_memory_primitives_contract, MEMORY_PRIMITIVES_ENTRIES,
                                     MEMORY_PRIMITIVES_ACCESS_INSTRUCTIONS)
from integer_parsing_audit import (require_integer_parsing_contract, require_integer_parsing_index,
                                   require_integer_parsing_hooks,
                                   INTEGER_PARSING_ENTRIES)
from formatted_input_audit import (require_formatted_input_contract, require_formatted_input_index,
                                   require_formatted_input_hooks, FORMATTED_INPUT_ENTRIES)
from character_conversion_audit import (require_character_conversion_contract, require_character_conversion_index,
                                       require_character_conversion_hooks, CHARACTER_CONVERSION_ENTRIES)
from floating_input_audit import (require_floating_input_contract, require_floating_input_index,
                                  require_floating_input_hooks, FLOATING_INPUT_ENTRIES)
from formatted_output_audit import (require_formatted_output_contract, require_formatted_output_index,
                                    require_formatted_output_hooks, FORMATTED_OUTPUT_ENTRIES)
from allocator_audit import (require_allocator_contract, require_allocator_index,
                             require_allocator_hooks, ALLOCATOR_ENTRIES)
from stream_buffer_audit import (require_stream_buffer_contract, require_stream_buffer_index,
                                 require_stream_buffer_hooks, STREAM_BUFFER_ENTRIES)
from stream_io_audit import (require_stream_io_contract, require_stream_io_index,
                             require_stream_io_hooks, STREAM_IO_ENTRIES)
from file_controller_audit import (require_file_controller_contract, require_file_controller_index,
                                   require_file_controller_hooks, FILE_CONTROLLER_ENTRIES)
from file_path_audit import (require_file_path_contract, require_file_path_index,
                             require_file_path_hooks, FILE_PATH_ENTRIES)
from runtime_lifecycle_audit import (require_runtime_lifecycle_contract, require_runtime_lifecycle_index,
                                    require_runtime_lifecycle_hooks, RUNTIME_LIFECYCLE_ENTRIES)
from code_fragment_audit import (require_code_fragment_contract, require_code_fragment_index,
                                require_code_fragment_hooks, CODE_FRAGMENT_ENTRIES)
from cpp_object_storage_audit import (require_cpp_object_storage_contract, require_cpp_object_storage_index,
                                    require_cpp_object_storage_hooks, CPP_OBJECT_STORAGE_ENTRIES)
from exception_runtime_audit import (require_exception_runtime_contract, require_exception_runtime_index,
                                    require_exception_runtime_hooks, EXCEPTION_RUNTIME_ENTRIES)
from compiler_arithmetic_audit import (require_compiler_arithmetic_contract, require_compiler_arithmetic_index,
                                     require_compiler_arithmetic_hooks, compiler_arithmetic_hook, COMPILER_ARITHMETIC_ENTRIES)
from native_drawing_audit import NATIVE_DRAWING_BOUNDARIES, require_native_drawing_contract
from adaptive_gui_audit import ADAPTIVE_GUI_INSTRUCTIONS, ADAPTIVE_BACKGROUND_BOUNDARY
from restart_game_audit import RESTART_CALLS
from holiday_return_audit import HOLIDAY_RETURN_HOOKS
from profiling_boundaries import PROFILE_BOUNDARIES, profiling_hook
from register_context_audit import (require_register_context_contract, require_register_context_index,
                                   require_register_context_hooks, register_context_hook,
                                   REGISTER_CONTEXT_ENTRIES, CAPTURE_OBSERVATIONS)
from stdlib_core_audit import (require_stdlib_core_contract, require_stdlib_core_index,
                               require_stdlib_core_hooks, stdlib_core_hook, STDLIB_CORE_ENTRIES)
from time_runtime_audit import (require_time_runtime_contract, require_time_runtime_index,
                                require_time_runtime_hooks, time_runtime_hook, TIME_RUNTIME_ENTRIES)

from import_descriptor_audit import (require_import_descriptor_contract, require_import_descriptor_index,
                                     require_import_descriptor_hooks, import_descriptor_hook, IMPORT_DESCRIPTOR_ENTRIES)

from native_service_audit import (require_native_service_contract, require_native_service_index,
                                  require_native_service_hooks, native_service_hook, NATIVE_SERVICE_ENTRIES)

from engine_initialization_audit import (require_engine_initialization_contract, require_engine_initialization_index,
                                         require_engine_initialization_hooks, engine_initialization_hook,
                                         ENGINE_INITIALIZATION_ENTRIES)
from utility_object_audit import (require_utility_object_contract, require_utility_object_index,
                                 require_utility_object_hooks, utility_object_hook, UTILITY_OBJECT_ENTRIES)

from tree_mutation_audit import (require_tree_mutation_contract, require_tree_mutation_index,
                                 require_tree_mutation_hooks, tree_mutation_hook, TREE_MUTATION_ENTRIES)

from aggregate_object_audit import (require_aggregate_object_contract, require_aggregate_object_index,
                                    require_aggregate_object_hooks, aggregate_object_hook, AGGREGATE_OBJECT_ENTRIES)

from record_group_audit import (require_record_group_contract, require_record_group_index,
                                require_record_group_hooks, record_group_hook, RECORD_GROUP_ENTRIES)

from record_history_audit import (require_record_history_contract, require_record_history_index,
                                  require_record_history_hooks, record_history_hook, RECORD_HISTORY_ENTRIES)

from record_query_audit import (require_record_query_contract, require_record_query_index,
                                require_record_query_hooks, record_query_hook, RECORD_QUERY_ENTRIES)
from match_engine_audit import (require_match_engine_contract, require_match_engine_index,
                               require_match_engine_hooks, match_engine_hook, MATCH_ENGINE_ENTRIES)
from match_actor_audit import (require_match_actor_contract, require_match_actor_index,
                              require_match_actor_hooks, match_actor_hook, MATCH_ACTOR_ENTRIES)
from actor_construction_audit import (require_actor_construction_contract, require_actor_construction_index,
                                      require_actor_construction_hooks, actor_construction_hook, ACTOR_CONSTRUCTION_ENTRIES)
from spatial_role_audit import (require_spatial_role_contract, require_spatial_role_index,
                                require_spatial_role_hooks, spatial_role_hook, SPATIAL_ROLE_ENTRIES)
from marking_pressure_audit import (require_marking_pressure_contract, require_marking_pressure_index,
                                    require_marking_pressure_hooks, marking_pressure_hook, MARKING_PRESSURE_ENTRIES)
from player_decision_audit import (require_player_decision_contract, require_player_decision_index,
                                    require_player_decision_hooks, player_decision_hook, PLAYER_DECISION_ENTRIES)
from actor_motion_audit import (require_actor_motion_contract, require_actor_motion_index,
                                require_actor_motion_hooks, actor_motion_hook, ACTOR_MOTION_ENTRIES)

# DATE.CPP itself is C++ (date_audit.py); these two date comparisons live in another unit.
CALENDAR_ADAPTER_ENTRIES = (0x103317f0, 0x10331860)
from player_movement_audit import (require_player_movement_contract, require_player_movement_index,
                                   require_player_movement_hooks, player_movement_hook, PLAYER_MOVEMENT_ENTRIES)

from match_discipline_audit import (require_match_discipline_contract, require_match_discipline_index,
                                   require_match_discipline_hooks, match_discipline_hook, MATCH_DISCIPLINE_ENTRIES)

from match_random_audit import (require_match_random_contract, require_match_random_index,
                                require_match_random_hooks, match_random_hook, MATCH_RANDOM_ENTRIES)
from team_spatial_audit import (require_team_spatial_contract, require_team_spatial_index,
                                require_team_spatial_hooks, team_spatial_hook, TEAM_SPATIAL_ENTRIES)

from pitch_distance_audit import (require_pitch_distance_contract, require_pitch_distance_index,
                                  require_pitch_distance_hooks, pitch_distance_hook, PITCH_DISTANCE_ENTRIES)

from actor_order_audit import (require_actor_order_contract, require_actor_order_index,
                                  require_actor_order_hooks, actor_order_hook, ACTOR_ORDER_ENTRIES)

from movement_choice_audit import (require_movement_choice_contract, require_movement_choice_index,
                                  require_movement_choice_hooks, movement_choice_hook, MOVEMENT_CHOICE_ENTRIES)
from team_line_audit import (require_team_line_contract, require_team_line_index,
                                  require_team_line_hooks, team_line_hook, TEAM_LINE_ENTRIES)
from ball_action_audit import (require_ball_action_contract, require_ball_action_index,
                                  require_ball_action_hooks, ball_action_hook, BALL_ACTION_ENTRIES)
from ball_contact_audit import (require_ball_contact_contract, require_ball_contact_index,
                                  require_ball_contact_hooks, ball_contact_hook, BALL_CONTACT_ENTRIES)

from actor_attributes_audit import (require_actor_attributes_contract, require_actor_attributes_index,
                                    require_actor_attributes_hooks, actor_attributes_hook, ACTOR_ATTRIBUTES_ENTRIES)


from awol_records_audit import (require_awol_records_contract, require_awol_records_index,
    require_awol_records_hooks, awol_records_hook, AWOL_RECORDS_ENTRIES)
from contract_query_audit import (require_contract_query_contract, require_contract_query_index,
    require_contract_query_hooks, contract_query_hook, CONTRACT_QUERY_ENTRIES)
from contract_storage_audit import (require_contract_storage_contract, require_contract_storage_index,
    require_contract_storage_hooks, contract_storage_hook, CONTRACT_STORAGE_ENTRIES)
from contract_terms_audit import (require_contract_terms_contract, require_contract_terms_index,
    require_contract_terms_hooks, contract_terms_hook, CONTRACT_TERMS_ENTRIES)
from contract_review_audit import (require_contract_review_contract, require_contract_review_index,
    require_contract_review_hooks, contract_review_hook, CONTRACT_REVIEW_ENTRIES)
from transfer_manager_audit import (TRANSFER_MANAGER_ENTRIES, require_transfer_manager_index,
    require_transfer_manager_hooks, transfer_manager_hook)
from transfer_offer_audit import (require_transfer_offer_contract, require_transfer_offer_index,
    require_transfer_offer_hooks, transfer_offer_hook, TRANSFER_OFFER_ENTRIES)
from club_shortlist_storage_audit import (require_club_shortlist_storage_contract, require_club_shortlist_storage_index,
    require_club_shortlist_storage_hooks, club_shortlist_storage_hook, CLUB_SHORTLIST_STORAGE_ENTRIES)
from shortlist_category_audit import (require_shortlist_category_contract, require_shortlist_category_index,
    require_shortlist_category_hooks, shortlist_category_hook, SHORTLIST_CATEGORY_ENTRIES)
from shortlist_links_audit import (require_shortlist_links_contract, require_shortlist_links_index,
    require_shortlist_links_hooks, shortlist_links_hook, SHORTLIST_LINKS_ENTRIES)
from shortlist_recruitment_audit import (require_shortlist_recruitment_contract, require_shortlist_recruitment_index,
    require_shortlist_recruitment_hooks, shortlist_recruitment_hook, SHORTLIST_RECRUITMENT_ENTRIES)
from shortlist_assessment_audit import (require_shortlist_assessment_contract, require_shortlist_assessment_index,
    require_shortlist_assessment_hooks, shortlist_assessment_hook, SHORTLIST_ASSESSMENT_ENTRIES)
from shortlist_quotation_audit import (require_shortlist_quotation_contract, require_shortlist_quotation_index,
    require_shortlist_quotation_hooks, shortlist_quotation_hook, SHORTLIST_QUOTATION_ENTRIES)
from shortlist_policy_audit import (require_shortlist_policy_contract, require_shortlist_policy_index,
    require_shortlist_policy_hooks, shortlist_policy_hook, SHORTLIST_POLICY_ENTRIES)
from profile_qualification_audit import (require_profile_qualification_contract, require_profile_qualification_index,
    require_profile_qualification_hooks, profile_qualification_hook, PROFILE_QUALIFICATION_ENTRIES)
from tactics_audit import TACTICS_ENTRIES, TACTICS_LEAVES, require_tactics_index, tactics_hook
from main_program_audit import MAIN_PROGRAM_ENTRIES, require_main_program_index, main_program_hook
from club_history_audit import CLUB_HISTORY_ENTRIES, require_club_history_index, club_history_hook
from club_records_audit import CLUB_RECORDS_ENTRIES, require_club_records_index, club_records_hook
from match_pl_audit import MATCH_PL_GENERATOR_ENTRIES as MATCH_PL_ENTRIES
from match_pl_audit import require_match_pl_index, match_pl_hook
from match_eng_audit import (MATCH_ENG_ENTRIES, MATCH_ENG_LEAVES, require_match_eng_index, match_eng_hook,
                            require_match_eng_hooks)
from screen_manager_audit import SCREEN_MANAGER_ENTRIES, require_screen_manager_index, screen_manager_hook
from inter_amer_cup_audit import INTER_AMER_CUP_ENTRIES, require_inter_amer_cup_index, inter_amer_cup_hook
from euro_champ_qual_audit import EURO_CHAMP_QUAL_ENTRIES, require_euro_champ_qual_index, euro_champ_qual_hook
from croatian_cup_audit import CROATIAN_CUP_ENTRIES, ROUTINES as CROATIAN_CUP_ROUTINES, require_croatian_cup_index
from pol_cup_audit import POL_CUP_ENTRIES, require_pol_cup_index, pol_cup_hook
from fifa_rankings_audit import FIFA_RANKINGS_ENTRIES, require_fifa_rankings_index, fifa_rankings_hook
from cash_audit import CASH_ENTRIES, require_cash_index, cash_hook
from awol_audit import AWOL_ENTRIES, require_awol_index, awol_hook
from simulated_stats_audit import (SIMULATED_STATS_ENTRIES, simulated_stats_hook, require_simulated_stats_hooks)
from match_day_driver_audit import MATCH_DAY_DRIVER_ENTRIES, match_day_driver_hook, require_match_day_driver_hooks
from por_second_audit import POR_SECOND_ENTRIES, por_second_hook, require_por_second_hooks
from ger_first_audit import GER_FIRST_ENTRIES, ger_first_hook, require_ger_first_hooks
from african_nations_audit import AFRICAN_NATIONS_ENTRIES, african_nations_hook, require_african_nations_hooks
from national_teams_audit import NATIONAL_TEAMS_ENTRIES, national_teams_hook, require_national_teams_hooks
from hall_of_fame_audit import HALL_OF_FAME_ENTRIES, hall_of_fame_hook, require_hall_of_fame_hooks
from rb_greece_audit import RB_GREECE_ENTRIES, rb_greece_hook, require_rb_greece_hooks
from bra_nat_second_audit import BRA_NAT_SECOND_ENTRIES, bra_nat_second_hook, require_bra_nat_second_hooks
from staff_contracts_audit import (STAFF_CONTRACTS_ENTRIES, staff_contracts_hook, require_staff_contracts_hooks)
from siprint_audit import SIPRINT_ENTRIES, require_siprint_index, siprint_hook, require_siprint_hooks
from database_audit import DATABASE_ENTRIES, require_database_index, database_hook, require_database_hooks
from match_man_audit import MATCH_MAN_ENTRIES, require_match_man_index, match_man_hook, require_match_man_hooks
from manager_manager_audit import MANAGER_MANAGER_ENTRIES, require_manager_manager_index, manager_manager_hook, require_manager_manager_hooks
from discipline_audit import DISCIPLINE_ENTRIES, require_discipline_index, discipline_hook, require_discipline_hooks
from cup_stage_audit import CUP_STAGE_ENTRIES, require_cup_stage_index, cup_stage_hook, require_cup_stage_hooks
from db_files_audit import DB_FILES_ENTRIES, require_db_files_index, db_files_hook, require_db_files_hooks
from international_awards_audit import INTERNATIONAL_AWARDS_ENTRIES, require_international_awards_index, international_awards_hook
from nation_awards_audit import NATION_AWARDS_ENTRIES, require_nation_awards_index, nation_awards_hook
from dispute_audit import DISPUTE_ENTRIES, require_dispute_index, dispute_hook
from award_manager_audit import AWARD_MANAGER_ENTRIES, require_award_manager_index, award_manager_hook
from award_shortlist_audit import AWARD_SHORTLIST_ENTRIES, require_award_shortlist_index, award_shortlist_hook
from transfer_screens_audit import TRANSFER_SCREENS_ENTRIES, require_transfer_screens_index, transfer_screens_hook
from oceania_nations_audit import OCEANIA_NATIONS_ENTRIES, require_oceania_nations_index, oceania_nations_hook
from news_audit import NEWS_ENTRIES, require_news_index, news_hook
from contract_screens_audit import (CONTRACT_SCREENS_ENTRIES, contract_screens_hook,
    require_contract_screens_hooks, require_contract_screens_index)
from news_screens_audit import NEWS_SCREENS_ENTRIES, require_news_screens_index, news_screens_hook, require_news_screens_hooks
from qsort4x_audit import QSORT4X_ENTRIES, require_qsort4x_index, qsort4x_hook, require_qsort4x_hooks
from date_audit import DATE_ENTRIES, require_date_index, date_hook, require_date_hooks
from injury_unit_audit import (INJURY_UNIT_ENTRIES, require_injury_unit_index,
    injury_unit_hook, require_injury_unit_hooks)
from finance_audit import FINANCE_ENTRIES, require_finance_index, finance_hook, require_finance_hooks
from human_manager_audit import HUMAN_MANAGER_ENTRIES, require_human_manager_index, human_manager_hook, require_human_manager_hooks
from fog_of_war_audit import FOG_OF_WAR_ENTRIES, require_fog_of_war_index, fog_of_war_hook, require_fog_of_war_hooks
from comp_audit import COMP_ENTRIES, require_comp_index, comp_hook, require_comp_hooks
from league_audit import LEAGUE_BASE_ENTRIES, require_league_base_index, league_base_hook, require_league_base_hooks
from cup_audit import CUP_BASE_ENTRIES, require_cup_base_index, cup_base_hook, require_cup_base_hooks
from comp_util_audit import COMP_UTIL_HOOKED, require_comp_util_index, comp_util_hook, require_comp_util_hooks
from player_regen_audit import PLAYER_REGEN_HOOKED, require_player_regen_index, player_regen_hook, require_player_regen_hooks
from game_unit_audit import GAME_UNIT_HOOKED, require_game_unit_index, game_unit_hook, require_game_unit_hooks
from font_engine_audit import FONT_ENGINE_HOOKED, require_font_engine_index, font_engine_hook, require_font_engine_hooks
from font_cpp_audit import FONT_CPP_HOOKED, require_font_cpp_index, font_cpp_hook, require_font_cpp_hooks
from graph_carbon_audit import GRAPH_CARBON_HOOKED, require_graph_carbon_index, graph_carbon_hook, require_graph_carbon_hooks
from assertion_audit import ASSERTION_HOOKED, require_assertion_index, assertion_hook, require_assertion_hooks
from league_engine_audit import LEAGUE_ENGINE_HOOKED, require_league_engine_index, league_engine_hook, require_league_engine_hooks
from cup_engine_audit import CUP_ENGINE_HOOKED, require_cup_engine_index, cup_engine_hook, require_cup_engine_hooks
from match_official_audit import MATCH_OFFICIAL_HOOKED, require_match_official_index, match_official_hook, require_match_official_hooks
from match_stats_audit import MATCH_STATS_HOOKED, require_match_stats_index, match_stats_hook, require_match_stats_hooks
from weather_audit import WEATHER_HOOKED, require_weather_index, weather_hook, require_weather_hooks
from comp_stats_audit import COMP_STATS_HOOKED, require_comp_stats_index, comp_stats_hook, require_comp_stats_hooks
from fix_man_audit import FIX_MAN_HOOKED, require_fix_man_index, fix_man_hook, require_fix_man_hooks
from display_audit import DISPLAY_ENTRIES, require_display_index, display_hook, require_display_hooks
from transfer_offer_unit_audit import (TRANSFER_OFFER_UNIT_ENTRIES, require_transfer_offer_unit_index,
    transfer_offer_unit_hook, require_transfer_offer_unit_hooks)
from game_config_audit import GAME_CONFIG_ENTRIES, require_game_config_index, game_config_hook, require_game_config_hooks
from ruling_bodies_audit import RULING_BODIES_ENTRIES, require_ruling_bodies_index, ruling_bodies_hook, require_ruling_bodies_hooks
from bra_reg_central_audit import BRA_REG_CENTRAL_ENTRIES, require_bra_reg_central_index, bra_reg_central_hook, require_bra_reg_central_hooks
from bra_reg_parana_audit import BRA_REG_PARANA_ENTRIES, require_bra_reg_parana_index, bra_reg_parana_hook, require_bra_reg_parana_hooks
from bra_reg_gaucho_audit import BRA_REG_GAUCHO_ENTRIES, require_bra_reg_gaucho_index, bra_reg_gaucho_hook, require_bra_reg_gaucho_hooks
from european_cup_audit import EUROPEAN_CUP_ENTRIES, require_european_cup_index, european_cup_hook, require_european_cup_hooks
from media_audit import MEDIA_ENTRIES, require_media_index, media_hook, require_media_hooks
from utils_audit import UTILS_HOOKED_ENTRIES, require_utils_index, utils_hook, require_utils_hooks
from file_screens_audit import FILE_SCREENS_ENTRIES, require_file_screens_index, file_screens_hook, require_file_screens_hooks
from contract_manager_audit import (CONTRACT_MANAGER_ENTRIES, require_contract_manager_index,
                                    contract_manager_hook, require_contract_manager_hooks)
from player_stats_audit import PLAYER_STATS_ENTRIES, require_player_stats_index, player_stats_hook
from shortlist_manager_audit import SHORTLIST_MANAGER_ENTRIES, require_shortlist_manager_index, shortlist_manager_hook
from contract_draft_audit import (require_contract_draft_contract, require_contract_draft_index,
    require_contract_draft_hooks, contract_draft_hook, CONTRACT_DRAFT_ENTRIES)
from contract_display_audit import (require_contract_display_contract, require_contract_display_index,
    require_contract_display_hooks, contract_display_hook, CONTRACT_DISPLAY_ENTRIES)
from money_value_audit import (require_money_value_contract, require_money_value_index,
    require_money_value_hooks, money_value_hook, MONEY_VALUE_ENTRIES)
from money_text_audit import (require_money_text_contract, require_money_text_index,
    require_money_text_hooks, money_text_hook, MONEY_TEXT_ENTRIES)
from money_configuration_audit import (require_money_configuration_contract, require_money_configuration_index,
    require_money_configuration_hooks, money_configuration_hook, MONEY_CONFIGURATION_ENTRIES)
from preferences_actions_audit import (require_preferences_actions_contract, require_preferences_actions_index,
    require_preferences_actions_hooks, preferences_actions_hook, PREFERENCES_ACTIONS_ENTRIES)
from preferences_screen_audit import (require_preferences_screen_contract, require_preferences_screen_index,
    require_preferences_screen_hooks, preferences_screen_hook, PREFERENCES_SCREEN_ENTRIES)
from localization_lookup_audit import (require_localization_lookup_contract, require_localization_lookup_index,
    require_localization_lookup_hooks, localization_lookup_hook, LOCALIZATION_LOOKUP_ENTRIES)
from localization_format_audit import (require_localization_format_contract, require_localization_format_index,
    require_localization_format_hooks, localization_format_hook, LOCALIZATION_FORMAT_ENTRIES)
from localization_catalog_audit import (require_localization_catalog_contract, require_localization_catalog_index,
    require_localization_catalog_hooks, localization_catalog_hook, LOCALIZATION_CATALOG_ENTRIES)
from range_sampling_audit import (require_range_sampling_contract, require_range_sampling_index,
    require_range_sampling_hooks, range_sampling_hook, RANGE_SAMPLING_ENTRIES)
from match_target_audit import (require_match_target_contract, require_match_target_index,
    require_match_target_hooks, match_target_hook, MATCH_TARGET_ENTRIES)
from match_selection_audit import (require_match_selection_contract, require_match_selection_index,
    require_match_selection_hooks, match_selection_hook, MATCH_SELECTION_ENTRIES)
from match_selection_support_audit import (require_match_selection_support_contract, require_match_selection_support_index,
    require_match_selection_support_hooks, match_selection_support_hook, MATCH_SELECTION_SUPPORT_ENTRIES)
from actor_encounter_audit import (require_actor_encounter_contract, require_actor_encounter_index,
    require_actor_encounter_hooks, actor_encounter_hook, ACTOR_ENCOUNTER_ENTRIES)
from training_manager_audit import require_training_manager_index
from training_schedule_audit import require_training_schedule_index
from training_edit_session_audit import require_training_edit_session_index
from forward_copy_audit import require_forward_copy_index
from zipdir_audit import require_zipdir_index
from record_list_audit import require_record_list_index
from virtual_staff_audit import require_virtual_staff_index
from squad_manager_audit import require_squad_manager_index
from key_nation_audit import require_key_nation_index
from fixture_filter_audit import require_fixture_filter_index
from ruling_body_audit import require_ruling_body_index
from record_utils_audit import require_record_utils_index
from linked_text_audit import require_linked_text_index
from match_event_audit import (require_event_inventory, require_match_event_contract, require_match_event_index,
    require_match_event_hooks, match_event_hook, MATCH_EVENT_ROUTES)
from actor_flags_audit import (require_actor_flags_contract, require_actor_flags_index,
    require_actor_flags_hooks, actor_flags_hook, ACTOR_FLAGS_ENTRIES)
from actor_effects_audit import (require_actor_effects_contract, require_actor_effects_index,
    require_actor_effects_hooks, actor_effects_hook, ACTOR_EFFECTS_ENTRIES)
from target_acceptance_audit import (require_target_acceptance_contract, require_target_acceptance_index,
    require_target_acceptance_hooks, target_acceptance_hook, TARGET_ACCEPTANCE_ENTRIES)
from actor_action_audit import (require_actor_action_contract, require_actor_action_index,
    require_actor_action_hooks, actor_action_hook, ACTOR_ACTION_ENTRIES, load_actor_action_table)
from actor_policy_audit import (require_actor_policy_contract, require_actor_policy_index,
    require_actor_policy_hooks, actor_policy_hook, ACTOR_POLICY_ENTRIES)
from turbo_pages import TURBO_PAGES, bound_turbo_hook

SEMANTIC_REPLACEMENTS = (
    tuple((entry, "calendar_adapter") for entry in CALENDAR_ADAPTER_ENTRIES) +
    tuple((entry, "rng_core_adapter") for entry in RNG_CORE_ENTRIES) +
    tuple((entry, "background_selection_adapter") for entry in BACKGROUND_SELECTION_ENTRIES) +
    tuple((entry, "collection_lookup_adapter") for entry in COLLECTION_LOOKUP_ENTRIES) +
    tuple((entry, "string_core_adapter") for entry in STRING_CORE_ENTRIES) +
    tuple((entry, "memory_primitives_adapter") for entry in MEMORY_PRIMITIVES_ENTRIES) +
    tuple((entry, "integer_parsing_adapter") for entry in INTEGER_PARSING_ENTRIES) +
    tuple((entry, "formatted_input_adapter") for entry in FORMATTED_INPUT_ENTRIES) +
    tuple((entry, "formatted_output_adapter") for entry in FORMATTED_OUTPUT_ENTRIES) +
    tuple((entry, "character_conversion_adapter") for entry in CHARACTER_CONVERSION_ENTRIES) +
    tuple((entry, "floating_input_adapter") for entry in FLOATING_INPUT_ENTRIES) +
    tuple((entry, "allocator_adapter") for entry in ALLOCATOR_ENTRIES) +
    tuple((entry, "stream_buffer_adapter") for entry in STREAM_BUFFER_ENTRIES) +
    tuple((entry, "stream_io_adapter") for entry in STREAM_IO_ENTRIES) +
    tuple((entry, "file_controller_adapter") for entry in FILE_CONTROLLER_ENTRIES) +
    tuple((entry, "file_path_adapter") for entry in FILE_PATH_ENTRIES) +
    tuple((entry, "runtime_lifecycle_adapter") for entry in RUNTIME_LIFECYCLE_ENTRIES) +
    tuple((entry, "code_fragment_adapter") for entry in CODE_FRAGMENT_ENTRIES) +
    tuple((entry, "cpp_object_storage_adapter") for entry in CPP_OBJECT_STORAGE_ENTRIES) +
    tuple((entry, "exception_runtime_adapter") for entry in EXCEPTION_RUNTIME_ENTRIES) +
    tuple((entry, "compiler_arithmetic_adapter") for entry in COMPILER_ARITHMETIC_ENTRIES) +
    tuple((entry, "register_context_adapter") for entry in REGISTER_CONTEXT_ENTRIES) +
    tuple((entry, "stdlib_core_adapter") for entry in STDLIB_CORE_ENTRIES) +
    tuple((entry, "time_runtime_adapter") for entry in TIME_RUNTIME_ENTRIES) +
    tuple((entry, "import_descriptor_adapter") for entry in IMPORT_DESCRIPTOR_ENTRIES) +
    tuple((entry, "native_service_adapter") for entry in NATIVE_SERVICE_ENTRIES) +
    tuple((entry, "engine_initialization_adapter") for entry in ENGINE_INITIALIZATION_ENTRIES) +
    tuple((entry, "utility_object_adapter") for entry in UTILITY_OBJECT_ENTRIES) +
    tuple((entry, "tree_mutation_adapter") for entry in TREE_MUTATION_ENTRIES) +
    tuple((entry, "aggregate_object_adapter") for entry in AGGREGATE_OBJECT_ENTRIES) +
    tuple((entry, "record_group_adapter") for entry in RECORD_GROUP_ENTRIES) +
    tuple((entry, "record_query_adapter") for entry in RECORD_QUERY_ENTRIES) +
    tuple((entry, "record_history_adapter") for entry in RECORD_HISTORY_ENTRIES) +
    tuple((entry, "match_engine_adapter") for entry in MATCH_ENGINE_ENTRIES) +
    tuple((entry, "match_actor_adapter") for entry in MATCH_ACTOR_ENTRIES) +
    tuple((entry, "actor_construction_adapter") for entry in ACTOR_CONSTRUCTION_ENTRIES) +
    tuple((entry, "spatial_role_adapter") for entry in SPATIAL_ROLE_ENTRIES) +
    tuple((entry, "marking_pressure_adapter") for entry in MARKING_PRESSURE_ENTRIES) +
    tuple((entry, "player_decision_adapter") for entry in PLAYER_DECISION_ENTRIES) +
    tuple((entry, "actor_motion_adapter") for entry in ACTOR_MOTION_ENTRIES) +
    tuple((entry, "player_movement_adapter") for entry in PLAYER_MOVEMENT_ENTRIES) +
    tuple((entry, "match_discipline_adapter") for entry in MATCH_DISCIPLINE_ENTRIES) +
    tuple((entry, "match_random_adapter") for entry in MATCH_RANDOM_ENTRIES) +
    tuple((entry, "team_spatial_adapter") for entry in TEAM_SPATIAL_ENTRIES) +
    tuple((entry, "pitch_distance_adapter") for entry in PITCH_DISTANCE_ENTRIES) +
    tuple((entry, "actor_order_adapter") for entry in ACTOR_ORDER_ENTRIES) +
    tuple((entry, "movement_choice_adapter") for entry in MOVEMENT_CHOICE_ENTRIES) +
    tuple((entry, "team_line_adapter") for entry in TEAM_LINE_ENTRIES) +
    tuple((entry, "ball_action_adapter") for entry in BALL_ACTION_ENTRIES) +
    tuple((entry, "ball_contact_adapter") for entry in BALL_CONTACT_ENTRIES) +
    # 16 of its 22 entries lie inside INJURY.CPP, which injury_unit_adapter owns; the other six stay.
    tuple((entry, "actor_attributes_adapter") for entry in ACTOR_ATTRIBUTES_ENTRIES
          if entry not in INJURY_UNIT_ENTRIES) +
    tuple((entry, "awol_records_adapter") for entry in AWOL_RECORDS_ENTRIES) +
    tuple((entry, "contract_query_adapter") for entry in CONTRACT_QUERY_ENTRIES) +
    tuple((entry, "contract_storage_adapter") for entry in CONTRACT_STORAGE_ENTRIES) +
    tuple((entry, "contract_terms_adapter") for entry in CONTRACT_TERMS_ENTRIES) +
    tuple((entry, "contract_review_adapter") for entry in CONTRACT_REVIEW_ENTRIES) +
    tuple((entry, "transfer_offer_adapter") for entry in TRANSFER_OFFER_ENTRIES) +
    tuple((entry, "club_shortlist_storage_adapter") for entry in CLUB_SHORTLIST_STORAGE_ENTRIES) +
    tuple((entry, "shortlist_category_adapter") for entry in SHORTLIST_CATEGORY_ENTRIES) +
    tuple((entry, "shortlist_links_adapter") for entry in SHORTLIST_LINKS_ENTRIES) +
    tuple((entry, "shortlist_recruitment_adapter") for entry in SHORTLIST_RECRUITMENT_ENTRIES) +
    tuple((entry, "shortlist_assessment_adapter") for entry in SHORTLIST_ASSESSMENT_ENTRIES) +
    tuple((entry, "shortlist_quotation_adapter") for entry in SHORTLIST_QUOTATION_ENTRIES) +
    tuple((entry, "shortlist_policy_adapter") for entry in SHORTLIST_POLICY_ENTRIES) +
    tuple((entry, "profile_qualification_adapter") for entry in PROFILE_QUALIFICATION_ENTRIES) +
    tuple((entry, "contract_draft_adapter") for entry in CONTRACT_DRAFT_ENTRIES) +
    tuple((entry, "contract_display_adapter") for entry in CONTRACT_DISPLAY_ENTRIES) +
    tuple((entry, "money_value_adapter") for entry in MONEY_VALUE_ENTRIES) +
    tuple((entry, "money_text_adapter") for entry in MONEY_TEXT_ENTRIES) +
    tuple((entry, "money_configuration_adapter") for entry in MONEY_CONFIGURATION_ENTRIES) +
    tuple((entry, "preferences_actions_adapter") for entry in PREFERENCES_ACTIONS_ENTRIES) +
    tuple((entry, "preferences_screen_adapter") for entry in PREFERENCES_SCREEN_ENTRIES) +
    tuple((entry, "localization_lookup_adapter") for entry in LOCALIZATION_LOOKUP_ENTRIES) +
    tuple((entry, "localization_format_adapter") for entry in LOCALIZATION_FORMAT_ENTRIES) +
    tuple((entry, "localization_catalog_adapter") for entry in LOCALIZATION_CATALOG_ENTRIES) +
    tuple((entry, "range_sampling_adapter") for entry in RANGE_SAMPLING_ENTRIES) +
    tuple((entry, "match_target_adapter") for entry in MATCH_TARGET_ENTRIES) +
    tuple((entry, "match_selection_adapter") for entry in MATCH_SELECTION_ENTRIES) +
    tuple((entry, "match_selection_support_adapter") for entry in MATCH_SELECTION_SUPPORT_ENTRIES) +
    tuple((entry, "actor_encounter_adapter") for entry in ACTOR_ENCOUNTER_ENTRIES) +
    tuple((entry, "match_event_adapter") for entry in MATCH_EVENT_ROUTES) +
    tuple((entry, "actor_flags_adapter") for entry in ACTOR_FLAGS_ENTRIES) +
    tuple((entry, "actor_effects_adapter") for entry in ACTOR_EFFECTS_ENTRIES) +
    tuple((entry, "target_acceptance_adapter") for entry in TARGET_ACCEPTANCE_ENTRIES) +
    tuple((entry, "actor_action_adapter") for entry in ACTOR_ACTION_ENTRIES) +
    tuple((entry, "actor_policy_adapter") for entry in ACTOR_POLICY_ENTRIES))


def require_unique_semantic_replacements(replacements):
    owners = {}
    for entry, owner in replacements:
        if entry in owners:
            raise ValueError(f"Duplicate semantic replacement at {entry:x}: {owners[entry]} and {owner}")
        owners[entry] = owner


require_unique_semantic_replacements(SEMANTIC_REPLACEMENTS)
# The tactics family (native/tactics_routines*.inc) takes its routines over
# from the builder owners that had them (0x10113e10 from match_target).
# Generation uses OWNER_REPLACEMENTS; SEMANTIC_REPLACEMENTS stays the older
# families' list that their audits pin.
# MAIN.CPP (native/main_program_routines.inc) likewise takes native_service's
# Apple-event facade 0x10770a80 over. PLAYER_STATS.CPP
# (native/player_stats_routines.inc) had no older owner. SHORTLIST_MANAGER.CPP
# (native/shortlist_manager_routines.inc) takes every routine of its module
# over from the shortlist families' builder owners, which leave production.
OWNER_REPLACEMENTS = (tuple((entry, module) for entry, module in SEMANTIC_REPLACEMENTS
                            if entry not in TACTICS_ENTRIES and entry not in MAIN_PROGRAM_ENTRIES
                            and entry not in PLAYER_STATS_ENTRIES and entry not in SHORTLIST_MANAGER_ENTRIES
                            and entry not in CONTRACT_MANAGER_ENTRIES and entry not in SCREEN_MANAGER_ENTRIES
                            and entry not in DISPLAY_ENTRIES
                            and entry not in MATCH_PL_ENTRIES and entry not in CASH_ENTRIES
                            and entry not in SIPRINT_ENTRIES and entry not in AWOL_ENTRIES and entry not in DATABASE_ENTRIES
                            and entry not in MATCH_MAN_ENTRIES and entry not in MANAGER_MANAGER_ENTRIES
                            and entry not in DISCIPLINE_ENTRIES and entry not in MATCH_OFFICIAL_HOOKED
                            and entry not in MATCH_ENG_ENTRIES and entry not in TRANSFER_MANAGER_ENTRIES
                            and entry not in STAFF_CONTRACTS_ENTRIES) +
                      tuple((entry, "staff_contracts_adapter") for entry in STAFF_CONTRACTS_ENTRIES) +
                      tuple((entry, "simulated_stats_adapter") for entry in SIMULATED_STATS_ENTRIES) +
                      tuple((entry, "match_day_driver") for entry in MATCH_DAY_DRIVER_ENTRIES) +
                      tuple((entry, "por_second_adapter") for entry in POR_SECOND_ENTRIES) +
                      tuple((entry, "ger_first_adapter") for entry in GER_FIRST_ENTRIES) +
                      tuple((entry, "african_nations_adapter") for entry in AFRICAN_NATIONS_ENTRIES) +
                      tuple((entry, "bra_nat_second_adapter") for entry in BRA_NAT_SECOND_ENTRIES) +
                      tuple((entry, "rb_greece_adapter") for entry in RB_GREECE_ENTRIES) +
                      tuple((entry, "hall_of_fame_adapter") for entry in HALL_OF_FAME_ENTRIES) +
                      tuple((entry, "national_teams_adapter") for entry in NATIONAL_TEAMS_ENTRIES) +
                      tuple((entry, "transfer_manager_adapter") for entry in TRANSFER_MANAGER_ENTRIES) +
                      tuple((entry, "tactics_adapter") for entry in TACTICS_ENTRIES) +
                      tuple((entry, "main_program_adapter") for entry in MAIN_PROGRAM_ENTRIES) +
                      tuple((entry, "player_stats_adapter") for entry in PLAYER_STATS_ENTRIES) +
                      tuple((entry, "shortlist_manager_adapter") for entry in SHORTLIST_MANAGER_ENTRIES) +
                      tuple((entry, "club_history_adapter") for entry in CLUB_HISTORY_ENTRIES) +
                      tuple((entry, "club_records_adapter") for entry in CLUB_RECORDS_ENTRIES) +
                      tuple((entry, "match_pl_adapter") for entry in MATCH_PL_ENTRIES) +
                      tuple((entry, "match_eng_adapter") for entry in MATCH_ENG_ENTRIES) +
                      tuple((entry, "qsort4x_adapter") for entry in QSORT4X_ENTRIES) +
                      tuple((entry, "date_adapter") for entry in DATE_ENTRIES) +
                      tuple((entry, "game_config_adapter") for entry in GAME_CONFIG_ENTRIES) +
                      tuple((entry, "ruling_bodies_adapter") for entry in RULING_BODIES_ENTRIES) +
                      tuple((entry, "transfer_offer_unit_adapter") for entry in TRANSFER_OFFER_UNIT_ENTRIES) +
                      tuple((entry, "injury_unit_adapter") for entry in INJURY_UNIT_ENTRIES) +
                      tuple((entry, "finance_adapter") for entry in FINANCE_ENTRIES) +
                      tuple((entry, "human_manager_adapter") for entry in HUMAN_MANAGER_ENTRIES) +
                      tuple((entry, "fog_of_war_adapter") for entry in FOG_OF_WAR_ENTRIES) +
                      tuple((entry, "comp_adapter") for entry in COMP_ENTRIES) +
                      tuple((entry, "league_base_adapter") for entry in LEAGUE_BASE_ENTRIES) +
                      tuple((entry, "cup_base_adapter") for entry in CUP_BASE_ENTRIES) +
                      tuple((entry, "comp_util_adapter") for entry in COMP_UTIL_HOOKED) +
                      tuple((entry, "player_regen_adapter") for entry in PLAYER_REGEN_HOOKED) +
                      tuple((entry, "game_unit_adapter") for entry in GAME_UNIT_HOOKED) +
                      tuple((entry, "font_engine_adapter") for entry in FONT_ENGINE_HOOKED) +
                      tuple((entry, "font_cpp_adapter") for entry in FONT_CPP_HOOKED) +
                      tuple((entry, "graph_carbon_adapter") for entry in GRAPH_CARBON_HOOKED) +
                      tuple((entry, "assertion_adapter") for entry in ASSERTION_HOOKED) +
                      tuple((entry, "league_engine_adapter") for entry in LEAGUE_ENGINE_HOOKED) +
                      tuple((entry, "cup_engine_adapter") for entry in CUP_ENGINE_HOOKED) +
                      tuple((entry, "match_official_adapter") for entry in MATCH_OFFICIAL_HOOKED) +
                      tuple((entry, "match_stats_adapter") for entry in MATCH_STATS_HOOKED) +
                      tuple((entry, "weather_adapter") for entry in WEATHER_HOOKED) +
                      tuple((entry, "comp_stats_adapter") for entry in COMP_STATS_HOOKED) +
                      tuple((entry, "fix_man_adapter") for entry in FIX_MAN_HOOKED) +
                      tuple((entry, "display_adapter") for entry in DISPLAY_ENTRIES) +
                      tuple((entry, "bra_reg_central_adapter") for entry in BRA_REG_CENTRAL_ENTRIES) +
                      tuple((entry, "bra_reg_parana_adapter") for entry in BRA_REG_PARANA_ENTRIES) +
                      tuple((entry, "bra_reg_gaucho_adapter") for entry in BRA_REG_GAUCHO_ENTRIES) +
                      tuple((entry, "european_cup_adapter") for entry in EUROPEAN_CUP_ENTRIES) +
                      tuple((entry, "media_adapter") for entry in MEDIA_ENTRIES) +
                      tuple((entry, "utils_adapter") for entry in UTILS_HOOKED_ENTRIES) +
                      tuple((entry, "file_screens_adapter") for entry in FILE_SCREENS_ENTRIES) +
                      tuple((entry, "inter_amer_cup_adapter") for entry in INTER_AMER_CUP_ENTRIES) +
                      tuple((entry, "euro_champ_qual_adapter") for entry in EURO_CHAMP_QUAL_ENTRIES) +
                      tuple((entry, "pol_cup_adapter") for entry in POL_CUP_ENTRIES) +
                      tuple((entry, "dispute_adapter") for entry in DISPUTE_ENTRIES) +
                      tuple((entry, "award_manager_adapter") for entry in AWARD_MANAGER_ENTRIES) +
                      tuple((entry, "award_shortlist_adapter") for entry in AWARD_SHORTLIST_ENTRIES) +
                      tuple((entry, "siprint_adapter") for entry in SIPRINT_ENTRIES) +
                      tuple((entry, "database_adapter") for entry in DATABASE_ENTRIES) +
                      tuple((entry, "match_man_adapter") for entry in MATCH_MAN_ENTRIES) +
                      tuple((entry, "manager_manager_adapter") for entry in MANAGER_MANAGER_ENTRIES) +
                      tuple((entry, "discipline_adapter") for entry in DISCIPLINE_ENTRIES) +
                      tuple((entry, "cup_stage_adapter") for entry in CUP_STAGE_ENTRIES) +
                      tuple((entry, "db_files_adapter") for entry in DB_FILES_ENTRIES) +
                      tuple((entry, "international_awards_adapter") for entry in INTERNATIONAL_AWARDS_ENTRIES) +
                      tuple((entry, "nation_awards_adapter") for entry in NATION_AWARDS_ENTRIES) +
                      tuple((entry, "fifa_rankings_adapter") for entry in FIFA_RANKINGS_ENTRIES) +
                      tuple((entry, "cash_adapter") for entry in CASH_ENTRIES) +
                      tuple((entry, "awol_adapter") for entry in AWOL_ENTRIES) +
                      tuple((entry, "transfer_screens_adapter") for entry in TRANSFER_SCREENS_ENTRIES) +
                      tuple((entry, "oceania_nations_adapter") for entry in OCEANIA_NATIONS_ENTRIES) +
                      tuple((entry, "news_adapter") for entry in NEWS_ENTRIES) +
                      tuple((entry, "news_screens_adapter") for entry in NEWS_SCREENS_ENTRIES) +
                      tuple((entry, "contract_screens_adapter") for entry in CONTRACT_SCREENS_ENTRIES) +
                      tuple((entry, "screen_manager_adapter") for entry in SCREEN_MANAGER_ENTRIES) +
                      tuple((entry, "contract_manager_adapter") for entry in CONTRACT_MANAGER_ENTRIES) +
                      production_routes.adapter_owners())
require_unique_semantic_replacements(OWNER_REPLACEMENTS)
SEMANTIC_OWNERS = dict(OWNER_REPLACEMENTS)
# Entries whose older owner's hook the tactics hook replaces.
TACTICS_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in TACTICS_ENTRIES)
MAIN_PROGRAM_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in MAIN_PROGRAM_ENTRIES)
PLAYER_STATS_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in PLAYER_STATS_ENTRIES)
SHORTLIST_MANAGER_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in SHORTLIST_MANAGER_ENTRIES)
SCREEN_MANAGER_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in SCREEN_MANAGER_ENTRIES)
# DISPLAY.CPP takes the display table's constructor/destructor over from aggregate_object and its static
# initializer from engine_initialization.
DISPLAY_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in DISPLAY_ENTRIES)
CONTRACT_MANAGER_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in CONTRACT_MANAGER_ENTRIES)
MATCH_PL_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in MATCH_PL_ENTRIES)
MATCH_ENG_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in MATCH_ENG_ENTRIES)
# MATCH_OFFICIAL.CPP takes the three discipline routines (0x1021bec0, 0x10221e00, 0x10223100) over from match_discipline's builder owners.
MATCH_OFFICIAL_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in MATCH_OFFICIAL_HOOKED)
SIPRINT_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in SIPRINT_ENTRIES)
DATABASE_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in DATABASE_ENTRIES)
# MATCH_MAN.CPP takes 0x1020e8f0 over from actor_construction's builder.
MATCH_MAN_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in MATCH_MAN_ENTRIES)
MANAGER_MANAGER_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in MANAGER_MANAGER_ENTRIES)
DISCIPLINE_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in DISCIPLINE_ENTRIES)
CASH_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in CASH_ENTRIES)
AWOL_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in AWOL_ENTRIES)
TRANSFER_MANAGER_TAKEOVERS = frozenset(entry for entry, _ in SEMANTIC_REPLACEMENTS if entry in TRANSFER_MANAGER_ENTRIES)
CPP_LEAVES = frozenset(TACTICS_LEAVES) | frozenset(MATCH_ENG_LEAVES)


def integer(value):
    return int(value, 0)


def constant(value):
    return f"UINT64_C({value})"


def read(node):
    space, offset, size = node
    offset = int(offset)
    if size == 16:
        access = {'register': 'read_vector_register', 'unique': 'read_vector_temporary',
                  'ram': 'memory.read_vector'}.get(space)
        if access is None:
            raise ValueError(f'Unsupported vector value space: {node}')
        return f's.{access}({offset})'
    if size not in (1, 2, 4, 8):
        raise ValueError(f"Unsupported value width: {node}")
    if space == "const":
        return constant(offset & ((1 << (size * 8)) - 1))
    access = {"register": "r", "unique": "u", "ram": "memory.read"}.get(space)
    if not access:
        raise ValueError(f"Unsupported value space: {node}")
    return f"s.{access}<{size}>({offset})"


def write(node, value):
    space, offset, size = node
    if size == 16:
        access = {'register': 'write_vector_register', 'unique': 'write_vector_temporary',
                  'ram': 'memory.write_vector'}.get(space)
        if access is None:
            raise ValueError(f'Unsupported vector output space: {node}')
        return f's.{access}({int(offset)}, {value});'
    if size not in (1, 2, 4, 8):
        raise ValueError(f"Unsupported output width: {node}")
    access = {"register": "wr", "unique": "wu", "ram": "memory.write"}.get(space)
    if not access:
        raise ValueError(f"Unsupported output space: {node}")
    return f"s.{access}<{size}>({int(offset)}, {value});"


def transfer(address, page, selected):
    if (page is None or address >> 12 == page) and address in selected:
        return f"goto i_{address:x};"
    return f"s.pc = 0x{address:x}; return true;"


FUSED_MNEMONICS = {"fmadd": "FLOAT_FUSED_ADD", "fmsub": "FLOAT_FUSED_SUB",
                   "fnmadd": "FLOAT_FUSED_ADD", "fnmsub": "FLOAT_FUSED_SUB"}
FUSED_OPERATIONS = {f"{name}{suffix}" for name in set(FUSED_MNEMONICS.values()) for suffix in ("", "_SINGLE")}


def fused_mnemonic(item):
    """(base mnemonic, single precision) for a multiply-add, else None."""
    mnemonic = item["assembly"].split()[0].rstrip(".")
    single = mnemonic.endswith("s") and mnemonic[:-1] in FUSED_MNEMONICS
    base = mnemonic[:-1] if single else mnemonic
    return (base, single) if base in FUSED_MNEMONICS else None


def fused_site_kind(item):
    """FusedKind bits (native/fused_multiply_add.hpp) for a multiply-add, else None."""
    fused = fused_mnemonic(item)
    if fused is None: return None
    base, single = fused
    return ("sub" in base) | (base.startswith("fn") << 1) | (single << 2)


def render_fused_sites(sites):
    sites = sorted(set(sites))
    rows = ",".join(f"{{0x{address:x},{kind}}}" for address, kind in sites) or "{0,0}"
    return ('#include "fused_multiply_add.hpp"\nnamespace cm::aot {\n'
            f"const FusedSite fused_sites[] = {{{rows}}};\n"
            f"const std::size_t fused_site_count = {len(sites)};\n}}\n")


def fused_multiply_add_ops(item):
    """Replace Ghidra's rounded product + add/sub with one fused operation.

    PowerPC multiply-add rounds once; Ghidra exports a FLOAT_MULT into a
    unique temporary followed by FLOAT_ADD/FLOAT_SUB. The product stays for
    any flag computation that reads it; only the sum changes.
    """
    fused = fused_mnemonic(item)
    if fused is None:
        return item["ops"]
    base, single = fused
    mnemonic = item["assembly"].split()[0]
    ops = [list(op) for op in item["ops"]]
    products = [i for i, op in enumerate(ops) if op[0] == "FLOAT_MULT"]
    sums = [i for i, op in enumerate(ops) if op[0] in ("FLOAT_ADD", "FLOAT_SUB")]
    expected = "FLOAT_SUB" if FUSED_MNEMONICS[base].endswith("SUB") else "FLOAT_ADD"
    if len(products) != 1 or len(sums) != 1 or sums[0] != products[0] + 1 or \
       ops[products[0]][1][0] != "unique" or ops[sums[0]][0] != expected or \
       ops[sums[0]][2] != ops[products[0]][1]:
        raise ValueError(f"Unrecognized {mnemonic} export at {item['address']:x}")
    product, total = ops[products[0]], ops[sums[0]]
    ops[sums[0]] = [FUSED_MNEMONICS[base] + ("_SINGLE" if single else ""), total[1], product[2], product[3], total[3]]
    return ops


def operation(op, address, index, page, selected, op_count, read_node=read, write_node=write, userops=None,
              expiry_stack_offset=None):
    name, output, *inputs = op
    if name == "CALLOTHER":
        vector = lower_vector_intrinsic(op, userops, read_node, write_node)
        if vector is not None:
            return vector
        return 'throw std::runtime_error("Unimplemented original intrinsic at ' + hex(address) + '");'
    if any(node is not None and node[2] == 16 for node in (output, *inputs)) \
            and name not in ('LOAD', 'STORE', 'COPY'):
        raise ValueError(f'Unsupported vector operation: {name}')
    if name in ("BRANCH", "CALL", "CBRANCH"):
        dest = inputs[0]
        if dest[0] == "const":
            offset = int(dest[1]) & ((1 << (8 * dest[2])) - 1)
            if offset >= 1 << (8 * dest[2] - 1):
                offset -= 1 << (8 * dest[2])
            target = index + offset
            if not 0 <= target <= op_count:
                raise ValueError(f"P-code branch outside instruction at {address:x}")
            jump = f"goto op_{address:x}_{target};"
        elif dest[0] == "ram":
            jump = transfer(int(dest[1]), page, selected)
        else:
            raise ValueError(f"Unexpected branch space: {dest}")
        if name == "CBRANCH":
            return f"if ({read_node(inputs[1])} != 0) {{ {jump} }}"
        return jump
    if name in ("BRANCHIND", "CALLIND", "RETURN"):
        return f"s.pc = std::uint32_t({read_node(inputs[0])}); return true;"
    if name in ("LOAD", "STORE"):
        if inputs[0] != ["const", "417", 8]:
            raise ValueError(f"Unexpected memory address space: {inputs[0]}")
        if name == "LOAD":
            if output[2] == 16:
                return write_node(output, f's.memory.read_vector({read_node(inputs[1])})')
            size = output[2]
            value = f"s.memory.read<{size}>({read_node(inputs[1])})"
            if expiry_stack_offset is not None:
                value = f"(expiry_scratch ? read_be<{size}>(expiry_scratch + {expiry_stack_offset}) : {value})"
            return write_node(output, value)
        if inputs[2][2] == 16:
            return f's.memory.write_vector({read_node(inputs[1])}, {read_node(inputs[2])});'
        size, value = inputs[2][2], read_node(inputs[2])
        store = f"s.memory.write<{size}>({read_node(inputs[1])}, {value});"
        if expiry_stack_offset is not None:
            store = f"if (expiry_scratch) write_be<{size}>(expiry_scratch + {expiry_stack_offset}, {value}); else {store}"
        return store

    args = [read_node(n) for n in inputs]
    a = args[0] if args else None
    b = args[1] if len(args) > 1 else None
    n = inputs[0][2] if inputs else None
    binary = {
        "INT_ADD": "+", "INT_SUB": "-", "INT_MULT": "*", "INT_AND": "&",
        "INT_OR": "|", "INT_XOR": "^", "INT_EQUAL": "==", "INT_NOTEQUAL": "!=",
        "INT_LESS": "<", "INT_LESSEQUAL": "<=", "BOOL_AND": "&&", "BOOL_OR": "||",
    }
    helpers = {"INT_LEFT": "shift_left", "INT_RIGHT": "shift_right",
               "INT_SRIGHT": "shift_signed", "INT_CARRY": "carry", "INT_SDIV": "divide_signed"}
    if name in binary:
        value = f"({a} {binary[name]} {b})"
    elif name in helpers:
        value = f"{helpers[name]}<{n}>({a}, {b})"
    elif name in ("COPY", "INT_ZEXT"):
        value = a
    elif name == "INT_SEXT":
        value = f"std::uint64_t(signed_value<{n}>({a}))"
    elif name == "INT_SLESS":
        value = f"(signed_value<{n}>({a}) < signed_value<{n}>({b}))"
    elif name == "INT_NEGATE":
        value = f"~{a}"
    elif name == "INT_2COMP":
        value = f"(UINT64_C(0) - {a})"
    elif name == "BOOL_NEGATE":
        value = f"({a} == 0)"
    elif name == "LZCOUNT":
        value = f"leading_zeros<{n}>({a})"
    elif name == "INT_DIV":
        value = f"divide_unsigned({a}, {b})"
    elif name == "SUBPIECE":
        value = f"shift_right<{n}>({a}, {b} * 8)"
    elif name.startswith("FLOAT") or name == "TRUNC":
        fa = f"float_value<{n}>({a})"
        fb = f"float_value<{inputs[1][2]}>({b})" if b else None
        math_op = {"FLOAT_ADD": "+", "FLOAT_SUB": "-", "FLOAT_MULT": "*", "FLOAT_DIV": "/"}
        if name in math_op:
            value = f"float_bits<{output[2]}>({fa} {math_op[name]} {fb})"
        elif name in ("FLOAT_EQUAL", "FLOAT_LESS"):
            value = f"({fa} {'==' if name == 'FLOAT_EQUAL' else '<'} {fb})"
        elif name == "FLOAT_NAN":
            value = f"std::isnan({fa})"
        elif name == "FLOAT2FLOAT":
            value = f"float_bits<{output[2]}>({fa})"
        elif name == "FLOAT_ABS":
            value = f"float_bits<{output[2]}>(std::abs({fa}))"
        elif name == "FLOAT_NEG":
            value = f"float_bits<{output[2]}>(-{fa})"
        elif name == "TRUNC":
            value = f"float_truncate<{output[2]}>({fa})"
        elif name in FUSED_OPERATIONS:
            if output[2] != 8 or any(node[2] != 8 for node in inputs):
                raise ValueError(f"Unexpected fused multiply-add width at {address:x}")
            helper = "fused_multiply_add_single" if name.endswith("_SINGLE") else "fused_multiply_add"
            value = f"{helper}({a}, {b}, {args[2]}, {'true' if '_SUB' in name else 'false'})"
        else:
            raise ValueError(f"Unsupported floating operation: {name}")
    else:
        raise ValueError(f"Unsupported operation: {name}")
    return write_node(output, value)


def zero_divisor_quotient_unused(lookup, address, blocked=frozenset()):
    """True when a divw's quotient cannot matter if its divisor is zero.

    PowerPC divw does not trap on a zero divisor; the quotient is undefined.
    The game's modulo idiom multiplies that quotient by the same divisor
    (mullw, giving 0 whatever the quotient) and overwrites it before any other
    read. Prove that on every path: the only reads of the quotient register
    are such multiplies while the divisor is unchanged, until a full
    overwrite. Calls, returns, indirect flow, userops, cycles, record forms,
    partial accesses and `blocked` addresses (watched by host code, owner
    entries, special lowerings) are not proofs. `lookup` maps an address to
    its export record, or None outside the known code.
    """
    item = lookup(address)
    if item is None or address in blocked or len(item["ops"]) != 1 or item["ops"][0][0] != "INT_SDIV":
        return False
    _, quotient, _, divisor = item["ops"][0]
    if any(node[0] != "register" or node[2] != 4 for node in (quotient, divisor)) or quotient == divisor:
        return False

    def overlaps(node, register):
        return node is not None and node[0] == "register" and \
            int(node[1]) < int(register[1]) + register[2] and int(register[1]) < int(node[1]) + node[2]

    proven = set()

    def visit(at, path, divisor_intact):
        # Memoize by the divisor state on entry: the same address can be
        # reached with the divisor intact on one path and changed on another.
        entry = divisor_intact
        if (at, entry) in proven:
            return True
        item = lookup(at)
        if item is None or at in blocked or at in path or len(path) >= 128:
            return False
        for name, output, *inputs in item["ops"]:
            if name == "CALLOTHER":
                return False
            if any(overlaps(node, quotient) for node in inputs):
                if not (divisor_intact and name == "INT_MULT" and sorted(map(tuple, inputs)) ==
                        sorted([tuple(quotient), tuple(divisor)])):
                    return False
            if overlaps(output, divisor):
                divisor_intact = False
            if overlaps(output, quotient):
                if output != quotient:
                    return False
                proven.add((at, entry))
                return True
        if item["flow"] not in ("FALL_THROUGH", "CONDITIONAL_JUMP", "UNCONDITIONAL_JUMP"):
            return False
        targets = list(item.get("flows", []))
        if item["flow"] != "UNCONDITIONAL_JUMP":
            targets.append(item.get("fallthrough"))
        if not targets or None in targets or \
                not all(visit(target, path | {at}, divisor_intact) for target in targets):
            return False
        proven.add((at, entry))
        return True

    return visit(item["fallthrough"], {address}, True) if item.get("fallthrough") else False


def render_divisions(divisions):
    """quotient_free_division: lets rewritten owners continue past a zero
    divisor at exactly the divw sites generated pages do."""
    values = sorted(divisions)
    rows = [", ".join(f"0x{a:x}" for a in values[i:i + 8]) for i in range(0, len(values), 8)]
    return "\n".join([
        '#include "aot_runtime.hpp"', "#include <algorithm>", "#include <array>", "namespace cm::aot {",
        "namespace {", f"constexpr std::array<std::uint32_t, {len(values)}> quotient_free{{",
        ",\n".join(rows), "};", "}",
        "bool quotient_free_division(std::uint32_t address) {",
        "return std::binary_search(quotient_free.begin(), quotient_free.end(), address);", "}", "}", ""])


def render_watched_routines(call_targets, watched=None):
    """routine_watches_pc: owner entries whose routine may hold an instruction
    that the game's host code (not the checks, which run with an instruction
    budget) watches by exact PC. Builder owners of these routines keep the PC
    exact at every instruction (SemanticGuestCall); others count in batches.
    The export has no routine bounds, so for each watched instruction this
    marks the nearest `bl` target and the nearest owner entry before it, and
    every owner entry between the two."""
    watched = observed_instructions(checks=False) if watched is None else watched
    starts = sorted(call_targets)
    owners = sorted({entry for entry, _ in OWNER_REPLACEMENTS})
    marked = set()
    for address in watched:
        start = bisect.bisect_right(starts, address)
        low = starts[start - 1] if start else 0
        if start:
            marked.add(low)
        if (owner := bisect.bisect_right(owners, address)):
            marked.update(owners[min(bisect.bisect_left(owners, low), owner - 1):owner])
    entries = sorted(marked)
    rows = [", ".join(f"0x{a:x}" for a in entries[i:i + 8]) for i in range(0, len(entries), 8)]
    return "\n".join([
        '#include "aot_runtime.hpp"', "#include <algorithm>", "#include <array>", "namespace cm::aot {",
        "namespace {", f"constexpr std::array<std::uint32_t, {len(entries)}> watched{{",
        ",\n".join(rows), "};", "}",
        "bool routine_watches_pc(std::uint32_t entry) {",
        "return std::binary_search(watched.begin(), watched.end(), entry);", "}", "}", ""])


@functools.cache
def program_quotient_free_divisions():
    """The whole-program proof from the current export, for callers that
    compile only part of a page (equivalence references); None without it."""
    path = Path(__file__).resolve().parent.parent / ".local/current/export/instructions.sqlite"
    if not path.is_file():
        return None
    with closing(sqlite3.connect(f"file:{path}?mode=ro", uri=True)) as db:
        return quotient_free_divisions(db)


# 0x101b1620 searches a list for an element whose word at +8 equals *key,
# calling the list iterator 0x10738e00 for each element; native/list_search.cpp
# runs both as C++. Pin every audited instruction (assembly, flow and P-code).
LIST_SEARCH_ENTRY = 0x101b1620
LIST_SEARCH_DIGEST = "0b4607be6c5ce2595a0dc7f02c72ef5507c67f74ad743cbc8c2516777e00ee6b"


def list_search_digest(lookup):
    records = []
    for low, high in ((0x101b1620, 0x101b1718), (0x10738e00, 0x10738e24)):
        for address in range(low, high + 4, 4):
            item = lookup(address)
            if item is not None:
                records.append([address, item["assembly"], item["flow"], item.get("flows", []),
                                item.get("fallthrough"), item["ops"]])
    return hashlib.sha256(json.dumps(records, sort_keys=True).encode()).hexdigest()


def require_list_search(db):
    def lookup(address):
        row = db.execute("SELECT body FROM instructions WHERE address = ?", (address,)).fetchone()
        return json.loads(row[0]) if row else None
    if list_search_digest(lookup) != LIST_SEARCH_DIGEST:
        raise ValueError("List search 0x101b1620 / iterator 0x10738e00 no longer match native/list_search.cpp")


# Production pages call these C++ owners in place (DirectOwnerCalls): `bl X`
# runs the owner's hook at once and continues at the return address, instead
# of returning to the dispatcher twice. Only entries whose single hook is the
# standard `try_modern_<family>(s, X)` qualify, which DirectOwnerCalls checks
# once every page exists; when the owner declines, the dispatcher runs X as
# before and the hook is asked again there. Counted declines need a selector
# that leaves counters and one-shot resumes for the destination page.
NONSTANDARD_OWNER_MODULES = frozenset({"register_context_adapter", "cpp_object_storage_adapter",
                                       "compiler_arithmetic_adapter", "aggregate_object_adapter",
                                       "runtime_lifecycle_adapter"})
GUARDED_LIBRARIES = frozenset({"allocator", "floating_input", "formatted_output", "stream_buffer", "stream_io"})

# Some checks intercept a symbolic target or a table of entries, invisible
# to the literal PC scan. Let the dispatcher ask them before the owner.
PROBED_OWNER_FAMILIES = frozenset({"zipdir", "record_list", "virtual_staff", "squad_manager", "key_nation", "fixture_filter", "ruling_body", "record_utils", "linked_text"})


def in_place_call(entry, family):
    if family not in GUARDED_LIBRARIES:
        return f"try_modern_{family}(s, 0x{entry:x})"
    override = "" if family == "floating_input" else f", s.{family}_entry_original"
    return (f"try_library_owner<0x{entry:x}, {family}_entries, try_modern_{family}>("
            f"s, s.{family}_original, s.{family}_original_resume{override})")


@functools.cache
def owners_counting_declines(native=Path(__file__).resolve().parent.parent / "native"):
    return generation_freshness.counting_declines(native)


@functools.cache
def direct_owner_entries():
    """Owner entry -> family, for owners generated code may call in place."""
    return owner_entries_in_place(frozenset(observed_instructions(checks=True)))


@functools.cache
def owner_entries_in_place(watched=frozenset()):
    """Owner entry -> family for every standard owner outside `watched` and
    the special entries below: direct_owner_entries excludes what checks
    watch; CPP_IN_PLACE_WATCHED must pass with only host-watched PCs excluded."""
    counts = defaultdict(int)
    for entry, _ in OWNER_REPLACEMENTS:
        counts[entry] += 1
    # PROFILE_BOUNDARIES: an owner entry that carries a profiling marker keeps its page's entry (marker, then the hook), so an
    # in-place call would skip the marker; the owner's C++ emits the markers inside its body itself (graph_carbon_text_panel.cpp).
    other = (set(SPECIAL_LOWERINGS) | set(NATIVE_RECORD_FIELDS) | {NATIVE_SORT8_ENTRY} | set(NATIVE_DRAWING_BOUNDARIES) |
             set(PROFILE_BOUNDARIES) | set(CALENDAR_ADAPTER_ENTRIES) | set(RNG_CORE_ENTRIES) |
             set(CAPTURE_OBSERVATIONS) | {LIST_SEARCH_ENTRY, 0x101195e8, 0x10779ed8, 0x1071a828} | set(watched) |
             set(HOLIDAY_RETURN_HOOKS) |  # an entry that carries a host hook (0x1011b330's slot hook) keeps its page's entry: an in-place call would skip it
             set(MATCH_SPEED_HUMAN_ENTRIES))  # the native speed wraps their hook, so no in-place call
    return {entry: module.removesuffix("_adapter") for entry, module in OWNER_REPLACEMENTS
            if module.endswith("_adapter") and module not in NONSTANDARD_OWNER_MODULES and counts[entry] == 1
            and entry not in other and entry >> 12 not in TURBO_PAGES
            and module.removesuffix("_adapter") not in owners_counting_declines() - GUARDED_LIBRARIES}


# Owners kept off direct_owner_entries only because checks compare the PC with
# them. C++ callers may still enter them in place (run_owner_in_place) when no
# check instrumentation is active: a C++ caller's guest call already runs in a
# nested dispatcher that stops only at its own return address, so a check
# stopping at the PC never saw these calls. Production pages keep the
# dispatcher for them. Host code must not watch them (generation fails).
CPP_IN_PLACE_WATCHED = frozenset({
    0x10191cd0,  # database season and Inter-American Cup checks stop before the competition constructors
    0x10738d10,  # DISPUTE checks the boundary before a null-list append
    0x10082f20, 0x10082f90,  # CONTRACT_MANAGER's primary and club contract queries
    0x107475b0, 0x10747900, 0x10747a80, 0x10747cc0, 0x10748150, 0x107485f0,  # ZIPDIR file checks
})


def records_owner_hooks(address):
    return address in direct_owner_entries() or address in CPP_IN_PLACE_WATCHED


def standard_owner_hook(entry, family):
    return f"if (try_modern_{family}(s, 0x{entry:x})) return true;"


def direct_owner_table(entry_hooks, page_text):
    """Entry -> family for run_owner_in_place (native/owner_in_place.hpp): the
    owners production pages call in place, plus CPP_IN_PLACE_WATCHED, whose
    generated entry holds exactly the standard hook and which the dispatch
    switch enters with a plain goto, so C++ that runs the hook directly does
    what the entry's page would do before its first instruction. Block
    accounting charges a step on the case line of an instruction that starts
    no run; such entries are returned separately, left out of the table.
    Leaves may be listed: run_owner_until tries run_leaf first, as run_until
    does, so a leaf run_leaf takes still runs its generated body; C++ leaves it
    leaves alone reach their hook, as on the page."""
    owners, charged, pages = {}, [], {}
    for entry, hooks in entry_hooks.items():
        match = OWNER_HOOK.fullmatch(hooks[0]) if len(hooks) == 1 else None
        if not match or hooks[0] != standard_owner_hook(entry, match.group(1)):
            continue
        if match.group(1) in owners_counting_declines() - GUARDED_LIBRARIES:
            continue
        if entry >> 12 not in pages:
            pages[entry >> 12] = page_text(entry >> 12)
        if f"case 0x{entry:x}: goto i_{entry:x};" in pages[entry >> 12]:
            owners[entry] = match.group(1)
        else:
            charged.append(entry)
    return owners, charged


def require_watched_in_place(in_place, generated, host_watched):
    """CPP_IN_PLACE_WATCHED's rules: each entry meets every in-place owner rule
    except the check-watched exclusion, host code never compares the PC with
    it, and each one this run generated (`generated`) is in the table."""
    if watched_by_host := CPP_IN_PLACE_WATCHED & set(host_watched):
        raise ValueError(f"Host code compares the PC with in-place C++ owner entries: {sorted(hex(a) for a in watched_by_host)}")
    if unqualified := CPP_IN_PLACE_WATCHED - set(owner_entries_in_place(frozenset(host_watched))):
        raise ValueError(f"In-place C++ owner entries break an in-place owner rule: {sorted(hex(a) for a in unqualified)}")
    if lost := (CPP_IN_PLACE_WATCHED & set(generated)) - set(in_place):
        raise ValueError(f"In-place C++ owner calls lost a watched entry: {sorted(hex(a) for a in lost)}")


def render_direct_owners(owners):
    code = ['#include "owner_in_place.hpp"']
    if GUARDED_LIBRARIES.intersection(owners.values()):
        code.append('#include "compat/runtime/library_owner.hpp"')
    code += [f'#include "{family}_adapter.hpp"' for family in sorted(set(owners.values()))]
    # The full table is too sparse for one jump table. Select a
    # 512-byte region, then test the complete PC even for a singleton.
    # Holes and unknown regions both fall back without touching State.
    shift = 9
    code += ["namespace cm::aot {", "bool run_owner_in_place(State& s, std::uint32_t entry) {",
             f"switch (entry >> {shift}) {{"]
    for region, entries in groupby(sorted(owners), key=lambda pc: pc >> shift):
        code.append(f"case {region}: switch (entry) {{")
        code += [f"case 0x{pc:x}: return {in_place_call(pc, owners[pc])};" for pc in entries]
        code += ["default: return false;", "}"]
    code += ["default: return false;", "}", "}", "}", ""]
    return "\n".join(code)


def plain_direct_call(item):
    """The callee of a plain `bl`: save the TOC, link to the next instruction, call."""
    if item.get("flow") != "UNCONDITIONAL_CALL" or not item.get("flows"):
        return None
    callee = item["flows"][0]
    plain = [["COPY", ["register", "2440", 4], ["register", "8", 4]],
             ["COPY", ["register", "4128", 4], ["const", str(item["address"] + item["size"]), 4]],
             ["CALL", None, ["ram", str(callee), 4]]]
    return callee if item["ops"] == plain else None


class DirectOwnerCalls:
    """Owners that production pages call in place, and the hooks generation
    put at each owner entry."""
    def __init__(self):
        self.called, self.entry_hooks = {}, {}

    def require_standard(self):
        """Fails if a callee's entry lost its single standard hook."""
        for callee, family in sorted(self.called.items()):
            if self.entry_hooks.get(callee) != [standard_owner_hook(callee, family)]:
                raise ValueError(f"In-place owner call to {callee:x} needs exactly the standard {family} hook there")


# Owner families that are instruction-level builder transcriptions and run
# slower than the generated code they replace. Production pages run the
# generated code for them (identical results: it is the reference); the
# owners stay, with their equivalence checks, as specifications for real C++
# rewrites. Measured on the 26-country day capture, 2026-10-23.
# The builder families wholly inside SHORTLIST_MANAGER.CPP, whose routines
# shortlist_manager_adapter now runs (their audits and checks stay).
SHORTLIST_MANAGER_FAMILIES = ("club_shortlist_storage", "shortlist_category", "shortlist_links", "shortlist_recruitment")
GENERATED_FASTER_FAMILIES = (
    "actor_attributes", "contract_terms", "shortlist_assessment", "shortlist_policy", "transfer_offer",
    # Match play, measured on the 26-country week (2026-10-23): the actor
    # families 255 -> 247 s, the others 255 -> 238 s in original mode.
    "actor_action", "actor_construction", "actor_effects", "actor_encounter", "actor_flags", "actor_motion",
    "actor_order", "actor_policy", "ball_contact", "marking_pressure", "match_actor",
    "match_discipline", "match_random", "match_selection", "match_selection_support",
    "match_target", "movement_choice", "pitch_distance", "target_acceptance", "team_line", "team_spatial")


def production_hook_options(routes, *, complete=True):
    production_hooks = {f"{family}_hooks": False for family in GENERATED_FASTER_FAMILIES + SHORTLIST_MANAGER_FAMILIES}
    production_hooks.update({f"{name}_hooks": spec["production"] == "cpp"
                             for name, spec in routes["family"].items()})
    # A bounded experiment can stop at any instruction. A complete
    # adapter must never claim such a partial body or a call into it.
    if not complete:
        production_hooks.update({f"{name}_hooks": False for name in production_routes.ADAPTERS})
    return production_hooks


# Zero-divisor sites found in play (day advance, two in match play). The
# proof must keep covering them; generation fails otherwise.
REQUIRED_QUOTIENT_FREE_DIVISIONS = frozenset({0x101355d4, 0x1024773c, 0x10289b28})


@functools.cache
def division_blocked_addresses():
    """Instructions whose state the game's host code may read, or that lower
    specially. Checks may stop at any of them: they compare against the same
    generated code."""
    return frozenset(observed_instructions(checks=False) | set(SEMANTIC_OWNERS) |
                     set(CAPTURE_OBSERVATIONS) | set(NATIVE_DRAWING_BOUNDARIES) | SPECIAL_LOWERINGS)


def quotient_free_divisions(db):
    """Every divw whose zero-divisor quotient provably cannot matter."""
    blocked = division_blocked_addresses()
    cache = {}

    def lookup(address):
        if address not in cache:
            row = db.execute("SELECT body FROM instructions WHERE address = ?", (address,)).fetchone()
            cache[address] = json.loads(row[0]) if row else None
        return cache[address]

    proven = frozenset(address for (address,) in db.execute(
        "SELECT address FROM instructions WHERE body LIKE '%INT_SDIV%'") if zero_divisor_quotient_unused(lookup, address, blocked))
    if missing := REQUIRED_QUOTIENT_FREE_DIVISIONS - proven:
        raise ValueError("Zero-divisor proof no longer covers " + ", ".join(f"{a:x}" for a in sorted(missing)))
    return proven


def require_control_cursor_block(instructions, selected):
    """Pin every instruction lowered by the direct Mac control-cursor block.

    Assembly text alone cannot establish equivalence: include every P-code
    operation, node width/offset, branch target, size, and flow annotation.
    Fingerprints are of the canonical fields below from the audited Mac export,
    not of newly generated C++. Any export change requires a fresh audit.
    """
    expected = {
        0x1071a828: "b01b96b48f73b1cd63dffb4c079566739c5b6191feb498739364a7e5dd3ec9a6",  # lhax r0,r28,r19
        0x1071a82c: "42f1db371c7fcc6be19a3bac847e9b2242cbadedbab693047636435086c00d0d",  # mulli r3,r0,0xbf0
        0x1071a830: "2fa70bef6f0d94e56c7ed74daeed6bfb1431a523f45b14de3f3d750a6d5e652e",  # addi r4,r3,0x4
        0x1071a834: "454a829f8049bfdd8349f27004f3d02b90c1c4e5e7040011e17766a5e6a4ceec",  # add r4,r28,r4
        0x1071a838: "370f651e17ed4e094cbb7cf6e1d690897f1dba1cde89860bd07714317dcd99f1",  # lha r3,0xb78(r4)
        0x1071a83c: "a54194819c232fa492a29083207f539fea7ecd23bd57f537375930c64a65830b",  # lha r0,0xb74(r4)
        0x1071a840: "bf12c75a4e958713105fd15e118ef7e812e55b90ca65fb6dbf9abb2434329635",  # cmpw r3,r0
        0x1071a844: "bda58ec4a260f102ce2a8a66c1776c73e081d5fd76fd495286bc1c6342fabe4d",  # bge 0x1071a860
        0x1071a848: "2408f30cc1f8fa834a0550c6658995e0344b83ae8aa6b56d014c1e662affc9b9",  # addi r0,r3,0x1
        0x1071a84c: "a8290b488cd97ec5532e3108bcc7f79d9673bb59db3bd2aebf4fe0fb57aa398c",  # rlwinm r3,r3,0x1,0x0,0x1e
        0x1071a850: "400e6fbf9b34dd2eedf2992b14584548b76ac843f9902981125a3d4eeebc8b61",  # sth r0,0xb78(r4)
        0x1071a854: "afcff9c0c0501405d2a803b0cb4bf525318d5ee467fc2279de41c6e1809a9fe6",  # addi r0,r3,0x212
        0x1071a858: "1acd4e7c8a0cfa3a04797ded6f8e8dd1045240bbe4a99556db3cef5fb9ac2b01",  # lhax r23,r4,r0
        0x1071a85c: "37aaa6efa9d31af0f71fe9ee99447d382fbc91fcbf38b9b6f33dfb4c2f4f7083",  # b 0x1071a864
        0x1071a860: "41bc39fcae77b370cb2d1704bab6c8a1fb944b2d7f866415b4981b822f1f2048",  # li r23,-0x1
    }
    fields = ("address", "size", "assembly", "flow", "fallthrough", "flows", "ops")
    required = set(expected) | {0x1071a864}
    records = defaultdict(list)
    for item in instructions:
        if item.get("address") in required:
            records[item["address"]].append(item)
    for address in required:
        if len(records[address]) != 1 or address not in selected:
            raise ValueError(f"Missing or ambiguous Mac control-cursor instruction at {address:x}")
    for address, fingerprint in expected.items():
        record = {key: records[address][0].get(key) for key in fields}
        actual = hashlib.sha256(json.dumps(record, sort_keys=True, separators=(",", ":")).encode()).hexdigest()
        if actual != fingerprint:
            raise ValueError(f"Mac control cursor no longer matches the audited instruction at {address:x}")


def ends_run(item):
    """Whether control can leave a straight-line run after this instruction.

    Exports record Ghidra's flow type; without it the P-code decides alone."""
    if item.get("flow", "FALL_THROUGH") != "FALL_THROUGH":
        return True
    return any(op[0] in ("BRANCHIND", "CALLIND", "RETURN") or
               (op[0] in ("BRANCH", "CBRANCH", "CALL") and op[2][0] == "ram") for op in item["ops"])


# Host code and checks watch exact instructions: an instruction budget that
# must end right before one, or a memory observer that reads the PC during its
# access. Each such instruction runs alone, so the PC is its own while it
# executes. Comparisons of the PC with a literal address anywhere in native/
# are found by scanning; these come from address tables instead (the reads
# where native/match_engine_transfer_checks.cpp and
# spatial_role_transfer_checks.cpp inject a longjmp, and the stops that
# day_advance_checks.cpp and match_arithmetic_checks.cpp step to).
OBSERVED_INSTRUCTION_TABLES = {0x101355d4, 0x10135614, 0x1024773c, 0x10247768, 0x10247948,
    0x101ccdf0, 0x101cd5ec, 0x101d3f78,
    0x1022e83c, 0x10234e40,
    0x1023cd94, 0x1023d184,
    0x101d3b50, 0x101d5680, 0x101d5690, 0x101d56c0, 0x101d5730, 0x101d5744, 0x101d7db0,
    0x101e3dc4, 0x101e3e54, 0x101e3ee4, 0x101e3f00, 0x101f189c, 0x101f1930, 0x101f1940,
    0x101f196c, 0x101f1dcc, 0x101f1df4, 0x101f1e2c, 0x101f21c0, 0x10289550, 0x10289570, 0x102895b0, 0x102895f0,
    # STAFF_CONTRACTS indexed_writes checks cut each option and bonus update
    # after extending its selector. Keep that stop independent of UI probes.
    0x10374af0, 0x10374b40, 0x10374b60, 0x10374b80,
    # Table-driven background getter faults and adapter memory accesses.
    0x100d4ea0, 0x100d53d8, 0x100d5084} | BACKGROUND_SELECTION_ACCESS_INSTRUCTIONS | MEMORY_PRIMITIVES_ACCESS_INSTRUCTIONS


def observed_instructions(native=Path(__file__).resolve().parent.parent / "native", checks=True):
    watched = generation_freshness.watched_pcs(native, checks)
    return watched | OBSERVED_INSTRUCTION_TABLES if checks else watched


HOST_OBSERVED_INSTRUCTIONS = observed_instructions()

# Leaf routines (at most six straight-line instructions ending in blr, no
# frame, no calls) are inlined at their direct call sites in generated code:
# a call and its return through the dispatcher cost far more than the body.
# The body runs as the original instructions and is charged as executed. A
# leaf whose entry has an owner hook is inlined only when the owner is an
# exact game-state replacement from these families (the owner's own counters
# then miss those calls); generation fails if an inlined instruction carries
# any other hook or special lowering.
INLINE_OWNER_MODULES = frozenset({
    "spatial_role_adapter", "marking_pressure_adapter", "actor_order_adapter", "team_line_adapter",
    "movement_choice_adapter", "actor_effects_adapter", "actor_motion_adapter", "match_actor_adapter",
    "match_target_adapter", "actor_attributes_adapter", "utility_object_adapter", "stdlib_core_adapter",
    "contract_review_adapter", "contract_terms_adapter"})
# Leaves rewritten in C++ (CPP_LEAVES, native/tactics_routines_leaves.inc): a
# direct call site calls the inline tactics_leaf_<entry> (native/
# tactics_leaves.hpp) and runs the original instructions only when it
# declines (CM_TACTICS_ORIGINAL, checker references); run_until leaves those
# entries to the dispatcher, whose page hook runs the same C++.
INLINE_LEAF_LIMIT = 6
LEAF_EXCLUDED_OPS = ("CALLOTHER", "BRANCH", "CBRANCH", "CALL", "BRANCHIND", "CALLIND", "RETURN")


# Background wrappers whose callers (nation 10713004, club 10713218,
# competition 107133b8, award screens 10713514, match/tactics screens
# 10713680) deliberately pass a null object. Call site -> (name getter, its
# frame size, its first saved GPR, manifest purpose); each getter's prologue
# saves r<first>..r31 below the stack pointer, LR at +8, and the back chain.
NULL_BACKGROUND_GETTER_CALLS = {
    0x10713a9c: (0x100d4df0, 0x40, 30, "nation"),
    0x10713aec: (0x100d5310, 0x50, 29, "club"),
    0x10713b3c: (0x100d4fd0, 0x40, 30, "competition"),
    0x10713b8c: (0x100d50e0, 0x40, 30, "award-screen"),
    0x10713bdc: (0x100d5450, 0x40, 30, "match/tactics-screen"),
}
LANGUAGE_OBJECT_TOC = -0x39e4  # The getters' lazily created language object.

# The commentary routine's two reads through its event's line table that have
# no check (the text path has one): the sound flag, from the row's reload at
# 10203580, and the pace word. Site -> where an event without lines continues.
COMMENTARY_SOUND_READ = 0x10203580
COMMENTARY_PACE_READ = 0x102036bc
COMMENTARY_LINE_READS = {COMMENTARY_SOUND_READ: 0x10203678, COMMENTARY_PACE_READ: 0x102036c0}

# FIND_SCREENS.CPP's two club-list builders (10104b90 and 101050f0, cases of
# 10103850) list the clubs of the nation in a value of their screen's history
# record, kept in r20, and never check it. Per builder: the title read
# `lbz r5,0x115(r20)`, the filter `cmplw r0,r20` on each club's nation, where
# a club that does not match continues, and the instructions that pin how r20
# is used around them.
FIND_LIST_BUILDERS = (
    (0x10104ce4, 0x10104dd4, 0x10104e0c, {
        0x10104bf0: "bl 0x1073ef70", 0x10104bf4: "or r0,r3,r3", 0x10104bfc: "or r20,r0,r0",
        0x10104cac: "or r5,r20,r20", 0x10104cc0: "or r3,r20,r20", 0x10104ce0: "bl 0x10168a00",
        0x10104ce4: "lbz r5,0x115(r20)", 0x10104cf4: "extsb r5,r5", 0x10104cf8: "or r6,r5,r5",
        0x10104dd0: "lwz r0,0x2c(r16)", 0x10104dd4: "cmplw r0,r20", 0x10104dd8: "bne 0x10104e0c",
        0x10104e0c: "addi r22,r22,0x248", 0x10104ea0: "or r20,r19,r19"}),
    (0x10105220, 0x10105310, 0x10105348, {
        0x1010514c: "bl 0x1073ef70", 0x10105150: "or r0,r3,r3", 0x10105158: "or r20,r0,r0",
        0x10105200: "or r5,r20,r20", 0x1010520c: "or r3,r20,r20", 0x1010521c: "bl 0x10168a00",
        0x10105220: "lbz r5,0x115(r20)",
        0x1010530c: "lwz r0,0x2c(r16)", 0x10105310: "cmplw r0,r20", 0x10105314: "bne 0x10105348",
        0x10105348: "addi r23,r23,0x248", 0x10105400: "or r20,r19,r19"}),
)
FIND_LIST_TITLE_READS = {title: pinned for title, _, _, pinned in FIND_LIST_BUILDERS}
FIND_LIST_FILTERS = {filter_: (skip, pinned) for _, filter_, skip, pinned in FIND_LIST_BUILDERS}

# STAFF_SCREENS.CPP's player-profile builders 10389ce0 and 103998e0 walk the
# list of the player's transfer-offer indices that the screen keeps in its
# value 3 and does not rebuild on a redraw, and read each offer's club (+8)
# through its slot without testing the slot or the offer in it (the original's
# other reader, at 1039fd4c..1039fd58, tests both). Site of the offer's load
# and of the club's -> the register holding the slot or the offer, where the
# walk continues with the next index, and the instructions of the site's own page that pin both (the list is taken from
# the screen on earlier pages, at 10389ddc/10389e84 and 10399958).
PROFILE_OFFER_PINS = ({
        0x1038aad8: "lwz r4,0x0(r4)", 0x1038aae0: "bl 0x103eb440", 0x1038aae4: "cmplwi r16,0x0",
        0x1038aae8: "beq 0x1038ab04", 0x1038aaec: "lwz r4,0x0(r3)", 0x1038aaf0: "lwz r0,0x0(r16)",
        0x1038aaf4: "lwz r4,0x8(r4)", 0x1038aaf8: "cmpw r4,r0", 0x1038aafc: "bne 0x1038ab04",
        0x1038ab00: "stw r3,0x1990(r1)", 0x1038ab04: "or r3,r13,r13", 0x1038ab08: "bl 0x10738e00",
        0x1038ab0c: "or. r4,r3,r3", 0x1038ab10: "bne 0x1038aad4"}, {
        0x1039a4a0: "lwz r4,0x0(r4)", 0x1039a4a8: "bl 0x103eb440", 0x1039a4ac: "or r19,r3,r3",
        0x1039a4b0: "lwz r4,-0x7be8(r2)", 0x1039a4b4: "lwz r5,0x0(r19)", 0x1039a4b8: "lwz r3,-0x7b7c(r2)",
        0x1039a4bc: "lwz r0,0x8(r5)", 0x1039a97c: "addi r22,r22,0x1", 0x1039a980: "or r3,r14,r14",
        0x1039a984: "bl 0x10738e00", 0x1039a988: "or. r4,r3,r3", 0x1039a98c: "beq 0x1039a994",
        0x1039a990: "b 0x1039a49c"})
PROFILE_OFFER_READS = {
    0x1038aaec: (3, 0x1038ab04, PROFILE_OFFER_PINS[0]), 0x1038aaf4: (4, 0x1038ab04, PROFILE_OFFER_PINS[0]),
    0x1039a4b4: (19, 0x1039a980, PROFILE_OFFER_PINS[1]), 0x1039a4bc: (5, 0x1039a980, PROFILE_OFFER_PINS[1]),
}

# Instructions generate_page lowers specially (beyond owner hooks and
# quotient-free divisions); a leaf containing one is never inlined.
SUPER_CUP_BOUNDARIES = {
    0x10345c8c: ("extsb. r0,r3", "if (std::int8_t(s.r<4>(12))) croatia_super_cup::new_career(s);"),
    0x10350e20: ("lwz r0,0xb8(r1)", "if (std::int8_t(s.r<4>(12)) && !croatia_super_cup::restore(s, s.r<4>(100))) s.wr<4>(12, 0);"),
    0x101312a4: ("li r17,0x0", "croatia_super_cup::before_rollover(s, s.r<4>(84));"),
    0x101313b4: ("cmpwi r20,0xa", "croatia_super_cup::after_rollover(s, s.r<4>(84));"),
    0x106cfcf0: ("mfspr r0,LR", "if (croatia_super_cup::calendar(s)) return true;"),
}
SPECIAL_LOWERINGS = frozenset({
    0x1028d558, 0x10779ed8, 0x101195e8, 0x1071a828, 0x101fefc8, 0x10774c24, 0x10131c00, 0x104a8518, 0x10122b68,
    0x1034f1f8, 0x1034f318, 0x10345bb0, 0x10482ca0, 0x101312b8, 0x1048aa94, 0x1049dfa8, 0x10203738, 0x10147cf8, 0x10147e50, 0x101cce50, 0x10203574, 0x102036ac,
    0x102a9e74, 0x10772774, 0x107727d4, 0x10772a94, 0x10772768}) | set(NULL_BACKGROUND_GETTER_CALLS) | set(COMMENTARY_LINE_READS) | set(FIND_LIST_TITLE_READS) | set(FIND_LIST_FILTERS) | set(PROFILE_OFFER_READS) | set(ADAPTIVE_GUI_INSTRUCTIONS) | {ADAPTIVE_BACKGROUND_BOUNDARY} | set(SUPER_CUP_BOUNDARIES)
OWNER_HOOK = re.compile(r"if \(try_modern_(\w+)\(s, 0x[0-9a-f]+\)\) return true;")


def cpp_leaf_family(target):
    """The family whose inline <family>_leaf_<entry> runs this leaf at direct call sites."""
    return "match_eng" if target in MATCH_ENG_LEAVES else "tactics" if target in CPP_LEAVES else None


def inline_leaves(db, divisions=frozenset()):
    """Call target -> instruction records of an inlinable leaf, before its blr."""
    owners = SEMANTIC_OWNERS
    host_observed = observed_instructions(checks=False)
    special = (SPECIAL_LOWERINGS | divisions | set(NATIVE_RECORD_FIELDS) | {NATIVE_SORT8_ENTRY} | set(NATIVE_DRAWING_BOUNDARIES) |
               set(CALENDAR_ADAPTER_ENTRIES) | set(RNG_CORE_ENTRIES) | set(CAPTURE_OBSERVATIONS))
    targets = set()
    for (body,) in db.execute("SELECT body FROM instructions WHERE body LIKE '%UNCONDITIONAL_CALL%'"):
        item = json.loads(body)
        if item.get("flow") == "UNCONDITIONAL_CALL" and item.get("flows"):
            targets.add(item["flows"][0])
    leaves = {}
    for target in targets:
        records = [json.loads(row[0]) for row in db.execute(
            "SELECT body FROM instructions WHERE address >= ? AND address < ? ORDER BY address",
            (target, target + 4 * INLINE_LEAF_LIMIT))]
        body = []
        for expected, record in zip(range(target, target + 4 * INLINE_LEAF_LIMIT, 4), records):
            address = record["address"]
            if address != expected or address in host_observed or address in special or \
                    (address in owners and owners[address] not in INLINE_OWNER_MODULES and address not in CPP_LEAVES):
                break
            if record["assembly"] == "blr":
                leaves[target] = body
                break
            writes = {int(op[1][1]) for op in record["ops"] if op[1] and op[1][0] == "register"}
            if record.get("flow") != "FALL_THROUGH" or fused_mnemonic(record) or \
                    record["assembly"].startswith("fctiwz ") or writes & {4, 4128} or \
                    any(op[0] in LEAF_EXCLUDED_OPS for op in record["ops"]):
                break
            body.append(record)
    return leaves


def leaf_body(records, userops, local_temporaries=True):
    """C++ for a leaf's instructions before its blr; they never branch."""
    code = []
    for record in records:
        ops = record["ops"]
        local = LocalTemporaries.for_instruction(ops, read, write) if local_temporaries else None
        code.append("{")
        for i, op in enumerate(ops):
            code.append(operation(op, record["address"], i, None, set(), len(ops),
                                  read_node=local.read if local else read,
                                  write_node=local.write if local else write, userops=userops))
        code.append("}")
    return code


def render_leaves(leaves, userops):
    """Share the leaf runner between a new guest call and an active check probe.

    Constructor callbacks need the new call's own dispatcher. Once inside
    the probe, run_leaf can enter the owner in the existing dispatch scope.
    """
    owners = SEMANTIC_OWNERS
    leaves = {target: body for target, body in leaves.items()
              if target not in CPP_LEAVES or target in MATCH_ENG_LEAVES}
    constructors = sorted(target for target in leaves if owners.get(target) == "utility_object_adapter")
    # A page bitmap rejects most PCs before the switch: owners call run_until
    # for many more routines than leaves.
    base, pages = 0x10000000, {target >> 12 for target in leaves}
    if any(target < base for target in leaves):
        raise ValueError("A leaf lies below the run_leaf page bitmap")
    words = (max(pages, default=base >> 12) - (base >> 12)) // 64 + 1
    bitmap = [0] * words
    for page in pages:
        bitmap[(page - (base >> 12)) // 64] |= 1 << ((page - (base >> 12)) % 64)
    code = ['#include "aot_runtime.hpp"', '#include "compat/runtime/scoped_owner.hpp"',
            '#include "floating_point.hpp"', '#include "match_eng_leaves.hpp"', "#include <array>", "namespace cm::aot {",
            f"static constexpr std::array<std::uint64_t, {words}> leaf_pages{{" +
            ", ".join(f"0x{word:x}" for word in bitmap) + "};",
            "bool is_leaf_entry(std::uint32_t address) {",
            "switch (address) {"] + [f"case 0x{target:x}:" for target in sorted(leaves)] + [
            "return true;", "default: return false;", "}", "}",
            "bool compat::run_initial_leaf(State& s) {",
            f"const auto page = (s.pc - 0x{base:x}u) >> 12;",
            "if (page >= leaf_pages.size() * 64 || !((leaf_pages[page / 64] >> (page % 64)) & 1)) return false;",
            "switch (s.pc) {"]
    for target in sorted(leaves):
        body = leaves[target]
        code.append(f"case 0x{target:x}: {{")
        if target in constructors:
            # A dispatched constructor can abandon its caller from a
            # memory callback. Preserve selection and the lifetime boundary.
            code += [f"return try_utility_object_leaf(s, 0x{target:x});", "}"]
            continue
        if target in MATCH_ENG_LEAVES:
            # Called from C++ owners as from generated pages: the C++ leaf, unless it declines.
            code += [f"if (match_eng_leaf_{target:x}(s)) {{ s.pc = std::uint32_t(s.r<4>(4128)); return true; }}"]
        # Runs split where the page splits them: a watched instruction runs
        # alone, so the PC is its own (HOST_OBSERVED_INSTRUCTIONS).
        addresses = [target + 4 * n for n in range(len(body) + 1)]
        starts = [n for n, address in enumerate(addresses)
                  if n == 0 or address in HOST_OBSERVED_INSTRUCTIONS or address - 4 in HOST_OBSERVED_INSTRUCTIONS]
        for start, end in zip(starts, starts[1:] + [len(addresses)]):
            code.append(f"s.step(0x{addresses[start]:x});" + (f" s.charge({end - start - 1});" if end - start > 1 else ""))
            code.extend(leaf_body(body[start:min(end, len(body))], userops))
        code += ["s.pc = std::uint32_t(s.r<4>(4128));", "return true;", "}"]
    code += ["default: return false;", "}", "}", "bool run_leaf(State& s) {"]
    if constructors:
        code.insert(1, '#include "utility_object_adapter.hpp"')
        test = " || ".join(f"s.pc == {pc:#x}" for pc in constructors)
        code.append(f"if (s.dispatch_scope && ({test})) return try_modern_utility_object(s, s.pc);")
    code += ["return compat::run_initial_leaf(s);", "}", "}"]
    return "\n".join(code) + "\n"


class Inlining:
    """Leaves to inline at direct call sites, and what generation saw: the
    inlined leaves and every address with a hook or special lowering."""
    def __init__(self, leaves):
        self.leaves, self.inlined, self.special = leaves, {}, set()

    def require_plain(self):
        """Fails if a leaf (inlined, or run directly by run_leaf) has an
        instruction with a hook or special lowering."""
        for target, body in self.leaves.items():
            addresses = range(target, target + 4 * len(body) + 4, 4)
            special = [address for address in addresses if address in self.special]
            if special:
                raise ValueError(f"Inlined leaf {target:x} has a hook or special lowering at {special[0]:x}")


def account_blocks(code, instructions, counter, forced, isolated=frozenset()):
    """Charge each straight-line run of instructions once, at its first one.

    Instruction counts are diagnostics (decided 2026-10-20), and a step per
    instruction cost 16-29% of world processing. A run starts at the page's
    first instruction, after a gap, after any instruction that can transfer
    control, at a direct branch target, at any goto other than a
    fall-through, and at every instruction with a hook or observation
    (`forced`); an `isolated` instruction (special code after its body, or
    watched by host code) is a run of its own. Its first instruction keeps its
    step, which the hook audits
    look for, and charges the rest of the run with it. Entering a run in the
    middle through the page switch charges the remainder there, so complete
    runs keep exact counts. A fault inside a run leaves the whole run charged
    and the PC at its first instruction; a finite budget can be overrun by
    less than one run, including any leaf inlined into it.
    """
    addresses = [item["address"] for item in instructions]
    index = {address: i for i, address in enumerate(addresses)}
    leaders = {address for address in forced | isolated if address in index}
    leaders.update(address + instructions[index[address]]["size"] for address in isolated if address in index)
    for i, item in enumerate(instructions):
        address = item["address"]
        if i == 0 or addresses[i - 1] + instructions[i - 1]["size"] != address:
            leaders.add(address)
        if ends_run(item) and address + item["size"] in index:
            leaders.add(address + item["size"])
        leaders.update(target for target in item.get("flows", ()) if target in index)
    label = re.compile(r"^i_([0-9a-f]+): //")
    goto = re.compile(r"goto i_([0-9a-f]+);")
    current = None
    for line in code:
        if match := label.match(line):
            current = int(match.group(1), 16)
        elif current is not None:
            fall_through = current + instructions[index[current]]["size"]
            leaders.update(target for target in map(lambda t: int(t, 16), goto.findall(line))
                           if target != fall_through and target in index)
    remaining, run = {}, []
    for address in addresses + [None]:
        if address is None or (address in leaders and run):
            remaining.update((member, len(run) - k) for k, member in enumerate(run))
            run = []
        if address is not None:
            run.append(address)
    step, charge = ("counter.step", "counter.charge") if counter else ("s.step", "s.charge")
    case = re.compile(r"^case 0x([0-9a-f]+): goto i_\1;$")
    result, current, stepped = [], None, set()
    for line in code:
        if match := label.match(line):
            current = int(match.group(1), 16)
        elif current is None and (match := case.match(line)) and int(match.group(1), 16) not in leaders:
            address = int(match.group(1), 16)
            rest = f" {charge}({remaining[address] - 1});" if remaining[address] > 1 else ""
            line = f"case 0x{address:x}: {step}(0x{address:x});{rest} goto i_{address:x};"
        elif current is not None and line == f"{step}(0x{current:x});":
            stepped.add(current)
            if current not in leaders:
                continue
            if remaining[current] > 1:
                line += f" {charge}({remaining[current] - 1});"
        result.append(line)
    if stepped != set(addresses):
        missing = sorted(set(addresses) - stepped)
        raise ValueError(f"Block accounting found no step line for {len(missing)} instructions, first {missing[0]:x}")
    return result


REGISTER_FRAME_ACCESSES = {
    # These hashes pin every P-code operation, including the last address
    # written to the Ghidra register used by stmw and lmw.
    0x100ce324: ("stmw r13,-0x4c(r1)", "f9d8b73252a32662459cf85862a235b5149d03016ddb3bdc6d4349ab24179b6e"),
    0x100d0530: ("lmw r13,-0x4c(r1)", "4f4dc039a0c0a8c22f8070b439583b699b60f7549a3c42673e88fc5878cd4898"),
    0x10187a44: ("stmw r13,-0x4c(r1)", "f9d8b73252a32662459cf85862a235b5149d03016ddb3bdc6d4349ab24179b6e"),
    0x10188480: ("lmw r13,-0x4c(r1)", "4f4dc039a0c0a8c22f8070b439583b699b60f7549a3c42673e88fc5878cd4898"),
    0x101ad084: ("stmw r21,-0x2c(r1)", "dfd0ec60527b7577bc7892d2f7ccd5ddc00f543745eceb6a3e2449b26165ea26"),
    0x101b0018: ("lmw r21,-0x2c(r1)", "906f3aceff62e8ace1b92b8c6970451777c2561554cd235257df254426ff5d56"),
    0x10211e78: ("stmw r13,-0x5c(r1)", "8012cd1a2a4f34faf6c39fd9fa7ab2eb3b02c06834ac3c9c86b381d30a00dd0c"),
    0x10216824: ("lmw r13,-0x5c(r1)", "62e8080d7e901596a7dcc90ca5e26314d413972c8371acdb9e99223326aa6c23"),
    0x10216838: ("stmw r13,-0x5c(r1)", "8012cd1a2a4f34faf6c39fd9fa7ab2eb3b02c06834ac3c9c86b381d30a00dd0c"),
    0x10219e2c: ("lmw r13,-0x5c(r1)", "62e8080d7e901596a7dcc90ca5e26314d413972c8371acdb9e99223326aa6c23"),
    0x10219e4c: ("stmw r23,-0x34(r1)", "915161f6bcfb39b9b6ec31a1f11c3754e74663f287c8741ee2a75598820df126"),
    0x1021a22c: ("lmw r23,-0x34(r1)", "f902b094ad70d02dad7dd6bee3b024b736d349977e98c598047ed06985ce657f"),
}


STAFF_SCORE_BLOCK = range(0x101af000, 0x101af4a8, 4)
STAFF_SCORE_BLOCK_DIGEST = "ec39100e2301e777a40942c75022576a42c831a9f10f98165cf9f64342406bff"
EXPIRY_BAND = range(0x10380710, 0x10380c04, 4)
EXPIRY_BAND_DIGEST = "bfa9bcfe1eb067b0ec08d93678562962f34096064a3e05ba7251215265773984"
EXPIRY_STACK_SIZE = 0xa0


def expiry_stack_accesses(instructions):
    body = [item for item in instructions if item["address"] in EXPIRY_BAND]
    if [item["address"] for item in body] != list(EXPIRY_BAND):
        return {}
    # Pin the entire leaf: no calls, changes to r1 or continuation into
    # another routine. Only the audited r1-relative accesses use the span.
    if instruction_fingerprint(body) != EXPIRY_BAND_DIGEST:
        raise ValueError("The audited contract expiry band changed")
    accesses = {}
    for item in body:
        slot = re.fullmatch(r"(stw|lwz|lhz|lha) r\d+,(-0x[0-9a-f]+)\(r1\)", item["assembly"])
        if not slot:
            continue
        mnemonic, displacement = slot.groups()
        offset = EXPIRY_STACK_SIZE + int(displacement, 16)
        size = 4 if mnemonic in ("stw", "lwz") else 2
        if not 0 <= offset <= EXPIRY_STACK_SIZE - size:
            raise ValueError("Contract expiry access outside the audited stack span")
        accesses[item["address"]] = offset
    return accesses


def staff_score_forwarded_loads(instructions):
    """Find stack words that still equal their source register in this block."""
    block = [item for item in instructions if item["address"] in STAFF_SCORE_BLOCK]
    if [item["address"] for item in block] != list(STAFF_SCORE_BLOCK):
        return {}  # Bounded generation may select only part of the block.
    records = [(item["address"], item["assembly"], item["ops"]) for item in block]
    fingerprint = hashlib.sha256(json.dumps(records, separators=(",", ":")).encode()).hexdigest()
    if fingerprint != STAFF_SCORE_BLOCK_DIGEST:
        raise ValueError("The audited staff scoring block changed")

    # The fingerprint pins a call-free block with a fixed r1 and only stack
    # stores. Once a source register changes, its words must be read normally.
    live_words, forwarded = {}, {}
    for address, assembly, ops in records:
        stack = re.fullmatch(r"(stw|stfd|lwz|lfd) ([rf])(\d+),(0x[0-9a-f]+)\(r1\)", assembly)
        if stack:
            mnemonic, kind, number, offset = stack.groups()
            register = 16384 + int(number) * 16 if kind == "f" else int(number) * 4
            size = 8 if kind == "f" else 4
            words = range(int(offset, 16), int(offset, 16) + size, 4)
            if mnemonic.startswith("st"):
                for part, word in enumerate(words):
                    live_words[word] = register + part * 4
            elif all(word in live_words for word in words):
                forwarded[address] = register, size, tuple(live_words[word] for word in words)
        for _, output, *_ in ops:
            if not output or output[0] != "register":
                continue
            start, size = int(output[1]), output[2]
            live_words = {word: reg for word, reg in live_words.items()
                          if reg + 4 <= start or reg >= start + size}
    return forwarded


def generate_page(page, instructions, selected, local_temporaries=True, userops=None, guest_context_transfers=True, exception_runtime_hooks=True, compiler_arithmetic_hooks=True, register_context_hooks=True, stdlib_core_hooks=True, time_runtime_hooks=True, import_descriptor_hooks=True, native_service_hooks=True, engine_initialization_hooks=True, utility_object_hooks=True, tree_mutation_hooks=True, aggregate_object_hooks=True, record_group_hooks=True, record_query_hooks=True, record_history_hooks=True, match_engine_hooks=True, match_actor_hooks=True, actor_construction_hooks=True, spatial_role_hooks=True, marking_pressure_hooks=True, player_decision_hooks=True, actor_motion_hooks=True, player_movement_hooks=True, match_discipline_hooks=True, match_random_hooks=True, team_spatial_hooks=True, pitch_distance_hooks=True, actor_order_hooks=True, movement_choice_hooks=True, team_line_hooks=True, ball_action_hooks=True, ball_contact_hooks=True, actor_attributes_hooks=True, awol_records_hooks=True, contract_query_hooks=True, contract_storage_hooks=True, contract_terms_hooks=True, contract_review_hooks=True, transfer_offer_hooks=True, transfer_offer_unit_hooks=True, injury_unit_hooks=True, finance_hooks=True, human_manager_hooks=True, fog_of_war_hooks=True, comp_hooks=True, league_base_hooks=True, cup_base_hooks=True, comp_util_hooks=True, player_regen_hooks=True, game_unit_hooks=True, font_engine_hooks=True, font_cpp_hooks=True, graph_carbon_hooks=True, assertion_hooks=True, league_engine_hooks=True, cup_engine_hooks=True, match_official_hooks=True, match_stats_hooks=True, weather_hooks=True, comp_stats_hooks=True, fix_man_hooks=True, display_hooks=True, club_shortlist_storage_hooks=True, shortlist_category_hooks=True, shortlist_links_hooks=True, shortlist_recruitment_hooks=True, shortlist_assessment_hooks=True, shortlist_quotation_hooks=True, shortlist_policy_hooks=True, profile_qualification_hooks=True, contract_draft_hooks=True, contract_display_hooks=True, money_value_hooks=True, money_text_hooks=True, money_configuration_hooks=True, game_config_hooks=True, preferences_actions_hooks=True, preferences_screen_hooks=True, localization_lookup_hooks=True, localization_format_hooks=True, localization_catalog_hooks=True, range_sampling_hooks=True, match_target_hooks=True, match_selection_hooks=True, match_selection_support_hooks=True, actor_encounter_hooks=True, match_event_hooks=True, actor_flags_hooks=True, actor_effects_hooks=True, target_acceptance_hooks=True, actor_action_hooks=True, actor_policy_hooks=True, native_record_field_hooks=True, native_sort8_hooks=True, native_leaf_lowering=False, block_accounting=False, inlining=None, nontrapping_divisions=None, list_search_hooks=True, tactics_hooks=True, main_program_hooks=True, player_stats_hooks=True, shortlist_manager_hooks=True, club_history_hooks=True, club_records_hooks=True, match_pl_hooks=True, match_eng_hooks=True, qsort4x_hooks=True, date_hooks=True, bra_reg_central_hooks=True, bra_reg_parana_hooks=True, bra_reg_gaucho_hooks=True, european_cup_hooks=True, media_hooks=True, utils_hooks=True, file_screens_hooks=True, rng_core_hooks=True, inter_amer_cup_hooks=True, competition_retirement_hooks=True, euro_champ_qual_hooks=True, pol_cup_hooks=True, siprint_hooks=True, database_hooks=True, match_man_hooks=True, manager_manager_hooks=True, discipline_hooks=True, cup_stage_hooks=True, db_files_hooks=True, international_awards_hooks=True, nation_awards_hooks=True, fifa_rankings_hooks=True, cash_hooks=True, awol_hooks=True, dispute_hooks=True, award_manager_hooks=True, award_shortlist_hooks=True, transfer_screens_hooks=True, oceania_nations_hooks=True, news_hooks=True, news_screens_hooks=True, contract_screens_hooks=True, screen_manager_hooks=True, contract_manager_hooks=True, staff_contracts_hooks=True, simulated_stats_hooks=True, por_second_hooks=True, ger_first_hooks=True, african_nations_hooks=True,
                  direct_owner_calls=None, register_frame_lowering=False, transfer_manager_hooks=True, bra_nat_second_hooks=True, rb_greece_hooks=True, hall_of_fame_hooks=True, national_teams_hooks=True, ruling_bodies_hooks=True, croatian_cup_hooks=True,
                  string_core_hooks=True, formatted_output_hooks=True,
                  stream_buffer_hooks=True, stream_io_hooks=True, file_controller_hooks=True,
                  integer_parsing_hooks=True, allocator_hooks=True, floating_input_hooks=True,
                  training_manager_hooks=True, training_schedule_hooks=True, training_edit_session_hooks=True,
                  forward_copy_hooks=True, zipdir_hooks=True, record_list_hooks=True, virtual_staff_hooks=True,
                  squad_manager_hooks=True, key_nation_hooks=True, fixture_filter_hooks=True, ruling_body_hooks=True,
                  record_utils_hooks=True, linked_text_hooks=True):
    enabled_hooks = {name: value for name, value in locals().items() if name.endswith('_hooks')}
    # Only the six ABI entry points survive in production. References are
    # generated per routine for the checker, so calls between routines can
    # compare the original lifecycle with the current edition's native rules.
    croatian_entries = frozenset()
    if croatian_cup_hooks and page == 0x106bf:
        croatian_entries = frozenset(CROATIAN_CUP_ENTRIES)
        def keep(item):
            address = item["address"]
            return not any(start < address < end for start, end, _ in CROATIAN_CUP_ROUTINES)
        instructions = [item for item in instructions if keep(item)]
    called_families = set()
    cpp_leaves = set()
    require_native_drawing_contract(instructions)
    require_calendar_contract(page, instructions)
    require_rng_core_contract(page, instructions)
    require_background_selection_contract(page, instructions)
    require_collection_lookup_contract(page, instructions)
    require_string_core_contract(page, instructions)
    require_memory_primitives_contract(page, instructions)
    require_integer_parsing_contract(page, instructions)
    require_formatted_input_contract(page, instructions)
    require_character_conversion_contract(page, instructions)
    require_floating_input_contract(page, instructions)
    require_formatted_output_contract(page, instructions)
    require_allocator_contract(page, instructions)
    require_stream_buffer_contract(page, instructions)
    require_stream_io_contract(page, instructions)
    require_file_controller_contract(page, instructions)
    require_file_path_contract(page, instructions)
    require_runtime_lifecycle_contract(page, instructions)
    require_code_fragment_contract(page, instructions)
    storage_accesses = require_cpp_object_storage_contract(page, instructions)
    require_exception_runtime_contract(page, instructions)
    if compiler_arithmetic_hooks:
        require_compiler_arithmetic_contract(page, instructions, selected)
    if register_context_hooks:
        require_register_context_contract(page, instructions, selected)
    if stdlib_core_hooks:
        require_stdlib_core_contract(page, instructions, selected)
    if time_runtime_hooks:
        require_time_runtime_contract(page, instructions, selected)
    if import_descriptor_hooks:
        require_import_descriptor_contract(page, instructions, selected)
    if engine_initialization_hooks:
        require_engine_initialization_contract(page, instructions, selected)
    if record_history_hooks:
        require_record_history_contract(page, instructions, selected)
    if match_engine_hooks:
        require_match_engine_contract(page, instructions, selected)
    if match_actor_hooks:
        require_match_actor_contract(page, instructions, selected)
    if actor_construction_hooks:
        require_actor_construction_contract(page, instructions, selected)
    if spatial_role_hooks:
        require_spatial_role_contract(page, instructions, selected)
    if marking_pressure_hooks:
        require_marking_pressure_contract(page, instructions, selected)
    if match_random_hooks:
        require_match_random_contract(page, instructions, selected)
    if actor_attributes_hooks:
        require_actor_attributes_contract(page, instructions, selected)
    if awol_records_hooks:
        require_awol_records_contract(page, instructions, selected)
    if contract_query_hooks:
        require_contract_query_contract(page, instructions, selected)
    if contract_storage_hooks:
        require_contract_storage_contract(page, instructions, selected)
    if contract_terms_hooks:
        require_contract_terms_contract(page, instructions, selected)
    if contract_review_hooks:
        require_contract_review_contract(page, instructions, selected)
    if transfer_offer_hooks:
        require_transfer_offer_contract(page, instructions, selected)
    if club_shortlist_storage_hooks:
        require_club_shortlist_storage_contract(page, instructions, selected)
    if shortlist_category_hooks:
        require_shortlist_category_contract(page, instructions, selected)
    if shortlist_links_hooks:
        require_shortlist_links_contract(page, instructions, selected)
    if shortlist_recruitment_hooks:
        require_shortlist_recruitment_contract(page, instructions, selected)
    if shortlist_assessment_hooks:
        require_shortlist_assessment_contract(page, instructions, selected)
    if shortlist_quotation_hooks:
        require_shortlist_quotation_contract(page, instructions, selected)
    if shortlist_policy_hooks:
        require_shortlist_policy_contract(page, instructions, selected)
    if profile_qualification_hooks:
        require_profile_qualification_contract(page, instructions, selected)
    if contract_draft_hooks:
        require_contract_draft_contract(page, instructions, selected)
    if contract_display_hooks:
        require_contract_display_contract(page, instructions, selected)
    if money_value_hooks:
        require_money_value_contract(page, instructions, selected)
    if money_text_hooks:
        require_money_text_contract(page, instructions, selected)
    if money_configuration_hooks:
        require_money_configuration_contract(page, instructions, selected)
    if preferences_actions_hooks:
        require_preferences_actions_contract(page, instructions, selected)
    if preferences_screen_hooks:
        require_preferences_screen_contract(page, instructions, selected)
    if localization_lookup_hooks:
        require_localization_lookup_contract(page, instructions, selected)
    if localization_format_hooks:
        require_localization_format_contract(page, instructions, selected)
    if localization_catalog_hooks:
        require_localization_catalog_contract(page, instructions, selected)
    if range_sampling_hooks:
        require_range_sampling_contract(page, instructions, selected)
    if match_target_hooks:
        require_match_target_contract(page, instructions, selected)
    if match_selection_hooks:
        require_match_selection_contract(page, instructions, selected)
    if match_selection_support_hooks:
        require_match_selection_support_contract(page, instructions, selected)
    if actor_encounter_hooks:
        require_actor_encounter_contract(page, instructions, selected)
    if match_event_hooks:
        require_match_event_contract(page, instructions, selected)
    if actor_flags_hooks:
        require_actor_flags_contract(page, instructions, selected)
    if actor_effects_hooks:
        require_actor_effects_contract(page, instructions, selected)
    if actor_action_hooks:
        require_actor_action_contract(page, instructions, selected)
    if actor_policy_hooks:
        require_actor_policy_contract(page, instructions, selected)
    if target_acceptance_hooks:
        require_target_acceptance_contract(page, instructions, selected)
    if team_spatial_hooks:
        require_team_spatial_contract(page, instructions, selected)
    if pitch_distance_hooks:
        require_pitch_distance_contract(page, instructions, selected)
    if actor_order_hooks:
        require_actor_order_contract(page, instructions, selected)
    if movement_choice_hooks:
        require_movement_choice_contract(page, instructions, selected)
    if team_line_hooks:
        require_team_line_contract(page, instructions, selected)
    if ball_action_hooks:
        require_ball_action_contract(page, instructions, selected)
    if ball_contact_hooks:
        require_ball_contact_contract(page, instructions, selected)
    if match_discipline_hooks:
        require_match_discipline_contract(page, instructions, selected)
    if player_movement_hooks:
        require_player_movement_contract(page, instructions, selected)
    if actor_motion_hooks:
        require_actor_motion_contract(page, instructions, selected)
    if player_decision_hooks:
        require_player_decision_contract(page, instructions, selected)
    if record_query_hooks:
        require_record_query_contract(page, instructions, selected)
    if record_group_hooks:
        require_record_group_contract(page, instructions, selected)
    if aggregate_object_hooks:
        require_aggregate_object_contract(page, instructions, selected)
    tree_accesses = require_tree_mutation_contract(page, instructions, selected) if tree_mutation_hooks else ()
    utility_accesses = require_utility_object_contract(page, instructions, selected) if utility_object_hooks else ()
    if native_service_hooks:
        require_native_service_contract(page, instructions, selected)
    if local_temporaries:
        # Reject unsafe exports, including incoming scratch reads. Falling back
        # just for a consumer cannot recover a previous instruction's discarded
        # scratch writes. No completion manifest is emitted if any page fails.
        for item in instructions:
            LocalTemporaries.require_instruction_local_unique(item["ops"])
    # A bounded export may contain unrelated instructions from these pages.
    # Audit only when its commentary call/load is included; once included,
    # require the same complete context and fingerprint as the full export.
    page_addresses = {item["address"] for item in instructions}
    frame_accesses = page_addresses & REGISTER_FRAME_ACCESSES.keys() if register_frame_lowering and local_temporaries else set()
    expiry_accesses = (expiry_stack_accesses(instructions)
                       if page == EXPIRY_BAND.start >> 12 and local_temporaries and
                       not contract_terms_hooks and not native_leaf_lowering else {})
    staff_forwards = (staff_score_forwarded_loads(instructions)
                      if page == 0x101af and local_temporaries and not native_leaf_lowering else {})
    official_takeovers = MATCH_OFFICIAL_TAKEOVERS if match_official_hooks else frozenset()
    taken_over = ((TACTICS_TAKEOVERS if tactics_hooks else frozenset()) |
                  (MAIN_PROGRAM_TAKEOVERS if main_program_hooks else frozenset()) |
                  (PLAYER_STATS_TAKEOVERS if player_stats_hooks else frozenset()) |
                  (SHORTLIST_MANAGER_TAKEOVERS if shortlist_manager_hooks else frozenset()) |
                  (CONTRACT_MANAGER_TAKEOVERS if contract_manager_hooks else frozenset()) |
                  (SCREEN_MANAGER_TAKEOVERS if screen_manager_hooks else frozenset()) |
                  (DISPLAY_TAKEOVERS if display_hooks else frozenset()) |
                  (MATCH_PL_TAKEOVERS if match_pl_hooks else frozenset()) |
                  (MATCH_ENG_TAKEOVERS if match_eng_hooks else frozenset()) |
                  official_takeovers |
                  (CASH_TAKEOVERS if cash_hooks else frozenset()) |
                  (AWOL_TAKEOVERS if awol_hooks else frozenset()) |
                  (frozenset(STAFF_CONTRACTS_ENTRIES) if staff_contracts_hooks else frozenset()) |
                  (frozenset(SIMULATED_STATS_ENTRIES) if simulated_stats_hooks else frozenset()) |
                  frozenset(MATCH_DAY_DRIVER_ENTRIES) |
                  (frozenset(POR_SECOND_ENTRIES) if por_second_hooks else frozenset()) |
                  (frozenset(GER_FIRST_ENTRIES) if ger_first_hooks else frozenset()) |
                  (frozenset(AFRICAN_NATIONS_ENTRIES) if african_nations_hooks else frozenset()) |
                  (frozenset(BRA_NAT_SECOND_ENTRIES) if bra_nat_second_hooks else frozenset()) |
                  (frozenset(RB_GREECE_ENTRIES) if rb_greece_hooks else frozenset()) |
                  (frozenset(HALL_OF_FAME_ENTRIES) if hall_of_fame_hooks else frozenset()) |
                  (SIPRINT_TAKEOVERS if siprint_hooks else frozenset()) |
                  (DATABASE_TAKEOVERS if database_hooks else frozenset()) |
                  (MATCH_MAN_TAKEOVERS if match_man_hooks else frozenset()) |
                  (MANAGER_MANAGER_TAKEOVERS if manager_manager_hooks else frozenset()) |
                  (DISCIPLINE_TAKEOVERS if discipline_hooks else frozenset()) |
                  (TRANSFER_MANAGER_TAKEOVERS if transfer_manager_hooks else frozenset()) |
                  (frozenset(INJURY_UNIT_ENTRIES) if injury_unit_hooks else frozenset()))
    if nontrapping_divisions is None:
        # Equivalence references compile parts of pages: use the whole-program
        # proof, so they continue exactly where production does; without an
        # export, prove within the records generated.
        nontrapping_divisions = program_quotient_free_divisions()
    if nontrapping_divisions is None:
        records = {item["address"]: item for item in instructions}
        nontrapping_divisions = frozenset(
            address for address, item in records.items() if item["ops"] and item["ops"][0][0] == "INT_SDIV" and
            zero_divisor_quotient_unused(records.get, address, division_blocked_addresses()))
    transfer_hooks = guest_context_transfers and bool(page_addresses & {0x10772768, 0x10772774, 0x107727d4, 0x10772a94})
    if transfer_hooks:
        require_exception_runtime_contract(page, instructions)
    presentation_anchor = {0x101cc: 0x101cce38, 0x10203: 0x10203738}.get(page)
    if presentation_anchor in page_addresses or presentation_anchor in selected:
        require_match_presentation_context(page, instructions, selected)
    if page in MATCH_SPEED_PAGES:
        require_match_speed_context(page, instructions, selected)
    # Specialize accounting on selected UI/runtime pages while retaining
    # the exact finite-budget path used by validation and probes.
    match_hot_page = page in TURBO_PAGES
    transfer_page = None if native_leaf_lowering else page
    code = ['#include "aot_runtime.hpp"', "namespace cm::aot {",
            (f"template <bool Turbo, bool Finite> bool page_{page:x}_impl(State& s) {{" if match_hot_page
             else f"bool page_{page:x}(State& s) {{")]
    if native_sort8_hooks:
        require_sort8_page(page, instructions, selected)
        if NATIVE_SORT8_ENTRY in page_addresses:
            code.insert(1, '#include "native_sort8.hpp"')
    if native_record_field_hooks and page_addresses & (NATIVE_RECORD_FIELDS.keys() - (set(DATABASE_ENTRIES) if database_hooks else set())):
        code.insert(1, '#include "native_record_fields.hpp"')
    if frame_accesses or expiry_accesses:
        code.insert(1, '#include "guest_register_frame.hpp"')
    if transfer_hooks:
        code.insert(1, '#include "guest_context_transfer.hpp"')
    if register_context_hooks and page_addresses & set(REGISTER_CONTEXT_ENTRIES):
        code.insert(1, '#include "register_context_adapter.hpp"')
        code.insert(1, '#include "guest_context_transfer.hpp"')
    if stdlib_core_hooks and page_addresses & set(STDLIB_CORE_ENTRIES):
        code.insert(1, '#include "stdlib_core_adapter.hpp"')
    if time_runtime_hooks and page_addresses & set(TIME_RUNTIME_ENTRIES):
        code.insert(1, '#include "time_runtime_adapter.hpp"')
    if import_descriptor_hooks and page_addresses & set(IMPORT_DESCRIPTOR_ENTRIES):
        code.insert(1, '#include "import_descriptor_adapter.hpp"')
    if engine_initialization_hooks and page_addresses & set(ENGINE_INITIALIZATION_ENTRIES):
        code.insert(1, '#include "engine_initialization_adapter.hpp"')
    if record_history_hooks and page_addresses & set(RECORD_HISTORY_ENTRIES):
        code.insert(1, '#include "record_history_adapter.hpp"')
    if match_engine_hooks and page_addresses & set(MATCH_ENGINE_ENTRIES):
        code.insert(1, '#include "match_engine_adapter.hpp"')
    if match_actor_hooks and page_addresses & set(MATCH_ACTOR_ENTRIES):
        code.insert(1, '#include "match_actor_adapter.hpp"')
    if actor_construction_hooks and page_addresses & set(ACTOR_CONSTRUCTION_ENTRIES):
        code.insert(1, '#include "actor_construction_adapter.hpp"')
    if spatial_role_hooks and page_addresses & set(SPATIAL_ROLE_ENTRIES):
        code.insert(1, '#include "spatial_role_adapter.hpp"')
    if marking_pressure_hooks and page_addresses & set(MARKING_PRESSURE_ENTRIES):
        code.insert(1, '#include "marking_pressure_adapter.hpp"')
    if match_random_hooks and page_addresses & set(MATCH_RANDOM_ENTRIES):
        code.insert(1, '#include "match_random_adapter.hpp"')
    if actor_attributes_hooks and page_addresses & (set(ACTOR_ATTRIBUTES_ENTRIES) - taken_over):
        code.insert(1, '#include "actor_attributes_adapter.hpp"')
    if awol_records_hooks and page_addresses & (set(AWOL_RECORDS_ENTRIES) - taken_over):
        code.insert(1, '#include "awol_records_adapter.hpp"')
    if contract_query_hooks and page_addresses & set(CONTRACT_QUERY_ENTRIES):
        code.insert(1, '#include "contract_query_adapter.hpp"')
    if contract_storage_hooks and page_addresses & set(CONTRACT_STORAGE_ENTRIES):
        code.insert(1, '#include "contract_storage_adapter.hpp"')
    if contract_terms_hooks and page_addresses & set(CONTRACT_TERMS_ENTRIES):
        code.insert(1, '#include "contract_terms_adapter.hpp"')
    if contract_review_hooks and page_addresses & set(CONTRACT_REVIEW_ENTRIES):
        code.insert(1, '#include "contract_review_adapter.hpp"')
    if transfer_manager_hooks and page_addresses & set(TRANSFER_MANAGER_ENTRIES):
        code.insert(1, '#include "transfer_manager_adapter.hpp"')
    if transfer_offer_hooks and page_addresses & (set(TRANSFER_OFFER_ENTRIES) - taken_over):
        code.insert(1, '#include "transfer_offer_adapter.hpp"')
    if transfer_offer_unit_hooks and page_addresses & set(TRANSFER_OFFER_UNIT_ENTRIES):
        code.insert(1, '#include "transfer_offer_unit_adapter.hpp"')
    if injury_unit_hooks and page_addresses & set(INJURY_UNIT_ENTRIES):
        code.insert(1, '#include "injury_unit_adapter.hpp"')
    if finance_hooks and page_addresses & set(FINANCE_ENTRIES):
        code.insert(1, '#include "finance_adapter.hpp"')
    if human_manager_hooks and page_addresses & set(HUMAN_MANAGER_ENTRIES):
        code.insert(1, '#include "human_manager_adapter.hpp"')
    if fog_of_war_hooks and page_addresses & set(FOG_OF_WAR_ENTRIES):
        code.insert(1, '#include "fog_of_war_adapter.hpp"')
    if comp_hooks and page_addresses & set(COMP_ENTRIES):
        code.insert(1, '#include "comp_adapter.hpp"')
    if league_base_hooks and page_addresses & set(LEAGUE_BASE_ENTRIES):
        code.insert(1, '#include "league_base_adapter.hpp"')
    if cup_base_hooks and page_addresses & set(CUP_BASE_ENTRIES):
        code.insert(1, '#include "cup_base_adapter.hpp"')
    if comp_util_hooks and page_addresses & set(COMP_UTIL_HOOKED):
        code.insert(1, '#include "comp_util_adapter.hpp"')
    if player_regen_hooks and page_addresses & set(PLAYER_REGEN_HOOKED):
        code.insert(1, '#include "player_regen_adapter.hpp"')
    if game_unit_hooks and page_addresses & set(GAME_UNIT_HOOKED):
        code.insert(1, '#include "game_unit_adapter.hpp"')
    if font_engine_hooks and page_addresses & set(FONT_ENGINE_HOOKED):
        code.insert(1, '#include "font_engine_adapter.hpp"')
    if font_cpp_hooks and page_addresses & set(FONT_CPP_HOOKED):
        code.insert(1, '#include "font_cpp_adapter.hpp"')
    if graph_carbon_hooks and page_addresses & set(GRAPH_CARBON_HOOKED):
        code.insert(1, '#include "graph_carbon_adapter.hpp"')
    if assertion_hooks and page_addresses & set(ASSERTION_HOOKED):
        code.insert(1, '#include "assertion_adapter.hpp"')
    if league_engine_hooks and page_addresses & set(LEAGUE_ENGINE_HOOKED):
        code.insert(1, '#include "league_engine_adapter.hpp"')
    if cup_engine_hooks and page_addresses & set(CUP_ENGINE_HOOKED):
        code.insert(1, '#include "cup_engine_adapter.hpp"')
    if match_official_hooks and page_addresses & set(MATCH_OFFICIAL_HOOKED):
        code.insert(1, '#include "match_official_adapter.hpp"')
    if match_stats_hooks and page_addresses & set(MATCH_STATS_HOOKED):
        code.insert(1, '#include "match_stats_adapter.hpp"')
    if weather_hooks and page_addresses & set(WEATHER_HOOKED):
        code.insert(1, '#include "weather_adapter.hpp"')
    if comp_stats_hooks and page_addresses & set(COMP_STATS_HOOKED):
        code.insert(1, '#include "comp_stats_adapter.hpp"')
    if fix_man_hooks and page_addresses & set(FIX_MAN_HOOKED):
        code.insert(1, '#include "fix_man_adapter.hpp"')
    if display_hooks and page_addresses & set(DISPLAY_ENTRIES):
        code.insert(1, '#include "display_adapter.hpp"')
    if club_shortlist_storage_hooks and page_addresses & (set(CLUB_SHORTLIST_STORAGE_ENTRIES) - taken_over):
        code.insert(1, '#include "club_shortlist_storage_adapter.hpp"')
    if shortlist_category_hooks and page_addresses & (set(SHORTLIST_CATEGORY_ENTRIES) - taken_over):
        code.insert(1, '#include "shortlist_category_adapter.hpp"')
    if shortlist_links_hooks and page_addresses & (set(SHORTLIST_LINKS_ENTRIES) - taken_over):
        code.insert(1, '#include "shortlist_links_adapter.hpp"')
    if shortlist_recruitment_hooks and page_addresses & (set(SHORTLIST_RECRUITMENT_ENTRIES) - taken_over):
        code.insert(1, '#include "shortlist_recruitment_adapter.hpp"')
    if shortlist_assessment_hooks and page_addresses & (set(SHORTLIST_ASSESSMENT_ENTRIES) - taken_over):
        code.insert(1, '#include "shortlist_assessment_adapter.hpp"')
    if shortlist_quotation_hooks and page_addresses & (set(SHORTLIST_QUOTATION_ENTRIES) - taken_over):
        code.insert(1, '#include "shortlist_quotation_adapter.hpp"')
    if shortlist_policy_hooks and page_addresses & (set(SHORTLIST_POLICY_ENTRIES) - taken_over):
        code.insert(1, '#include "shortlist_policy_adapter.hpp"')
    if profile_qualification_hooks and page_addresses & (set(PROFILE_QUALIFICATION_ENTRIES) - taken_over):
        code.insert(1, '#include "profile_qualification_adapter.hpp"')
    if contract_draft_hooks and page_addresses & set(CONTRACT_DRAFT_ENTRIES):
        code.insert(1, '#include "contract_draft_adapter.hpp"')
    if contract_display_hooks and page_addresses & set(CONTRACT_DISPLAY_ENTRIES):
        code.insert(1, '#include "contract_display_adapter.hpp"')
    if money_value_hooks and page_addresses & (set(MONEY_VALUE_ENTRIES) - taken_over):
        code.insert(1, '#include "money_value_adapter.hpp"')
    if money_text_hooks and page_addresses & (set(MONEY_TEXT_ENTRIES) - taken_over):
        code.insert(1, '#include "money_text_adapter.hpp"')
    if money_configuration_hooks and page_addresses & (set(MONEY_CONFIGURATION_ENTRIES) - taken_over):
        code.insert(1, '#include "money_configuration_adapter.hpp"')
    if game_config_hooks and page_addresses & set(GAME_CONFIG_ENTRIES):
        code.insert(1, '#include "game_config_adapter.hpp"')
    if ruling_bodies_hooks and page_addresses & set(RULING_BODIES_ENTRIES):
        code.insert(1, '#include "ruling_bodies_adapter.hpp"')
    if preferences_actions_hooks and page_addresses & set(PREFERENCES_ACTIONS_ENTRIES):
        code.insert(1, '#include "preferences_actions_adapter.hpp"')
    if preferences_screen_hooks and page_addresses & set(PREFERENCES_SCREEN_ENTRIES):
        code.insert(1, '#include "preferences_screen_adapter.hpp"')
    if localization_lookup_hooks and page_addresses & set(LOCALIZATION_LOOKUP_ENTRIES):
        code.insert(1, '#include "localization_lookup_adapter.hpp"')
    if localization_format_hooks and page_addresses & set(LOCALIZATION_FORMAT_ENTRIES):
        code.insert(1, '#include "localization_format_adapter.hpp"')
    if localization_catalog_hooks and page_addresses & set(LOCALIZATION_CATALOG_ENTRIES):
        code.insert(1, '#include "localization_catalog_adapter.hpp"')
    if range_sampling_hooks and page_addresses & set(RANGE_SAMPLING_ENTRIES):
        code.insert(1, '#include "range_sampling_adapter.hpp"')
    if match_target_hooks and page_addresses & (set(MATCH_TARGET_ENTRIES) - taken_over):
        code.insert(1, '#include "match_target_adapter.hpp"')
    if match_selection_hooks and page_addresses & set(MATCH_SELECTION_ENTRIES):
        code.insert(1, '#include "match_selection_adapter.hpp"')
    if match_selection_support_hooks and page_addresses & set(MATCH_SELECTION_SUPPORT_ENTRIES):
        code.insert(1, '#include "match_selection_support_adapter.hpp"')
    if actor_encounter_hooks and page_addresses & set(ACTOR_ENCOUNTER_ENTRIES):
        code.insert(1, '#include "actor_encounter_adapter.hpp"')
    adapter_hooks = production_routes.adapter_hooks(page, instructions, selected, enabled_hooks)
    if match_event_hooks and page_addresses & set(MATCH_EVENT_ROUTES):
        code.insert(1, '#include "match_event_adapter.hpp"')
    if actor_flags_hooks and page_addresses & set(ACTOR_FLAGS_ENTRIES):
        code.insert(1, '#include "actor_flags_adapter.hpp"')
    if actor_effects_hooks and page_addresses & set(ACTOR_EFFECTS_ENTRIES):
        code.insert(1, '#include "actor_effects_adapter.hpp"')
    if actor_action_hooks and page_addresses & set(ACTOR_ACTION_ENTRIES):
        code.insert(1, '#include "actor_action_adapter.hpp"')
    if actor_policy_hooks and page_addresses & set(ACTOR_POLICY_ENTRIES):
        code.insert(1, '#include "actor_policy_adapter.hpp"')
    if target_acceptance_hooks and page_addresses & set(TARGET_ACCEPTANCE_ENTRIES):
        code.insert(1, '#include "target_acceptance_adapter.hpp"')
    if team_spatial_hooks and page_addresses & set(TEAM_SPATIAL_ENTRIES):
        code.insert(1, '#include "team_spatial_adapter.hpp"')
    if pitch_distance_hooks and page_addresses & set(PITCH_DISTANCE_ENTRIES):
        code.insert(1, '#include "pitch_distance_adapter.hpp"')
    if actor_order_hooks and page_addresses & set(ACTOR_ORDER_ENTRIES):
        code.insert(1, '#include "actor_order_adapter.hpp"')
    if movement_choice_hooks and page_addresses & set(MOVEMENT_CHOICE_ENTRIES):
        code.insert(1, '#include "movement_choice_adapter.hpp"')
    if team_line_hooks and page_addresses & set(TEAM_LINE_ENTRIES):
        code.insert(1, '#include "team_line_adapter.hpp"')
    if ball_action_hooks and page_addresses & set(BALL_ACTION_ENTRIES):
        code.insert(1, '#include "ball_action_adapter.hpp"')
    if ball_contact_hooks and page_addresses & set(BALL_CONTACT_ENTRIES):
        code.insert(1, '#include "ball_contact_adapter.hpp"')
    if match_discipline_hooks and page_addresses & (set(MATCH_DISCIPLINE_ENTRIES) - official_takeovers):
        code.insert(1, '#include "match_discipline_adapter.hpp"')
    if player_movement_hooks and page_addresses & set(PLAYER_MOVEMENT_ENTRIES):
        code.insert(1, '#include "player_movement_adapter.hpp"')
    if actor_motion_hooks and page_addresses & set(ACTOR_MOTION_ENTRIES):
        code.insert(1, '#include "actor_motion_adapter.hpp"')
    if player_decision_hooks and page_addresses & set(PLAYER_DECISION_ENTRIES):
        code.insert(1, '#include "player_decision_adapter.hpp"')
    if record_query_hooks and page_addresses & set(RECORD_QUERY_ENTRIES):
        code.insert(1, '#include "record_query_adapter.hpp"')
    if record_group_hooks and page_addresses & set(RECORD_GROUP_ENTRIES):
        code.insert(1, '#include "record_group_adapter.hpp"')
    if aggregate_object_hooks and page_addresses & set(AGGREGATE_OBJECT_ENTRIES):
        code.insert(1, '#include "aggregate_object_adapter.hpp"')
    if tree_mutation_hooks and page_addresses & set(TREE_MUTATION_ENTRIES):
        code.insert(1, '#include "tree_mutation_adapter.hpp"')
    if utility_object_hooks and page_addresses & set(UTILITY_OBJECT_ENTRIES):
        code.insert(1, '#include "utility_object_adapter.hpp"')
    if native_service_hooks and page_addresses & set(NATIVE_SERVICE_ENTRIES):
        code.insert(1, '#include "native_service_adapter.hpp"')
    if any(op[0] == 'CALLOTHER' for item in instructions for op in item['ops']):
        code.insert(1, '#include "vector_context.hpp"')
    if match_hot_page:
        if page == 0x10773 and (0x10773870 in page_addresses or 0x10773870 in selected):
            require_unsigned_division_routine(instructions, selected)
            if not compiler_arithmetic_hooks:
                code.insert(1, '#include "unsigned_division.hpp"')
                code.append("if constexpr (Turbo) if (!match_pc_profile_enabled() && try_fast_unsigned_division(s)) return true;")
        code.append("MatchPageCounter<Turbo, Finite> counter(s);")
    if page == 0x10203:
        code.insert(1, '#include "match_presentation.hpp"')
    if page_addresses & PROFILE_BOUNDARIES.keys():
        code.insert(1, '#include "profiling.hpp"')
    if page_addresses & (set(FIND_LIST_TITLE_READS) | set(FIND_LIST_FILTERS)):
        code.insert(1, '#include "find_screens_fixups.hpp"')
    if page_addresses & set(PROFILE_OFFER_READS):
        code.insert(1, '#include "staff_screens_fixups.hpp"')
    if page in MATCH_SPEED_PAGES:
        code.insert(1, '#include "match_speed.hpp"')
    if page in (0x100ac, 0x100ad, 0x100ae, 0x100af,
                0x102a5, 0x10343, 0x10345, 0x10346, 0x1034b, 0x1034c, 0x1034d):
        code.insert(1, '#include "platform.hpp"')
    if page in (0x1001f, 0x1028b, 0x1028c, 0x1028d, 0x102a1, 0x102a3, 0x102a5, 0x101cc, 0x10023, 0x10036, 0x1038c, 0x103a7):
        code.insert(1, '#include "match_debugging.hpp"')
    if page == 0x10345:
        code.insert(1, '#include "debug_match_results.hpp"')
    if page in (0x1048a, 0x104a8):
        code.insert(1, '#include "english_competition_rules.hpp"')
    forced_purchase_branches = {
        # The CPU seller's decision, the player's willingness to negotiate,
        # and the seller's board review during completion.
        0x103ee4c0: ("lwz r4,0x0(r16)", 0x103ee4e4, "forced_purchase_for_seller(s, s.r<4>(88), s.r<4>(112))"),
        0x103e4910: ("bge 0x103e49fc", 0x103e49fc, "forced_purchase_for_seller(s, s.r<4>(116), s.r<4>(80))"),
        0x103f9f20: ("or r3,r21,r21", 0x103f9f88, "forced_purchase_for_seller(s, s.r<4>(88), s.r<4>(120))"),
    }
    if page_addresses & (forced_purchase_branches.keys() | {0x10345bb0, 0x10346bc0}):
        code.insert(1, '#include "debug_force_purchase.hpp"')
    if page_addresses & {0x10345bb0, 0x10346bc0}:
        code.insert(1, '#include "debug_force_staff_signing.hpp"')
    if page == 0x10331:
        code.insert(1, '#include "calendar_adapter.hpp"')
    if page in (0x10747, 0x1077b):
        code.insert(1, '#include "rng_core_adapter.hpp"')
    if page in (0x10712, 0x10713):
        code.insert(1, '#include "background_selection_adapter.hpp"')
    if page in (0x1074d, 0x1074e):
        code.insert(1, '#include "collection_lookup_adapter.hpp"')
    if list_search_hooks and LIST_SEARCH_ENTRY in page_addresses and not (manager_manager_hooks and LIST_SEARCH_ENTRY in MANAGER_MANAGER_ENTRIES):
        code.insert(1, '#include "list_search.hpp"')
    if tactics_hooks and page_addresses & set(TACTICS_ENTRIES):
        code.insert(1, '#include "tactics_adapter.hpp"')
    if main_program_hooks and page_addresses & set(MAIN_PROGRAM_ENTRIES):
        code.insert(1, '#include "main_program_adapter.hpp"')
    if match_pl_hooks and page_addresses & set(MATCH_PL_ENTRIES):
        code.insert(1, '#include "match_pl_adapter.hpp"')
    if match_eng_hooks and page_addresses & set(MATCH_ENG_ENTRIES):
        code.insert(1, '#include "match_eng_adapter.hpp"')
    if club_records_hooks and page_addresses & set(CLUB_RECORDS_ENTRIES):
        code.insert(1, '#include "club_records_adapter.hpp"')
    if club_history_hooks and page_addresses & set(CLUB_HISTORY_ENTRIES):
        code.insert(1, '#include "club_history_adapter.hpp"')
    if screen_manager_hooks and page_addresses & set(SCREEN_MANAGER_ENTRIES):
        code.insert(1, '#include "screen_manager_adapter.hpp"')
    if news_hooks and page_addresses & set(NEWS_ENTRIES):
        code.insert(1, '#include "news_adapter.hpp"')
    if contract_screens_hooks and page_addresses & set(CONTRACT_SCREENS_ENTRIES):
        code.insert(1, '#include "contract_screens_adapter.hpp"')
    if news_screens_hooks and page_addresses & set(NEWS_SCREENS_ENTRIES):
        code.insert(1, '#include "news_screens_adapter.hpp"')
    if cash_hooks and page_addresses & set(CASH_ENTRIES):
        code.insert(1, '#include "cash_adapter.hpp"')
    if awol_hooks and page_addresses & set(AWOL_ENTRIES):
        code.insert(1, '#include "awol_adapter.hpp"')
    if fifa_rankings_hooks and page_addresses & set(FIFA_RANKINGS_ENTRIES):
        code.insert(1, '#include "fifa_rankings_adapter.hpp"')
    if page_addresses & set(MATCH_DAY_DRIVER_ENTRIES):
        code.insert(1, '#include "match_day_driver.hpp"')
    if simulated_stats_hooks and page_addresses & set(SIMULATED_STATS_ENTRIES):
        code.insert(1, '#include "simulated_stats_adapter.hpp"')
    if por_second_hooks and page_addresses & set(POR_SECOND_ENTRIES):
        code.insert(1, '#include "por_second_adapter.hpp"')
    if ger_first_hooks and page_addresses & set(GER_FIRST_ENTRIES):
        code.insert(1, '#include "ger_first_adapter.hpp"')
    if african_nations_hooks and page_addresses & set(AFRICAN_NATIONS_ENTRIES):
        code.insert(1, '#include "african_nations_adapter.hpp"')
    if national_teams_hooks and page_addresses & set(NATIONAL_TEAMS_ENTRIES):
        code.insert(1, '#include "national_teams_adapter.hpp"')
    if hall_of_fame_hooks and page_addresses & set(HALL_OF_FAME_ENTRIES):
        code.insert(1, '#include "hall_of_fame_adapter.hpp"')
    if rb_greece_hooks and page_addresses & set(RB_GREECE_ENTRIES):
        code.insert(1, '#include "rb_greece_adapter.hpp"')
    if bra_nat_second_hooks and page_addresses & set(BRA_NAT_SECOND_ENTRIES):
        code.insert(1, '#include "bra_nat_second_adapter.hpp"')
    if staff_contracts_hooks and page_addresses & set(STAFF_CONTRACTS_ENTRIES):
        code.insert(1, '#include "staff_contracts_adapter.hpp"')
    if siprint_hooks and page_addresses & set(SIPRINT_ENTRIES):
        code.insert(1, '#include "siprint_adapter.hpp"')
    if database_hooks and page_addresses & set(DATABASE_ENTRIES):
        code.insert(1, '#include "database_adapter.hpp"')
    if match_man_hooks and page_addresses & set(MATCH_MAN_ENTRIES):
        code.insert(1, '#include "match_man_adapter.hpp"')
    if manager_manager_hooks and page_addresses & set(MANAGER_MANAGER_ENTRIES):
        code.insert(1, '#include "manager_manager_adapter.hpp"')
    if discipline_hooks and page_addresses & set(DISCIPLINE_ENTRIES):
        code.insert(1, '#include "discipline_adapter.hpp"')
    if cup_stage_hooks and page_addresses & set(CUP_STAGE_ENTRIES):
        code.insert(1, '#include "cup_stage_adapter.hpp"')
    if db_files_hooks and page_addresses & set(DB_FILES_ENTRIES):
        code.insert(1, '#include "db_files_adapter.hpp"')
    if international_awards_hooks and page_addresses & set(INTERNATIONAL_AWARDS_ENTRIES):
        code.insert(1, '#include "international_awards_adapter.hpp"')
    if nation_awards_hooks and page_addresses & set(NATION_AWARDS_ENTRIES):
        code.insert(1, '#include "nation_awards_adapter.hpp"')
    if award_manager_hooks and page_addresses & set(AWARD_MANAGER_ENTRIES):
        code.insert(1, '#include "award_manager_adapter.hpp"')
    if award_shortlist_hooks and page_addresses & set(AWARD_SHORTLIST_ENTRIES):
        code.insert(1, '#include "award_shortlist_adapter.hpp"')
    if dispute_hooks and page_addresses & set(DISPUTE_ENTRIES):
        code.insert(1, '#include "dispute_adapter.hpp"')
    if transfer_screens_hooks and page_addresses & set(TRANSFER_SCREENS_ENTRIES):
        code.insert(1, '#include "transfer_screens_adapter.hpp"')
    if oceania_nations_hooks and page_addresses & set(OCEANIA_NATIONS_ENTRIES):
        code.insert(1, '#include "oceania_nations_adapter.hpp"')
    if euro_champ_qual_hooks and page_addresses & set(EURO_CHAMP_QUAL_ENTRIES):
        code.insert(1, '#include "euro_champ_qual_adapter.hpp"')
    if competition_retirement_hooks and page in (0x1034f, 0x10345, 0x10482, 0x10131, 0x1048a, 0x1049d, 0x102a9):
        code.insert(1, '#include "inter_amer_cup_retirement.hpp"')
    if inter_amer_cup_hooks and page_addresses & set(INTER_AMER_CUP_ENTRIES):
        code.insert(1, '#include "inter_amer_cup_adapter.hpp"')
    if pol_cup_hooks and page_addresses & set(POL_CUP_ENTRIES):
        code.insert(1, '#include "pol_cup_adapter.hpp"')
    if qsort4x_hooks and page_addresses & set(QSORT4X_ENTRIES):
        code.insert(1, '#include "qsort4x_adapter.hpp"')
    if date_hooks and page_addresses & set(DATE_ENTRIES):
        code.insert(1, '#include "date_adapter.hpp"')
    if bra_reg_central_hooks and page_addresses & set(BRA_REG_CENTRAL_ENTRIES):
        code.insert(1, '#include "bra_reg_central_adapter.hpp"')
    if bra_reg_parana_hooks and page_addresses & set(BRA_REG_PARANA_ENTRIES):
        code.insert(1, '#include "bra_reg_parana_adapter.hpp"')
    if bra_reg_gaucho_hooks and page_addresses & set(BRA_REG_GAUCHO_ENTRIES):
        code.insert(1, '#include "bra_reg_gaucho_adapter.hpp"')
    if european_cup_hooks and page_addresses & set(EUROPEAN_CUP_ENTRIES):
        code.insert(1, '#include "european_cup_adapter.hpp"')
    if media_hooks and page_addresses & set(MEDIA_ENTRIES):
        code.insert(1, '#include "media_adapter.hpp"')
    if utils_hooks and page_addresses & set(UTILS_HOOKED_ENTRIES):
        code.insert(1, '#include "utils_adapter.hpp"')
    if file_screens_hooks and page_addresses & set(FILE_SCREENS_ENTRIES):
        code.insert(1, '#include "file_screens_adapter.hpp"')
    if contract_manager_hooks and page_addresses & set(CONTRACT_MANAGER_ENTRIES):
        code.insert(1, '#include "contract_manager_adapter.hpp"')
    if player_stats_hooks and page_addresses & set(PLAYER_STATS_ENTRIES):
        code.insert(1, '#include "player_stats_adapter.hpp"')
    if shortlist_manager_hooks and page_addresses & set(SHORTLIST_MANAGER_ENTRIES):
        code.insert(1, '#include "shortlist_manager_adapter.hpp"')
    if string_core_hooks and any(a in selected for a in STRING_CORE_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "string_core_adapter.hpp"')
    if any(a in selected for a in MEMORY_PRIMITIVES_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "memory_primitives_adapter.hpp"')
    if integer_parsing_hooks and any(a in selected for a in INTEGER_PARSING_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "integer_parsing_adapter.hpp"')
    if any(a in selected for a in FORMATTED_INPUT_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "formatted_input_adapter.hpp"')
    if any(a in selected for a in CHARACTER_CONVERSION_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "character_conversion_adapter.hpp"')
    if floating_input_hooks and any(a in selected for a in FLOATING_INPUT_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "floating_input_adapter.hpp"')
    if formatted_output_hooks and any(a in selected for a in (*FORMATTED_OUTPUT_ENTRIES,0x10779ed8) if a >> 12 == page):
        code.insert(1, '#include "formatted_output_adapter.hpp"')
    if allocator_hooks and any(a in selected for a in ALLOCATOR_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "allocator_adapter.hpp"')
    if stream_buffer_hooks and any(a in selected for a in STREAM_BUFFER_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "stream_buffer_adapter.hpp"')
    if stream_io_hooks and any(a in selected for a in STREAM_IO_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "stream_io_adapter.hpp"')
    if file_controller_hooks and any(a in selected for a in FILE_CONTROLLER_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "file_controller_adapter.hpp"')
    if any(a in selected for a in FILE_PATH_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "file_path_adapter.hpp"')
    if any(a in selected for a in RUNTIME_LIFECYCLE_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "runtime_lifecycle_adapter.hpp"')
    if any(a in selected for a in CODE_FRAGMENT_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "code_fragment_adapter.hpp"')
    if any(a in selected for a in CPP_OBJECT_STORAGE_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "cpp_object_storage_adapter.hpp"')
    if exception_runtime_hooks and any(a in selected for a in (*EXCEPTION_RUNTIME_ENTRIES, 0x107724f4) if a >> 12 == page):
        code.insert(1, '#include "exception_runtime_adapter.hpp"')
    if compiler_arithmetic_hooks and any(a in selected for a in COMPILER_ARITHMETIC_ENTRIES if a >> 12 == page):
        code.insert(1, '#include "compiler_arithmetic_adapter.hpp"')
    if page == 0x10119:
        code.insert(1, '#include "season_reference.hpp"')
    if any(a >> 12 == page for a in NATIVE_DRAWING_BOUNDARIES):
        code.insert(1, '#include "native_drawing.hpp"')
    if any(a >> 12 == page for a in (*ADAPTIVE_GUI_INSTRUCTIONS, ADAPTIVE_BACKGROUND_BOUNDARY)):
        code.insert(1, '#include "adaptive_gui.hpp"')
    if any(a >> 12 == page for a in RESTART_CALLS):
        code.insert(1, '#include "restart_game.hpp"')
    if any(a >> 12 == page for a in HOLIDAY_RETURN_HOOKS):
        code.insert(1, '#include "holiday_return.hpp"')
    if staff_forwards:
        code.insert(1, '#include "staff_score_stack.hpp"')
        code.append("bool staff_stack_forwarding = can_forward_staff_score_stack(s);")
    if expiry_accesses:
        size = EXPIRY_STACK_SIZE
        code.append("const auto expiry_sp = std::uint32_t(s.r<4>(4));")
        code.append(f"auto* const expiry_scratch = s.pc == 0x{EXPIRY_BAND.start:x} && "
                    f"s.budget == UINT64_MAX && expiry_sp >= {size}"
                    f" ? GuestRegisterFrame::unobserved_scratch(s.memory, expiry_sp - {size}, {size}) : nullptr;")
    code.append("switch (s.pc) {")
    if any(item["assembly"].startswith("fctiwz ") for item in instructions):
        code.insert(1, '#include "floating_point.hpp"')
    if any(fused_mnemonic(item) for item in instructions):
        code.insert(1, '#include "fused_multiply_add.hpp"')
    if match_hot_page:
        code.insert(1, '#include "match_turbo.hpp"')
        code.insert(1, '#include "match_replay.hpp"')
    if page == 0x1071a:
        code.insert(1, '#include "control_cursor.hpp"')
    if page in (0x1014d, 0x1015b, 0x1015d, 0x10335, 0x10336, 0x10343):
        code.insert(1, '#include "database_seasons.hpp"')
    # CRO_A1 changes between editions. Preserve the original entry or instruction
    # when the selected league uses the CM01/02 format.
    croatian_first_sites = {
        0x106dae28: "lwz r3,0x138(r1)",  # constructor after loading a saved league
        0x106db190: "mfspr r0,LR",       # calendar
        0x106dbcd4: "li r0,0x10",        # entrant count
        0x106dbde0: "li r4,0x7530",      # prize seed
        0x106dbe20: "mfspr r0,LR",       # season configuration
        0x106dbf10: "mfspr r0,LR",       # season transition
        0x106dc240: "mfspr r0,LR",       # playoff creation
        0x106dc5c0: "mfspr r0,LR",       # qualification places
        0x106dccc0: "mfspr r0,LR",       # exchange between divisions
        0x106dcf20: "mfspr r0,LR",       # daily update
        0x1057ea40: "lwz r3,0xc(r3)",    # split-table comparator descriptor
    }
    croatian_country_sites = {
        0x10350c88: "stw r5,0xc(r25)", 0x10350d5c: "lwz r5,-0x6a44(r2)",
        0x10350d84: "bl 0x10773520", 0x10350df0: "stw r28,0xc(r6)",
        0x10350df4: "li r6,0x7d1",
        0x106ae950: "lwz r30,-0x6a44(r2)", 0x106ae96c: "li r0,0x9",
        0x106aebfc: "bl 0x10773520",
        0x106aed20: "lwz r31,-0x6a44(r2)", 0x106aee6c: "li r0,-0x1",
    }
    croatian_second_sites = {
        0x106dd4b0: "mfspr r0,LR", 0x106de140: "mfspr r0,LR",
        0x106ddfe0: "lwz r27,-0x6a44(r2)", 0x106ddff4: "li r0,0x10",
        0x106de11c: "li r5,0x0", 0x106deca0: "mfspr r0,LR",
        0x106de840: "mfspr r0,LR", 0x106de4c0: "mfspr r0,LR",
    }
    if croatian_entries & page_addresses:
        code.insert(1, '#include "croatia_cup.hpp"')
    if SUPER_CUP_BOUNDARIES.keys() & page_addresses:
        code.insert(1, '#include "croatia_super_cup.hpp"')
    croatian_hooks = {}
    for namespace, sites in (("croatia_first", croatian_first_sites), ("croatia_second", croatian_second_sites),
                             ("croatia_country", croatian_country_sites),):
        if sites.keys() & page_addresses:
            code.insert(1, f'#include "{namespace}.hpp"')
            croatian_hooks.update({pc: (namespace, expected) for pc, expected in sites.items()})
    if page in (0x10351, 0x104c6, 0x104c7):
        code.insert(1, '#include "season_competition_rules.hpp"')
    if any(item["address"] == 0x10774c24 for item in instructions):
        code.insert(1, '#include "allocator_bridge.hpp"')
    for item in instructions:
        a = item["address"]
        code.append(f"case 0x{a:x}: goto i_{a:x};")
    code.extend(["default: return false;", "}"])
    hooked, isolated, special = set(), set(HOST_OBSERVED_INSTRUCTIONS), set()
    quick_save_hooks = {
        0x102a5584: ("beq 0x102a5784", "if (s.platform && s.platform->quick_save_pending(s)) goto i_102a5588;"),
        0x102a55b4: ("bne 0x102a5784", "if (s.platform && s.platform->quick_save_pending(s)) goto i_102a55b8;"),
        0x102a5668: ("blt 0x102a5784", "if (s.platform && s.platform->quick_save_pending(s)) goto i_102a566c;"),
        0x102a5688: ("addi r3,r1,0x133c", "if (s.platform && !s.platform->quick_save_prepare_path(s)) goto i_102a5784;"),
        0x102a5690: ("bl 0x1034ba30", "if (s.platform && s.platform->quick_save_call_dispatcher_writer(s)) goto i_102a5694;"),
        0x10346bc0: ("mfspr r0,LR", "if (s.platform) s.platform->quick_save_load_begin(s);"),
        0x1034ba18: ("lwz r0,0x2078(r1)", "if (s.platform) s.platform->quick_save_load_end(s);"),
        # Past the last exit that returns to the running career: the loader
        # frees the current tables next (bl 0x100a4e50) and loads the save's.
        0x10346dd4: ("lwz r3,-0x7b98(r2)", "if (s.platform) s.platform->career_database_replaced();"),
        # The loader's second pass has just extracted the save's temporary members.
        0x10346ee8: ("extsb. r0,r3", "if (s.platform) s.platform->career_members_extracted(s);"),
        0x1034ba30: ("mfspr r0,LR", "if (s.platform && !s.platform->quick_save_write_begin(s)) { s.wr<4>(12, 0); s.pc = std::uint32_t(s.r<4>(4128)); return true; }"),
        0x1034ddb8: ("beq 0x1034de50", "if (s.platform) s.platform->quick_save_write_mode(s);"),
        0x1034de50: ("lhz r0,0x2(r14)", "if (s.platform) s.platform->quick_save_write_renamed(s);"),
        0x1034de8c: ("lwz r0,0x1798(r1)", "if (s.platform) s.platform->quick_save_write_end(s);"),
    }
    # The writer and its base-save helper show progress through the local
    # screen even when the active view is a client/modal screen. Quiet saves
    # skip only these known progress calls; alerts remain fully interactive.
    quick_save_progress_calls = {
        0x1034bd38, 0x1034c83c, 0x1034c8cc, 0x1034c95c, 0x1034c9ec,
        0x1034ca88, 0x1034cb18, 0x1034cba8, 0x1034cc38, 0x1034ccc8,
        0x1034cd58, 0x1034cde8, 0x1034ce78, 0x1034cf08, 0x1034cf98,
        0x1034d028, 0x1034d0b0, 0x1034d140, 0x1034d1d0, 0x1034d260,
        0x1034d2f0, 0x1034d380, 0x1034d410, 0x1034d4a0, 0x1034d530,
        0x1034d610, 0x1034d6a0, 0x1034d730, 0x1034d7c0, 0x1034d850,
        0x1034d8e0, 0x1034d978, 0x1034da08, 0x1034da98, 0x1034db28,
        0x1034dbb8, 0x1034dc48,
        0x100ac028, 0x100ac058, 0x100ac2a0, 0x100ac4e8, 0x100ac730,
        0x100ac978, 0x100acbcc, 0x100ace20, 0x100ad080, 0x100ad2d4,
        0x100ad528, 0x100ad790, 0x100ada6c, 0x100adcc0, 0x100adf20,
        0x100ae174, 0x100ae3c8, 0x100ae61c, 0x100ae870, 0x100aeac8,
        0x100aed90, 0x100af034, 0x100af2d8, 0x100af51c,
    }
    for item in instructions:
        a = item["address"]
        code.append(f"i_{a:x}: // {item['assembly']}")
        hooks_start = len(code)
        if a in croatian_entries:
            code.append(f"s.step(0x{a:x});")
            code.append(f"return croatia_cup::dispatch(s, 0x{a:x});")
            isolated.add(a)
            continue
        if a in PROFILE_BOUNDARIES:
            code.append(profiling_hook(a, item["assembly"]))
            isolated.add(a)
        if a == 0x104a8518:
            if item["assembly"] != "li r3,0x1":
                raise ValueError("League successful-load boundary changed")
            code.append("{ guest::Cpu c(s); english_rules::premier_bench(c, c.r(27)); }")
            isolated.add(a)
        if a == 0x1048aa94:
            if item["assembly"] != "lwz r0,0x138(r1)":
                raise ValueError("Fixture successful-read boundary changed")
            code.append("{ guest::Cpu c(s); english_rules::loaded_premier_fixture(c, c.sp() + 0x12c); }")
            isolated.add(a)
        if a in RESTART_CALLS:
            if item["assembly"] != RESTART_CALLS[a] or a + 4 not in page_addresses:
                raise ValueError(f"Restart call changed at {a:x}")
            code.append(f"if (restart_game(s, 0x{a:x})) goto i_{a + 4:x};")
            isolated.add(a)
        if a in HOLIDAY_RETURN_HOOKS:
            assembly, call = HOLIDAY_RETURN_HOOKS[a]
            if item["assembly"] != assembly:
                raise ValueError(f"Holiday return instruction changed at {a:x}")
            if "goto " in call and int(call.rsplit("i_", 1)[1].rstrip("; }"), 16) not in page_addresses:
                raise ValueError(f"Holiday return jump leaves the page at {a:x}")
            code.append(call)
            isolated.add(a)
        if a in ADAPTIVE_GUI_INSTRUCTIONS:
            if item["assembly"] != ADAPTIVE_GUI_INSTRUCTIONS[a] or a + 4 not in page_addresses:
                raise ValueError(f"Adaptive canvas instruction changed at {a:x}")
            code.append(f"if (adaptive_gui_instruction(s, 0x{a:x})) goto i_{a + 4:x};")
            isolated.add(a)
        if a == ADAPTIVE_BACKGROUND_BOUNDARY:
            if item["assembly"] != "addis r29,r24,0x13":
                raise ValueError("Adaptive background draw boundary changed")
            code.append("draw_adaptive_background(s);")
            isolated.add(a)
        if a in quick_save_progress_calls:
            if item["assembly"] != "bl 0x10743120" or a + 4 not in page_addresses:
                raise ValueError(f"Quick-save progress boundary changed at {a:x}")
            code.append(f"if (s.platform && s.platform->quick_save_quiet_progress()) {{ s.wr<4>(2440, s.r<4>(8)); s.wr<4>(4128, 0x{a + 4:x}); goto i_{a + 4:x}; }}")
        if a == 0x1015bc50:
            if item["assembly"] != "mfspr r0,LR":
                raise ValueError("Nation symbolic-index mapper changed")
            code.append("database_season_nation_index_name(s);")
            isolated.add(a)
        if a == 0x1014d560:
            if item["assembly"] != "mfspr r0,LR":
                raise ValueError("Database symbolic-index initialization changed")
            code.append("database_season_index_begin(s);")
            isolated.add(a)
        if a == 0x1015d900:
            if item["assembly"] != "mfspr r0,LR":
                raise ValueError("Competition symbolic-index mapper changed")
            code.append("database_season_competition_index_name(s);")
            isolated.add(a)
        if a == 0x1015bbb0:
            if item["assembly"] != "mfspr r0,LR":
                raise ValueError("Missing symbolic-index diagnostic changed")
            code.append("if (database_season_optional_index(s)) { s.pc = s.r<4>(4128); return true; }")
            isolated.add(a)
        if a == 0x10335f9c:
            if item["assembly"] != "cmplwi r17,0x0":
                raise ValueError("League-selection row boundary changed")
            code.append("database_season_filter_league_row(s);")
            isolated.add(a)
        if a in (0x103361f8, 0x10336284, 0x10336508, 0x103365ac):
            # The league selection builder's four reads of 0x10192d60's answer (new_game_defaults.cpp).
            if item["assembly"] != "extsb. r0,r3":
                raise ValueError("League-selection lower-divisions boundary changed")
            code.append("new_game_hide_conference_toggle(s);")
            isolated.add(a)
        if a == 0x103511cc:
            if item["assembly"] != "li r4,0x1":
                raise ValueError("England competition allocation boundary changed")
            code.append("reserve_cm0001_conference_cup_slot(s);")
            isolated.add(a)
        if a == 0x103514dc:
            if item["assembly"] != "addi r3,r1,0x38" or 0x10351520 not in page_addresses:
                raise ValueError("England competition publication boundary changed")
            code.append("if (append_cm0001_conference_cup(s)) return true;")
            isolated.add(a)
        if a == 0x104c6a00:
            if item["assembly"] != "lwz r3,0x108(r1)" or 0x104c6bec not in page_addresses:
                raise ValueError("English cup load boundary changed")
            code.append("if (skip_missing_saved_conference_cup(s)) return true;")
            isolated.add(a)
        if a == 0x104c6db0:
            if item["assembly"] != "lha r9,0x40(r30)":
                raise ValueError("English cup calendar allocation boundary changed")
            code.append("if (apply_cm0001_conference_cup_rounds(s)) return true;")
            isolated.add(a)
        if a == 0x104c71a8:
            if item["assembly"] != "bl 0x10775130":
                raise ValueError("English cup entrant allocation boundary changed")
            code.append("size_cm0001_conference_cup_entrants(s);")
            isolated.add(a)
        if a == 0x104c7214:
            if item["assembly"] != "lwz r4,0x0(r28)" or not {0x104c73d8, 0x104c746c} <= page_addresses:
                raise ValueError("FA Trophy qualifier selection boundary changed")
            code.append("if (apply_cm0001_conference_cup_entrants(s)) return true;")
            code.append("if (apply_cm0001_fa_trophy_qualifiers(s)) return true;")
            isolated.add(a)
        if a in croatian_hooks:
            namespace, expected = croatian_hooks[a]
            if item["assembly"] != expected:
                raise ValueError(f"Croatian competition boundary changed at {a:x}")
            code.append(f"if ({namespace}::dispatch(s, 0x{a:x})) return true;")
            isolated.add(a)
        if a in SUPER_CUP_BOUNDARIES:
            expected, hook = SUPER_CUP_BOUNDARIES[a]
            if item["assembly"] != expected:
                raise ValueError(f"Croatian Super Cup boundary changed at {a:x}")
            code.append(hook)
            isolated.add(a)
        if a == 0x10343630:
            if item["assembly"] != "mfspr r0,LR":
                raise ValueError("Fresh-world setup boundary changed")
            code.append("database_season_limit_leagues(s);")
            code.append("new_game_english_conference(s);")
            code.append("if (s.platform) s.platform->career_started();")
            isolated.add(a)
        if a in quick_save_hooks:
            expected, hook = quick_save_hooks[a]
            if item["assembly"] != expected:
                raise ValueError(f"Quick-save original boundary changed at {a:x}")
            if a in (0x102a5584, 0x102a55b4, 0x102a5668, 0x102a5690) and a + 4 not in page_addresses:
                raise ValueError(f"Incomplete quick-save dispatcher boundary at {a:x}")
            if a == 0x102a5688 and 0x102a5784 not in page_addresses:
                raise ValueError("Incomplete quick-save failure boundary")
            code.append(hook)
        if competition_retirement_hooks and a == 0x10482ca0:
            if item["assembly"] != "mfspr r0,LR":
                raise ValueError("Retired cup daily entry no longer matches the audited release")
            code.append("if (inter_amer_cup_skip_daily(s)) return true;")
            isolated.add(a)
        if native_sort8_hooks and a == NATIVE_SORT8_ENTRY:
            code.append("if (try_native_sort8(s)) return true;")
        # A DATABASE.CPP owner supersedes the register-promoted lowering of
        # the same leaf: its hook alone routes the entry (the lowering stays
        # generated for native_record_fields' own checks).
        if native_record_field_hooks and a in NATIVE_RECORD_FIELDS and not (database_hooks and a in DATABASE_ENTRIES):
            code.append(f"if (try_native_record_fields(s, 0x{a:x})) return true;")
        if a in (0x1028d04c, 0x1028d0cc):
            if item["assembly"] != "bl 0x10719740":
                raise ValueError("Original first match-speed control changed")
            code.append("insert_turbo_match_speed(s);")
        if a == 0x1028d558:
            code.append("if (finish_turbo_match_speed_menu(s)) return true;")
        if a == 0x102a1258:
            if item["assembly"] != "stw r0,0x44(r1)":
                raise ValueError("Career sidebar row count boundary changed")
            code.append("if (native_debugging_available()) s.wr<4>(40, 14);")
        if a == 0x102a3dec:
            if item["assembly"] != "or r3,r27,r27":
                raise ValueError("Career sidebar boundary changed")
            code.append("append_debugging_sidebar(s);")
        if a == 0x102a54b0:
            code.append("if (dispatch_debugging_sidebar(s)) return true;")
        if a == 0x1028b75c:
            if item["assembly"] != "li r13,0xaa":
                raise ValueError("Fixture Competition button boundary changed")
            code.append("append_fixture_debugging_controls(s);")
        if a == 0x1028bb08:
            if item["assembly"] != "or r3,r30,r30":
                raise ValueError("Fixture row loop boundary changed")
            code.append("append_fixture_result_controls(s);")
        if a == 0x1028bc90:
            code.append("if (dispatch_fixture_debugging_control(s)) return true;")
        if a == 0x1028ce80:
            code.append("append_match_debugging_controls(s);")
        if a == 0x1028dc80:
            code.append("if (dispatch_match_debugging_control(s)) return true;")
        if a == 0x1001f190:
            if item["assembly"] != "lhz r4,0x6a(r1)" or 0x1001f5c0 not in page_addresses:
                raise ValueError("Club header action boundary changed")
            code.append("if (append_forced_club_control(s)) goto i_1001f5c0;")
        if a == 0x100237c4:
            code.append("append_best_xi_control(s);")
        if a == 0x10036f10:
            code.append("if (dispatch_best_xi_control(s)) return true;")
        if a == 0x1038c9dc:
            code.append("append_debug_contract_action(s);")
        if a == 0x103a72c0:
            code.append("if (dispatch_debug_contract_action(s)) return true;")
        if a == 0x101cca40:
            code.append("reset_match_debugging();")
        if a == 0x10345bb0:
            code.append("clear_match_result_debugging(s);")
            code.append("if (s.platform) s.platform->career_load_reset();")
        if a in (0x10345bb0, 0x10346bc0):
            code.append("clear_forced_purchases(s);")
            code.append("clear_forced_staff_signings(s);")
        if a in forced_purchase_branches:
            expected, target, predicate = forced_purchase_branches[a]
            if item["assembly"] != expected or target not in page_addresses:
                raise ValueError(f"Forced purchase branch changed at {a:x}")
            code.append(f"if ({predicate}) goto i_{target:x};")
        if a in CALENDAR_ADAPTER_ENTRIES:
            code.append(f"if (try_modern_calendar(s, 0x{a:x})) return true;")
        if date_hooks and a in DATE_ENTRIES:
            code.append(date_hook(a))
        if a in NATIVE_DRAWING_BOUNDARIES:
            code.append(f"native_drawing_boundary(s, 0x{a:x});")
        if rng_core_hooks and a in RNG_CORE_ENTRIES:
            code.append(f"if (try_modern_rng_core(s, 0x{a:x})) return true;")
        if a in BACKGROUND_SELECTION_ENTRIES:
            code.append(f"if (try_modern_background_selection(s, 0x{a:x})) return true;")
        if a in COLLECTION_LOOKUP_ENTRIES:
            code.append(f"if (try_modern_collection_lookup(s, 0x{a:x})) return true;")
        if string_core_hooks and a in STRING_CORE_ENTRIES:
            code.append(f"if (try_modern_string_core(s, 0x{a:x})) return true;")
        if a in MEMORY_PRIMITIVES_ENTRIES:
            code.append(f"if (try_modern_memory_primitives(s, 0x{a:x})) return true;")
        if integer_parsing_hooks and a in INTEGER_PARSING_ENTRIES:
            code.append(f"if (try_modern_integer_parsing(s, 0x{a:x})) return true;")
        if a in FORMATTED_INPUT_ENTRIES:
            code.append(f"if (try_modern_formatted_input(s, 0x{a:x})) return true;")
        if a in CHARACTER_CONVERSION_ENTRIES:
            code.append(f"if (try_modern_character_conversion(s, 0x{a:x})) return true;")
        if floating_input_hooks and a in FLOATING_INPUT_ENTRIES:
            code.append(f"if (try_modern_floating_input(s, 0x{a:x})) return true;")
        if formatted_output_hooks and a in FORMATTED_OUTPUT_ENTRIES:
            code.append(f"if (try_modern_formatted_output(s, 0x{a:x})) return true;")
        if allocator_hooks and a in ALLOCATOR_ENTRIES:
            code.append(f"if (try_modern_allocator(s, 0x{a:x})) return true;")
        if stream_buffer_hooks and a in STREAM_BUFFER_ENTRIES:
            code.append(f"if (try_modern_stream_buffer(s, 0x{a:x})) return true;")
        if stream_io_hooks and a in STREAM_IO_ENTRIES:
            code.append(f"if (try_modern_stream_io(s, 0x{a:x})) return true;")
        if file_controller_hooks and a in FILE_CONTROLLER_ENTRIES:
            code.append(f"if (try_modern_file_controller(s, 0x{a:x})) return true;")
        if a in FILE_PATH_ENTRIES:
            code.append(f"if (try_modern_file_path(s, 0x{a:x})) return true;")
        if a in RUNTIME_LIFECYCLE_ENTRIES:
            code.append(f"if (try_modern_runtime_lifecycle(s, 0x{a:x})) return true;")
        if a in CODE_FRAGMENT_ENTRIES:
            code.append(f"if (try_modern_code_fragment(s, 0x{a:x})) return true;")
        if a in CPP_OBJECT_STORAGE_ENTRIES:
            code.append(f"if (try_modern_cpp_object_storage(s, 0x{a:x})) return true;")
        if exception_runtime_hooks and a in EXCEPTION_RUNTIME_ENTRIES:
            code.append(f"if (try_modern_exception_runtime(s, 0x{a:x})) return true;")
        if exception_runtime_hooks and a == 0x107724f4:
            code.append("if (try_modern_exception_unexpected_landing(s)) return true;")
        if compiler_arithmetic_hooks and a in COMPILER_ARITHMETIC_ENTRIES:
            code.append(compiler_arithmetic_hook(a))
        if register_context_hooks and a in REGISTER_CONTEXT_ENTRIES:
            code.append(register_context_hook(a))
        if stdlib_core_hooks and a in STDLIB_CORE_ENTRIES:
            code.append(stdlib_core_hook(a))
        if time_runtime_hooks and a in TIME_RUNTIME_ENTRIES:
            code.append(time_runtime_hook(a))
        if import_descriptor_hooks and a in IMPORT_DESCRIPTOR_ENTRIES:
            code.append(import_descriptor_hook(a))
        if engine_initialization_hooks and a in ENGINE_INITIALIZATION_ENTRIES:
            code.append(engine_initialization_hook(a))
        if record_history_hooks and a in RECORD_HISTORY_ENTRIES:
            code.append(record_history_hook(a))
        if match_engine_hooks and a in MATCH_ENGINE_ENTRIES:
            code.append(match_engine_hook(a))
        if match_actor_hooks and a in MATCH_ACTOR_ENTRIES:
            code.append(match_actor_hook(a))
        if actor_construction_hooks and a in ACTOR_CONSTRUCTION_ENTRIES:
            code.append(actor_construction_hook(a))
        if spatial_role_hooks and a in SPATIAL_ROLE_ENTRIES:
            code.append(spatial_role_hook(a))
        if marking_pressure_hooks and a in MARKING_PRESSURE_ENTRIES:
            code.append(marking_pressure_hook(a))
        if match_random_hooks and a in MATCH_RANDOM_ENTRIES:
            code.append(match_random_hook(a))
        if actor_attributes_hooks and a in ACTOR_ATTRIBUTES_ENTRIES and a not in taken_over:
            code.append(actor_attributes_hook(a))
        if awol_records_hooks and a in AWOL_RECORDS_ENTRIES:
            code.append(awol_records_hook(a))
        if contract_query_hooks and a in CONTRACT_QUERY_ENTRIES:
            code.append(contract_query_hook(a))
        if contract_storage_hooks and a in CONTRACT_STORAGE_ENTRIES:
            code.append(contract_storage_hook(a))
        if contract_terms_hooks and a in CONTRACT_TERMS_ENTRIES:
            code.append(contract_terms_hook(a))
        if contract_review_hooks and a in CONTRACT_REVIEW_ENTRIES:
            code.append(contract_review_hook(a))
        if transfer_manager_hooks and a in TRANSFER_MANAGER_ENTRIES:
            code.append(transfer_manager_hook(a))
        if transfer_offer_hooks and a in TRANSFER_OFFER_ENTRIES and a not in taken_over:
            code.append(transfer_offer_hook(a))
        if transfer_offer_unit_hooks and a in TRANSFER_OFFER_UNIT_ENTRIES:
            code.append(transfer_offer_unit_hook(a))
        if injury_unit_hooks and a in INJURY_UNIT_ENTRIES:
            code.append(injury_unit_hook(a))
        if finance_hooks and a in FINANCE_ENTRIES:
            code.append(finance_hook(a))
        if human_manager_hooks and a in MATCH_SPEED_HUMAN_ENTRIES:
            # The record's speed accessors are HUMAN_MANAGER.CPP's, so the
            # hooks inside their original bodies no longer run; see match_speed.hpp.
            if item["assembly"] != "mfspr r0,LR":
                raise ValueError(f"Match-speed accessor entry changed at {a:x}")
            code.append(f"if (native_match_speed_through_human_manager(s, 0x{a:x})) return true;")
        if human_manager_hooks and a in HUMAN_MANAGER_ENTRIES:
            code.append(human_manager_hook(a))
        if fog_of_war_hooks and a in FOG_OF_WAR_ENTRIES:
            code.append(fog_of_war_hook(a))
        if comp_hooks and a in COMP_ENTRIES:
            code.append(comp_hook(a))
        if league_base_hooks and a in LEAGUE_BASE_ENTRIES:
            code.append(league_base_hook(a))
        # 0x10482ca0's competition retirement hook is appended earlier in this loop and stays first.
        if cup_base_hooks and a in CUP_BASE_ENTRIES:
            code.append(cup_base_hook(a))
        if comp_util_hooks and a in COMP_UTIL_HOOKED:
            code.append(comp_util_hook(a))
        if player_regen_hooks and a in PLAYER_REGEN_HOOKED:
            code.append(player_regen_hook(a))
        if game_unit_hooks and a in GAME_UNIT_HOOKED:
            code.append(game_unit_hook(a))
        if font_engine_hooks and a in FONT_ENGINE_HOOKED:
            code.append(font_engine_hook(a))
        if font_cpp_hooks and a in FONT_CPP_HOOKED:
            code.append(font_cpp_hook(a))
        if graph_carbon_hooks and a in GRAPH_CARBON_HOOKED:
            code.append(graph_carbon_hook(a))
        if assertion_hooks and a in ASSERTION_HOOKED:
            code.append(assertion_hook(a))
        if league_engine_hooks and a in LEAGUE_ENGINE_HOOKED:
            code.append(league_engine_hook(a))
        if cup_engine_hooks and a in CUP_ENGINE_HOOKED:
            code.append(cup_engine_hook(a))
        if match_official_hooks and a in MATCH_OFFICIAL_HOOKED:
            code.append(match_official_hook(a))
        if match_stats_hooks and a in MATCH_STATS_HOOKED:
            code.append(match_stats_hook(a))
        if weather_hooks and a in WEATHER_HOOKED:
            code.append(weather_hook(a))
        if comp_stats_hooks and a in COMP_STATS_HOOKED:
            code.append(comp_stats_hook(a))
        if fix_man_hooks and a in FIX_MAN_HOOKED:
            code.append(fix_man_hook(a))
        if club_shortlist_storage_hooks and a in CLUB_SHORTLIST_STORAGE_ENTRIES:
            code.append(club_shortlist_storage_hook(a))
        if shortlist_category_hooks and a in SHORTLIST_CATEGORY_ENTRIES:
            code.append(shortlist_category_hook(a))
        if shortlist_links_hooks and a in SHORTLIST_LINKS_ENTRIES:
            code.append(shortlist_links_hook(a))
        if shortlist_recruitment_hooks and a in SHORTLIST_RECRUITMENT_ENTRIES:
            code.append(shortlist_recruitment_hook(a))
        if shortlist_assessment_hooks and a in SHORTLIST_ASSESSMENT_ENTRIES:
            code.append(shortlist_assessment_hook(a))
        if shortlist_quotation_hooks and a in SHORTLIST_QUOTATION_ENTRIES:
            code.append(shortlist_quotation_hook(a))
        if shortlist_policy_hooks and a in SHORTLIST_POLICY_ENTRIES:
            code.append(shortlist_policy_hook(a))
        if profile_qualification_hooks and a in PROFILE_QUALIFICATION_ENTRIES:
            code.append(profile_qualification_hook(a))
        if contract_draft_hooks and a in CONTRACT_DRAFT_ENTRIES:
            code.append(contract_draft_hook(a))
        if contract_display_hooks and a in CONTRACT_DISPLAY_ENTRIES:
            code.append(contract_display_hook(a))
        if money_value_hooks and a in MONEY_VALUE_ENTRIES:
            code.append(money_value_hook(a))
        if money_text_hooks and a in MONEY_TEXT_ENTRIES:
            code.append(money_text_hook(a))
        if money_configuration_hooks and a in MONEY_CONFIGURATION_ENTRIES:
            code.append(money_configuration_hook(a))
        if game_config_hooks and a in GAME_CONFIG_ENTRIES:
            code.append(game_config_hook(a))
        if ruling_bodies_hooks and a in RULING_BODIES_ENTRIES:
            code.append(ruling_bodies_hook(a))
        if preferences_actions_hooks and a in PREFERENCES_ACTIONS_ENTRIES:
            code.append(preferences_actions_hook(a))
        if preferences_screen_hooks and a in PREFERENCES_SCREEN_ENTRIES:
            code.append(preferences_screen_hook(a))
        if localization_lookup_hooks and a in LOCALIZATION_LOOKUP_ENTRIES:
            code.append(localization_lookup_hook(a))
        if localization_format_hooks and a in LOCALIZATION_FORMAT_ENTRIES:
            code.append(localization_format_hook(a))
        if localization_catalog_hooks and a in LOCALIZATION_CATALOG_ENTRIES:
            code.append(localization_catalog_hook(a))
        if range_sampling_hooks and a in RANGE_SAMPLING_ENTRIES:
            code.append(range_sampling_hook(a))
        if match_target_hooks and a in MATCH_TARGET_ENTRIES:
            code.append(match_target_hook(a))
        if match_selection_hooks and a in MATCH_SELECTION_ENTRIES:
            code.append(match_selection_hook(a))
        if match_selection_support_hooks and a in MATCH_SELECTION_SUPPORT_ENTRIES:
            code.append(match_selection_support_hook(a))
        if actor_encounter_hooks and a in ACTOR_ENCOUNTER_ENTRIES:
            code.append(actor_encounter_hook(a))
        if a in adapter_hooks:
            code.append(standard_owner_hook(a, adapter_hooks[a]))
        if match_event_hooks and a in MATCH_EVENT_ROUTES:
            code.append(match_event_hook(a))
        if actor_flags_hooks and a in ACTOR_FLAGS_ENTRIES:
            code.append(actor_flags_hook(a))
        if actor_effects_hooks and a in ACTOR_EFFECTS_ENTRIES:
            code.append(actor_effects_hook(a))
        if actor_action_hooks and a in ACTOR_ACTION_ENTRIES:
            code.append(actor_action_hook(a))
        if actor_policy_hooks and a in ACTOR_POLICY_ENTRIES:
            code.append(actor_policy_hook(a))
        if target_acceptance_hooks and a in TARGET_ACCEPTANCE_ENTRIES:
            code.append(target_acceptance_hook(a))
        if team_spatial_hooks and a in TEAM_SPATIAL_ENTRIES:
            code.append(team_spatial_hook(a))
        if pitch_distance_hooks and a in PITCH_DISTANCE_ENTRIES:
            code.append(pitch_distance_hook(a))
        if actor_order_hooks and a in ACTOR_ORDER_ENTRIES:
            code.append(actor_order_hook(a))
        if movement_choice_hooks and a in MOVEMENT_CHOICE_ENTRIES:
            code.append(movement_choice_hook(a))
        if team_line_hooks and a in TEAM_LINE_ENTRIES:
            code.append(team_line_hook(a))
        if ball_action_hooks and a in BALL_ACTION_ENTRIES:
            code.append(ball_action_hook(a))
        if ball_contact_hooks and a in BALL_CONTACT_ENTRIES:
            code.append(ball_contact_hook(a))
        if match_discipline_hooks and a in MATCH_DISCIPLINE_ENTRIES and a not in official_takeovers:
            code.append(match_discipline_hook(a))
        if player_movement_hooks and a in PLAYER_MOVEMENT_ENTRIES:
            code.append(player_movement_hook(a))
        if actor_motion_hooks and a in ACTOR_MOTION_ENTRIES:
            code.append(actor_motion_hook(a))
        if player_decision_hooks and a in PLAYER_DECISION_ENTRIES:
            code.append(player_decision_hook(a))
        if record_query_hooks and a in RECORD_QUERY_ENTRIES:
            code.append(record_query_hook(a))
        if record_group_hooks and a in RECORD_GROUP_ENTRIES:
            code.append(record_group_hook(a))
        if aggregate_object_hooks and a in AGGREGATE_OBJECT_ENTRIES:
            code.append(aggregate_object_hook(a))
        if tree_mutation_hooks and a in TREE_MUTATION_ENTRIES:
            code.append(tree_mutation_hook(a))
        if utility_object_hooks and a in UTILITY_OBJECT_ENTRIES:
            code.append(utility_object_hook(a))
        if native_service_hooks and a in NATIVE_SERVICE_ENTRIES:
            code.append(native_service_hook(a))
        if formatted_output_hooks and a == 0x10779ed8:
            code.append("if (try_modern_formatted_output_shared_tail(s)) return true;")
        # MANAGER_MANAGER.CPP's owner, once hooked, calls the list search itself (its fast path).
        if list_search_hooks and a == LIST_SEARCH_ENTRY and not (manager_manager_hooks and a in MANAGER_MANAGER_ENTRIES):
            code.append("if (try_native_list_search(s)) return true;")
        if tactics_hooks and a in TACTICS_ENTRIES:
            if a in TACTICS_TAKEOVERS:  # the tactics routine replaces an older owner's hook
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(tactics_hook(a))
        if main_program_hooks and a in MAIN_PROGRAM_ENTRIES:
            if a in MAIN_PROGRAM_TAKEOVERS:  # the MAIN.CPP routine replaces an older owner's hook
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(main_program_hook(a))
        if match_pl_hooks and a in MATCH_PL_ENTRIES:
            if a in MATCH_PL_TAKEOVERS:
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(match_pl_hook(a))
        if match_eng_hooks and a in MATCH_ENG_ENTRIES:
            if a in MATCH_ENG_TAKEOVERS:
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(match_eng_hook(a))
        if club_records_hooks and a in CLUB_RECORDS_ENTRIES:
            code.append(club_records_hook(a))
        if club_history_hooks and a in CLUB_HISTORY_ENTRIES:
            code.append(club_history_hook(a))
        if screen_manager_hooks and a in SCREEN_MANAGER_ENTRIES:
            if a in SCREEN_MANAGER_TAKEOVERS:
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(screen_manager_hook(a))
        if display_hooks and a in DISPLAY_ENTRIES:
            if a in DISPLAY_TAKEOVERS:
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(display_hook(a))
        if news_hooks and a in NEWS_ENTRIES:
            code.append(news_hook(a))
        if contract_screens_hooks and a in CONTRACT_SCREENS_ENTRIES:
            code.append(contract_screens_hook(a))
        if news_screens_hooks and a in NEWS_SCREENS_ENTRIES:
            code.append(news_screens_hook(a))
        if cash_hooks and a in CASH_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(cash_hook(a))
        if awol_hooks and a in AWOL_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(awol_hook(a))
        if fifa_rankings_hooks and a in FIFA_RANKINGS_ENTRIES:
            code.append(fifa_rankings_hook(a))
        if staff_contracts_hooks and a in STAFF_CONTRACTS_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(staff_contracts_hook(a))
        if a in MATCH_DAY_DRIVER_ENTRIES:
            code.append(match_day_driver_hook(a))
        if simulated_stats_hooks and a in SIMULATED_STATS_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(simulated_stats_hook(a))
        if por_second_hooks and a in POR_SECOND_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(por_second_hook(a))
        if ger_first_hooks and a in GER_FIRST_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(ger_first_hook(a))
        if african_nations_hooks and a in AFRICAN_NATIONS_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(african_nations_hook(a))
        if national_teams_hooks and a in NATIONAL_TEAMS_ENTRIES:
            code.append(national_teams_hook(a))
        if hall_of_fame_hooks and a in HALL_OF_FAME_ENTRIES:
            code.append(hall_of_fame_hook(a))
        if rb_greece_hooks and a in RB_GREECE_ENTRIES:
            code.append(rb_greece_hook(a))
        if bra_nat_second_hooks and a in BRA_NAT_SECOND_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(bra_nat_second_hook(a))
        if siprint_hooks and a in SIPRINT_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(siprint_hook(a))
        if database_hooks and a in DATABASE_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(database_hook(a))
        if match_man_hooks and a in MATCH_MAN_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(match_man_hook(a))
        if manager_manager_hooks and a in MANAGER_MANAGER_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(manager_manager_hook(a))
        if discipline_hooks and a in DISCIPLINE_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(discipline_hook(a))
        if cup_stage_hooks and a in CUP_STAGE_ENTRIES:
            code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(cup_stage_hook(a))
        if db_files_hooks and a in DB_FILES_ENTRIES:
            code.append(db_files_hook(a))
        if international_awards_hooks and a in INTERNATIONAL_AWARDS_ENTRIES:
            code.append(international_awards_hook(a))
        if nation_awards_hooks and a in NATION_AWARDS_ENTRIES:
            code.append(nation_awards_hook(a))
        if award_manager_hooks and a in AWARD_MANAGER_ENTRIES:
            code.append(award_manager_hook(a))
        if award_shortlist_hooks and a in AWARD_SHORTLIST_ENTRIES:
            code.append(award_shortlist_hook(a))
        if dispute_hooks and a in DISPUTE_ENTRIES:
            code.append(dispute_hook(a))
        if transfer_screens_hooks and a in TRANSFER_SCREENS_ENTRIES:
            code.append(transfer_screens_hook(a))
        if oceania_nations_hooks and a in OCEANIA_NATIONS_ENTRIES:
            code.append(oceania_nations_hook(a))
        if euro_champ_qual_hooks and a in EURO_CHAMP_QUAL_ENTRIES:
            code.append(euro_champ_qual_hook(a))
        if inter_amer_cup_hooks and a in INTER_AMER_CUP_ENTRIES:
            code.append(inter_amer_cup_hook(a))
        if pol_cup_hooks and a in POL_CUP_ENTRIES:
            code.append(pol_cup_hook(a))
        if qsort4x_hooks and a in QSORT4X_ENTRIES:
            code.append(qsort4x_hook(a))
        if bra_reg_central_hooks and a in BRA_REG_CENTRAL_ENTRIES:
            code.append(bra_reg_central_hook(a))
        if bra_reg_parana_hooks and a in BRA_REG_PARANA_ENTRIES:
            code.append(bra_reg_parana_hook(a))
        if bra_reg_gaucho_hooks and a in BRA_REG_GAUCHO_ENTRIES:
            code.append(bra_reg_gaucho_hook(a))
        if european_cup_hooks and a in EUROPEAN_CUP_ENTRIES:
            code.append(european_cup_hook(a))
        if media_hooks and a in MEDIA_ENTRIES:
            code.append(media_hook(a))
        if utils_hooks and a in UTILS_HOOKED_ENTRIES:
            code.append(utils_hook(a))
        if file_screens_hooks and a in FILE_SCREENS_ENTRIES:
            code.append(file_screens_hook(a))
        if contract_manager_hooks and a in CONTRACT_MANAGER_ENTRIES:
            if a in CONTRACT_MANAGER_TAKEOVERS:
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(contract_manager_hook(a))
        if player_stats_hooks and a in PLAYER_STATS_ENTRIES:
            if a in PLAYER_STATS_TAKEOVERS:  # the PLAYER_STATS.CPP routine replaces an older owner's hook
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(player_stats_hook(a))
        if shortlist_manager_hooks and a in SHORTLIST_MANAGER_ENTRIES:
            if a in SHORTLIST_MANAGER_TAKEOVERS:  # the SHORTLIST_MANAGER.CPP routine replaces an older owner's hook
                code[hooks_start:] = [line for line in code[hooks_start:] if not OWNER_HOOK.fullmatch(line)]
            code.append(shortlist_manager_hook(a))
        if a == 0x101195e8:
            code.append("season_day_boundary(s, 0x101195e8);")
        if a == 0x10131c00:
            # Skip the publisher splash (Feral, or its savechip alternate),
            # including its fades and 2.5-second wait. Keep the original
            # loading, RNG draw, sound stop and image cleanup around it.
            by_address = {record["address"]: record for record in instructions}
            sequence = {0x101318d0: "addi r4,r24,0x61", 0x10131940: "addi r4,r24,0x6b",
                        0x10131c00: "lwz r6,0x0(r29)", 0x10131c54: "bl 0x1076b140",
                        0x10131c98: "blt 0x10131c7c", 0x10131cb4: "lwz r6,0x0(r27)",
                        0x10131da4: "or r3,r29,r29", 0x10131da8: "bl 0x1076b7e0"}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in sequence.items()):
                raise ValueError("Publisher splash sequence no longer matches the audited release")
            code.append(f"s.step(0x{a:x});")
            code.append(transfer(0x10131cb4, transfer_page, selected))
            isolated.add(a)
            continue
        if a == 0x1071a828:
            require_control_cursor_block(instructions, selected)
            code.append("if constexpr (Turbo) if (match_snapshot_requested()) {")
            code.append(f"counter.publish(0x{a:x}); capture_match_snapshot(s);")
            code.append("}")
            code.append("if constexpr (Turbo) {")
            code.append("next_control_cursor_entry(s, counter);")
            code.append("goto i_1071a864;")
            code.append("}")
        if len(code) > hooks_start or (register_context_hooks and a in CAPTURE_OBSERVATIONS):
            hooked.add(a)
            # Only an allowed owner's own hook may sit on an inlined leaf.
            owner_hooks = [OWNER_HOOK.fullmatch(line) for line in code[hooks_start:]]
            if a in CAPTURE_OBSERVATIONS or not all(
                    match and (f"{match.group(1)}_adapter" in INLINE_OWNER_MODULES or a in CPP_LEAVES) for match in owner_hooks):
                special.add(a)
        if match_hot_page:
            # The Turbo counter holds the count locally; see turbo_pages.py.
            code[hooks_start:] = [bound_turbo_hook(a, line) for line in code[hooks_start:]]
            if any(line.startswith("if (try_") for line in code[hooks_start:]):
                raise ValueError(f"Semantic hook at {a:x} bypasses the Turbo instruction counter")
        if direct_owner_calls is not None and records_owner_hooks(a):
            direct_owner_calls.entry_hooks[a] = code[hooks_start:]
        # A declined direct call still dispatches the target. The resume
        # belongs to its original body, outside the in-place hook.
        if a in adapter_hooks:
            code.append(production_routes.adapter_resume(adapter_hooks[a], a))
        code.append(f"{'counter' if match_hot_page else 's'}.step(0x{a:x});")
        if register_context_hooks and a in CAPTURE_OBSERVATIONS:
            code.append(CAPTURE_OBSERVATIONS[a])
        if a == 0x101fefc8:
            code.append("s.memory.write<1>(std::uint32_t(s.r<4>(12) + 0x4070), native_match_speed_enabled() ? native_match_speed() : s.r<4>(20));")
            code.append(transfer(a + 4, transfer_page, selected))
            isolated.add(a)
            continue
        # This call belongs to the new-world builder at 0x10343630.
        # The save loader calls the same initializer at 0x1034a8e4.
        if competition_retirement_hooks and a == 0x10345bb0:
            if item["assembly"] != "bl 0x10191cd0" or plain_direct_call(item) != 0x10191cd0:
                raise ValueError("New-career initialization call no longer matches the audited release")
            code.extend(["inter_amer_cup_initialize_new_career(s);",
                         "if (!continues_after_owner(s, 0x10345bb4)) return true;",
                         transfer(a + 4, transfer_page, selected)])
            isolated.add(a)
            continue
        if competition_retirement_hooks and a == 0x101312b8:
            by_address = {record["address"]: record for record in instructions}
            sequence = {0x101312b4: "lwzx r16,r3,r0", 0x101312b8: "cmplwi r16,0x0",
                        0x101312bc: "beq 0x101313a4", 0x101313a4: "addi r17,r17,0x1"}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in sequence.items()):
                raise ValueError("Annual competition loop no longer matches the audited release")
            code.extend(["if (inter_amer_cup_skip_rollover(s, std::uint32_t(s.r<4>(64))) || croatia_super_cup::owns(s, s.r<4>(64))) {",
                         transfer(0x101313a4, transfer_page, selected), "}"])
            isolated.add(a)
        if competition_retirement_hooks and a == 0x102a9e74:
            by_address = {record["address"]: record for record in instructions}
            sequence = {0x102a9e68: "lwzx r3,r3,r15", 0x102a9e70: "beq 0x102a9ef0",
                        0x102a9e74: "lwz r3,0x4(r3)", 0x102a9eec: "bl 0x10719740",
                        0x102a9ef0: "addi r15,r15,0x4"}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in sequence.items()):
                raise ValueError("Competitions sidebar loop no longer matches the audited release")
            code.extend(["if (inter_amer_cup_retired_object(s, std::uint32_t(s.r<4>(12)))) {",
                         transfer(0x102a9ef0, transfer_page, selected), "}"])
            isolated.add(a)
        if competition_retirement_hooks and a == 0x1049dfa8:
            by_address = {record["address"]: record for record in instructions}
            sequence = {0x1049df9c: "lwz r0,0x4(r4)", 0x1049dfa0: "stw r0,0xc(r4)",
                        0x1049dfa4: "b 0x1049e1cc", 0x1049dfa8: "lwz r5,0x0(r24)",
                        0x1049dfac: "lbz r4,0x20(r5)"}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in sequence.items()):
                raise ValueError("Host-announcement loop no longer matches the audited release")
            code.extend(["if (inter_amer_cup_skip_host_announcement(s, std::uint32_t(s.memory.read<4>(s.r<4>(96))))) {",
                         transfer(0x1049e1cc, transfer_page, selected), "}"])
            isolated.add(a)
        if competition_retirement_hooks and a == 0x1048aa94:
            by_address = {record["address"]: record for record in instructions}
            sequence = {0x1048aa94: "lwz r0,0x138(r1)",
                        0x1048acd8: "addi r24,r24,0x1", 0x1048acdc: "lwz r0,0x38(r1)",
                        0x1048ace0: "cmpw r24,r0", 0x1048ace4: "blt 0x1048aa1c"}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in sequence.items()):
                raise ValueError("Fixture reader no longer matches the audited release")
            code.extend(["if (inter_amer_cup_cancel_pending(s, std::uint32_t(s.r<4>(4)) + 0x12c)) {",
                         transfer(0x1048acd8, transfer_page, selected), "}"])
            isolated.add(a)
        if competition_retirement_hooks and a in (0x1034f1f8, 0x1034f318):
            # Use the original optional-competition branches for post-1998
            # careers, without changing the persistent competition definition.
            sequence = ({0x1034f1f8: "lwz r0,0x0(r26)",
                         0x1034f1fc: "cmpwi r0,-0x1", 0x1034f200: "bne 0x1034f210",
                         0x1034f204: "li r0,0x2", 0x1034f208: "stw r0,0xc(r24)",
                         0x1034f210: "li r0,0x3", 0x1034f214: "stw r0,0xc(r24)"}
                        if a == 0x1034f1f8 else
                        {0x1034f318: "lwz r0,0x0(r26)",
                         0x1034f31c: "cmpwi r0,-0x1", 0x1034f320: "beq 0x1034f358",
                         0x1034f324: "li r3,0xb4", 0x1034f328: "bl 0x10773520",
                         0x1034f34c: "bl 0x106ebdd0", 0x1034f354: "stw r28,0x8(r3)"})
            by_address = {record["address"]: record for record in instructions}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in sequence.items()):
                raise ValueError("Inter-American Cup factory no longer matches the audited release")
            code.extend(["s.wr<4>(0, inter_amer_cup_creation_id(s, std::uint32_t(s.memory.read<4>(s.r<4>(104)))));",
                         transfer(a + 4, transfer_page, selected)])
            isolated.add(a)
            continue
        if a == 0x10774c24:
            # A stale largest-block hint can produce the same pool count after
            # a failed allocation, trapping the original replenishment loop.
            # Preserve every decreasing retry and all successful allocations;
            # only require progress on this verified failure branch.
            sequence = {
                0x10774c00: "bl 0x10774840", 0x10774c04: "or. r28,r3,r3",
                0x10774c08: "bne 0x10774c38", 0x10774c0c: "lwz r4,0x38(r1)",
                0x10774c10: "cmplwi r4,0x1c", 0x10774c14: "ble 0x10774c2c",
                0x10774c18: "lwzx r3,r31,r26", 0x10774c1c: "subi r4,r4,0x1c",
                0x10774c20: "addi r0,r3,0x4", 0x10774c24: "divwu r25,r4,r0",
                0x10774c28: "b 0x10774c30", 0x10774c2c: "li r25,0x0",
                0x10774c30: "cmplwi r25,0xa", 0x10774c34: "bge 0x10774be8"}
            by_address = {record["address"]: record for record in instructions}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in sequence.items()) or item["ops"] != [
                    ["INT_DIV", ["register", "100", 4], ["register", "16", 4], ["register", "0", 4]]]:
                raise ValueError("Pool retry no longer matches the audited failed-allocation loop")
            code.extend(["s.wr<4>(100, next_pool_attempt(s.r<4>(100), divide_unsigned(s.r<4>(16), s.r<4>(0))));",
                         transfer(a + 4, transfer_page, selected)])
            continue
        if a in FIND_LIST_TITLE_READS or a in FIND_LIST_FILTERS:
            # The club-list builders take a nation from their screen's history
            # record and can get none. A null nation passes the two callees
            # before the title read, but the title's byte, and then every row
            # the filter keeps (a club whose own nation is null), are read
            # through it: page zero on the original machine. Without a nation
            # the title byte is 0 and the filter keeps no club, so the list is
            # empty. With a nation both builders run as they are.
            skip, pinned = FIND_LIST_FILTERS.get(a, (a + 4, FIND_LIST_TITLE_READS.get(a)))
            by_address = {record["address"]: record for record in instructions}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in pinned.items()):
                raise ValueError("Club-list builder no longer matches the audited release")
            code.append("if (find_list_without_nation(s)) {")
            if a in FIND_LIST_TITLE_READS:
                code.append("s.wr<4>(20, 0);")
            code.extend([transfer(skip, transfer_page, selected), "}"])
            isolated.add(a)
        if a in PROFILE_OFFER_READS:
            # The profile builders keep the list of the player's offer indices
            # across redraws. An offer that ended since the list was built
            # leaves its slot null (the collector 103eaea0 and the caller at
            # 1039fd48 test for that; these two walks do not), and the club
            # is then read from address 8: page zero on the original machine.
            # An ended offer, or a null slot, is skipped: it is not the user's
            # club's offer and gets no row. Offers that exist are read as they
            # are, including one that has since taken an ended offer's slot,
            # as on the original.
            register, skip, pinned = PROFILE_OFFER_READS[a]
            by_address = {record["address"]: record for record in instructions}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in pinned.items()):
                raise ValueError("Profile offer walk no longer matches the audited release")
            code.extend([f"if (profile_offer_ended(0x{a:x}, s.r<4>({register * 4}))) {{",
                         transfer(skip, transfer_page, selected), "}"])
            isolated.add(a)
        if a in COMMENTARY_LINE_READS:
            # The commentary routine 102021e0 takes its event's table row from
            # the event code minus 8000, and checks the row's range and its
            # line table only on the way to the text. A row out of range, or
            # one flagged as textless, goes straight to the end of the
            # routine, which reads the line table twice more, unchecked: the
            # line's sound flag (speeds above 100) and its pace. A match
            # screen that draws before the first event passes an empty event
            # (code 0): the row is 8,000 rows before the table, in other
            # globals, its line table is null, and both reads come from page
            # zero, which the original machine could read. An event without
            # lines (row out of range, or a null line table) has no sound and
            # pace 0, so the presentation delay stored at +0x406c is 0. Events
            # with lines are intact.
            sequence = {0x10203580: "lha r0,0x206c(r1)", 0x10203584: "lha r3,0x2(r24)",
                        0x10203588: "mulli r7,r0,0x14", 0x1020358c: "lwz r0,-0x5298(r2)",
                        0x10203590: "add r4,r0,r7", 0x10203594: "lwzu r5,0x8(r4)",
                        0x10203598: "mulli r0,r3,0x10c", 0x1020359c: "add r3,r5,r0",
                        0x102035a0: "lbz r0,0x4(r3)", 0x102035a4: "extsb. r0,r0",
                        0x102035a8: "beq 0x10203678",
                        0x10203690: "lha r0,0x206c(r1)", 0x1020369c: "mulli r5,r0,0x14",
                        0x102036a0: "lwz r0,-0x5298(r2)", 0x102036a4: "lha r3,0x2(r24)",
                        0x102036a8: "add r4,r0,r5", 0x102036ac: "lbz r5,0x4070(r23)",
                        0x102036b0: "mulli r0,r3,0x10c", 0x102036b4: "lwz r3,0x8(r4)",
                        0x102036b8: "add r3,r3,r0", 0x102036bc: "lha r0,0x2(r3)",
                        0x102036c0: "mullw r0,r5,r0"}
            by_address = {record["address"]: record for record in instructions}
            if any(by_address.get(address, {}).get("assembly") != assembly
                   for address, assembly in sequence.items()):
                raise ValueError("Commentary line reads no longer match the audited release")
            code.append("if (commentary_event_without_lines(s)) {")
            if a == COMMENTARY_PACE_READ:
                code.append("s.wr<4>(0, 0);")
            code.extend([transfer(COMMENTARY_LINE_READS[a], transfer_page, selected), "}"])
            isolated.add(a)
        if a in nontrapping_divisions:
            # PowerPC divw does not trap on a zero divisor; its quotient is
            # undefined. zero_divisor_quotient_unused proved this quotient is
            # only multiplied by the same zero divisor and then overwritten,
            # so any quotient gives the same continuation. Nonzero divisors
            # and every unproven division keep the strict lowering.
            _, quotient, _, divisor = item["ops"][0]
            code.extend([f"if (s.r<4>({divisor[1]}) == 0) {{", f"s.wr<4>({quotient[1]}, 0);",
                         transfer(a + 4, transfer_page, selected), "}"])
        if a in NULL_BACKGROUND_GETTER_CALLS:
            # The fallback callers deliberately pass a null object. The shared
            # selector 107139c0 ignores its descriptor in that case, while the
            # eager name getter reads through the null object (page zero, which
            # the original machine could read). With a null object and an
            # existing language object, skip the getter but leave the stack
            # bytes its prologue writes. Without a language object the getter
            # still runs, since it creates that object first. Nonnull lookup
            # and other accesses are intact.
            getter, frame, first_gpr, _ = NULL_BACKGROUND_GETTER_CALLS[a]
            continuation = a + 4
            if item["assembly"] != f"bl 0x{getter:x}" or plain_direct_call(item) != getter:
                raise ValueError("Background call site no longer matches the audited release")
            sp = "std::uint64_t(std::uint32_t(s.r<4>(4) + UINT64_C({})))"
            code.append("if (s.r<4>(12) == 0 && s.memory.read<4>(std::uint64_t(std::uint32_t("
                        f"s.r<4>(8) + UINT64_C({LANGUAGE_OBJECT_TOC & 0xffffffff})))) != 0) {{")
            for register in range(31, first_gpr - 1, -1):
                offset = -4 * (32 - register)
                code.append(f"s.memory.write<4>({sp.format(offset & 0xffffffff)}, s.r<4>({register * 4}));")
            code.extend([f"s.memory.write<4>({sp.format(8)}, 0x{continuation:x});",
                         f"s.memory.write<4>({sp.format(-frame & 0xffffffff)}, s.r<4>(4));",
                         "s.wr<4>(2440, s.r<4>(8));", f"s.wr<4>(4128, 0x{continuation:x});",
                         transfer(continuation, transfer_page, selected), "}"])
        if a == 0x10122b68:
            # Daily processing checks for a competition and for a missing
            # result, but can find a competition whose stats object is null.
            # Treat that as a missing result at the original call's return.
            if item["assembly"] != "bl 0x10459b50" or plain_direct_call(item) != 0x10459b50:
                raise ValueError("Daily competition stats call no longer matches the audited release")
            code.extend(["if (s.r<4>(12) == 0) {",
                         "s.wr<4>(2440, s.r<4>(8));",
                         "s.wr<4>(4128, 0x10122b6c);",
                         transfer(0x10122b6c, transfer_page, selected), "}"])
        leaves = inlining.leaves if inlining else {}
        target = item["flows"][0] if leaves and item.get("flow") == "UNCONDITIONAL_CALL" and item.get("flows") else None
        if target in leaves:
            if plain_direct_call(item) != target:
                raise ValueError(f"Unexpected direct call shape at {a:x}")
            # The bl's own effects (TOC save, link), then the leaf's body.
            for op in item["ops"][:2]:
                code.append(operation(op, a, 0, transfer_page, selected, 3, userops=userops))
            cpp_leaf = cpp_leaf_family(target) if (match_eng_hooks if target in MATCH_ENG_LEAVES else tactics_hooks) else None
            if cpp_leaf:
                code.append(f"if (!{cpp_leaf}_leaf_{target:x}(s)) {{ // C++ leaf; the original when it declines")
                cpp_leaves.add(cpp_leaf)
            code.extend(leaf_body(leaves[target], userops, local_temporaries))
            code.append(f"{'counter' if match_hot_page else 's'}.charge({len(leaves[target]) + 1}); // inlined leaf 0x{target:x}")
            if cpp_leaf:
                code.append("}")
            code.append(transfer(a + item["size"], transfer_page, selected))
            inlining.inlined[target] = [r["address"] for r in leaves[target]] + [target + 4 * len(leaves[target])]
            continue
        callee = plain_direct_call(item) if direct_owner_calls is not None and not match_hot_page else None
        family = direct_owner_entries().get(callee)
        if family and enabled_hooks.get(f"{family}_hooks", True) and a not in SPECIAL_LOWERINGS:
            returned = a + item["size"]
            for op in item["ops"][:2]:
                code.append(operation(op, a, 0, transfer_page, selected, 3, userops=userops))
            code.append(f"s.pc = 0x{callee:x};")
            if family in PROBED_OWNER_FAMILIES:
                code.append("if (dispatch_probe) return true;")
            if returned >> 12 == page and returned in selected:
                code.append(f"if ({in_place_call(callee, family)} && continues_after_owner(s, 0x{returned:x})) "
                             f"goto i_{returned:x};")
            else:
                code.append(f"{in_place_call(callee, family)};")
            code.append("return true;")
            called_families.add(family)
            direct_owner_calls.called[callee] = family
            continue
        if item["assembly"].startswith("fctiwz "):
            # Ghidra's generic TRUNC does not express PowerPC invalid-result
            # saturation or all FPSCR flags. Lower this instruction explicitly.
            operands = item["assembly"].split()[1].split(",")
            destination, source = [16384 + 16 * int(register.removeprefix("f")) for register in operands]
            ops = item["ops"]
            if [op[0] for op in ops] != ["COPY", "FLOAT_NAN", "INT_OR", "INT_OR", "TRUNC", "INT_SEXT"] or \
               ops[4][1][2] != 4 or ops[4][2] != ["register", str(source), 8] or \
               ops[5][1] != ["register", str(destination), 8]:
                raise ValueError(f"Unrecognized fctiwz export at {a:x}")
            code.append(f"original_fctiwz(s, {destination}, {source});")
            code.append(transfer(a + item["size"], transfer_page, selected))
            continue
        if a in frame_accesses:
            assembly, fingerprint = REGISTER_FRAME_ACCESSES[a]
            actual = hashlib.sha256(json.dumps(item["ops"], separators=(",", ":")).encode()).hexdigest()
            frame = re.fullmatch(r"(stmw|lmw) r(\d+),-(0x[0-9a-f]+)\(r1\)", assembly)
            if not frame or item["assembly"] != assembly or item["size"] != 4 or actual != fingerprint:
                raise ValueError(f"Register frame no longer matches the audited instruction at {a:x}")
            mnemonic, first, offset = frame.groups()
            restore = "true" if mnemonic == "lmw" else "false"
            resume = transfer(a + 4, transfer_page, selected)
            code.append(f"if (GuestRegisterFrame::try_transfer<{first}, {restore}>("
                        f"s, std::uint32_t(s.r<4>(4) - {offset}u))) {{ {resume} }}")
            special.add(a)
        if staff_forwards and a == STAFF_SCORE_BLOCK.stop:
            code.append("staff_stack_forwarding = false;")
        if a in staff_forwards:
            destination, size, words = staff_forwards[a]
            value = (f"s.r<4>({words[0]})" if size == 4 else
                     f"s.r<4>({words[0]}) << 32 | s.r<4>({words[1]})")
            resume = transfer(a + item["size"], transfer_page, selected)
            code.append(f"if (staff_stack_forwarding) {{ s.wr<{size}>({destination}, {value}); {resume} }}")
        ops = fused_multiply_add_ops(item)
        labels = set()
        for i, op in enumerate(ops):
            if op[0] in ("BRANCH", "CBRANCH", "CALL") and op[2][0] == "const":
                offset, width = int(op[2][1]), op[2][2] * 8
                offset &= (1 << width) - 1
                if offset >= 1 << (width - 1): offset -= 1 << width
                labels.add(i + offset)
        local = LocalTemporaries.for_instruction(ops, read, write) if local_temporaries else None
        if local is not None:
            code.append("{")
        for i, op in enumerate(ops):
            if i in labels: code.append(f"op_{a:x}_{i}:")
            lowered = operation(op, a, i, transfer_page, selected, len(ops),
                                read_node=local.read if local else read,
                                write_node=local.write if local else write,
                                userops=userops, expiry_stack_offset=expiry_accesses.get(a))
            if transfer_hooks and a == 0x10772774 and op[0] == 'RETURN':
                if lowered.count('return true;') != 1:
                    raise ValueError('Missing original context-return boundary')
                lowered = lowered.replace('return true;', 'complete_context_transfer(s); return true;')
            code.append(lowered)
        if len(ops) in labels: code.append(f"op_{a:x}_{len(ops)}:")
        body_end = len(code)
        if transfer_hooks and a in (0x107727d4, 0x10772a94):
            code.append('record_context_function(s, std::uint32_t(s.r<4>(20)));')
        if transfer_hooks and a == 0x10772768:
            code.append('record_context_frame(s, std::uint32_t(s.r<4>(12)));')
        if a == 0x10203738:
            code.append("s.wr<4>(0, commentary_presentation_duration(s, std::uint32_t(s.r<4>(104)), std::uint32_t(s.r<4>(0))));")
        if a == 0x10147cf8:
            code.append("if (native_match_speed_enabled()) s.wr<4>(12, native_match_speed());")
        if a == 0x10147e50:
            code.append("select_native_match_speed(std::uint16_t(s.r<4>(16)));")
            # The record keeps an original speed; see match_speed.hpp.
            code.append("keep_original_match_speed(s, std::uint32_t(s.r<4>(12)) - 0x659a);")
        if a == 0x1014a854:
            # The career loader has read the speed field; r3 is the next field.
            code.append("keep_original_match_speed(s, std::uint32_t(s.r<4>(12)) - 2);")
        if a in (0x101cce50, 0x10203574, 0x102036ac):
            reg = 20 if a == 0x102036ac else 0
            code.append(f"s.wr<4>({reg}, match_simulation_speed(std::uint32_t(s.r<4>({reg}))));")
        if len(code) > body_end:
            isolated.add(a)
        # This path is reached only if no earlier branch/return transferred out.
        code.append(transfer(a + item["size"], transfer_page, selected))
        if local is not None:
            code.append("}")
    if inlining is not None:
        inlining.special.update(special | (isolated - HOST_OBSERVED_INSTRUCTIONS) | (SPECIAL_LOWERINGS & page_addresses) | (nontrapping_divisions & page_addresses))
    if block_accounting:
        # MacAbi publishes the address of each load/store, including computed
        # prologue PCs. Preserve that address if a storage operation faults.
        isolated.update(storage_accesses)
        # Utility observers can restore a saved context at a link read,
        # or exit the application on the first caller save.
        isolated.update(utility_accesses)
        isolated.update(tree_accesses)
        code = account_blocks(code, instructions, match_hot_page, hooked, isolated)
    code.append("}")
    if match_hot_page:
        code.extend([f"bool page_{page:x}(State& s) {{",
                     "if (match_turbo_enabled()) {",
                     "if (s.budget == UINT64_MAX) "
                     f"return page_{page:x}_impl<true, false>(s);",
                     "if (match_replay_turbo_enabled()) "
                     f"return page_{page:x}_impl<true, true>(s);",
                     "}",
                     f"return page_{page:x}_impl<false, false>(s);", "}"])
    code.append("}")
    for family in sorted(called_families | set(adapter_hooks.values())):
        code.insert(1, f'#include "{family}_adapter.hpp"')
    for family in sorted(cpp_leaves):
        code.insert(1, f'#include "{family}_leaves.hpp"')
    if called_families or (competition_retirement_hooks and 0x10345bb0 in page_addresses):
        code.insert(1, '#include "direct_owner_call.hpp"')
    if PROBED_OWNER_FAMILIES.intersection(called_families):
        code.insert(1, '#include "routine_check.hpp"')
    if GUARDED_LIBRARIES.intersection(called_families):
        code.insert(1, '#include "compat/runtime/library_owner.hpp"')
    result = "\n".join(code) + "\n"
    if qsort4x_hooks:
        require_qsort4x_hooks(page, instructions, result)
    if date_hooks:
        require_date_hooks(page, instructions, result)
    if staff_contracts_hooks:
        require_staff_contracts_hooks(page, instructions, result)
    require_match_day_driver_hooks(page, instructions, result)
    if simulated_stats_hooks:
        require_simulated_stats_hooks(page, instructions, result)
    if por_second_hooks:
        require_por_second_hooks(page, instructions, result)
    if ger_first_hooks:
        require_ger_first_hooks(page, instructions, result)
    if african_nations_hooks:
        require_african_nations_hooks(page, instructions, result)
    if hall_of_fame_hooks:
        require_hall_of_fame_hooks(page, instructions, result)
    if national_teams_hooks:
        require_national_teams_hooks(page, instructions, result)
    if rb_greece_hooks:
        require_rb_greece_hooks(page, instructions, result)
    if bra_nat_second_hooks:
        require_bra_nat_second_hooks(page, instructions, result)
    if siprint_hooks:
        require_siprint_hooks(page, instructions, result)
    if database_hooks:
        require_database_hooks(page, instructions, result)
    if match_man_hooks:
        require_match_man_hooks(page, instructions, result)
    if manager_manager_hooks:
        require_manager_manager_hooks(page, instructions, result)
    if discipline_hooks:
        require_discipline_hooks(page, instructions, result)
    if cup_stage_hooks:
        require_cup_stage_hooks(page, instructions, result)
    if bra_reg_central_hooks:
        require_bra_reg_central_hooks(page, instructions, result)
    if bra_reg_parana_hooks:
        require_bra_reg_parana_hooks(page, instructions, result)
    if bra_reg_gaucho_hooks:
        require_bra_reg_gaucho_hooks(page, instructions, result)
    if european_cup_hooks:
        require_european_cup_hooks(page, instructions, result)
    if media_hooks:
        require_media_hooks(page, instructions, result)
    if contract_screens_hooks:
        require_contract_screens_hooks(page, instructions, result)
    if news_screens_hooks:
        require_news_screens_hooks(page, instructions, result)
    if utils_hooks:
        require_utils_hooks(page, instructions, result)
    if file_screens_hooks:
        require_file_screens_hooks(page, instructions, result)
    if match_eng_hooks:
        require_match_eng_hooks(page, instructions, result)
    if db_files_hooks:
        require_db_files_hooks(page, instructions, result)
    if integer_parsing_hooks:
        require_integer_parsing_hooks(page, instructions, result)
    require_formatted_input_hooks(page, instructions, result)
    require_character_conversion_hooks(page, instructions, result)
    if floating_input_hooks:
        require_floating_input_hooks(page, instructions, result)
    if formatted_output_hooks:
        require_formatted_output_hooks(page, instructions, result)
    if allocator_hooks:
        require_allocator_hooks(page, instructions, result)
    if stream_buffer_hooks:
        require_stream_buffer_hooks(page, instructions, result)
    if stream_io_hooks:
        require_stream_io_hooks(page, instructions, result)
    if file_controller_hooks:
        require_file_controller_hooks(page, instructions, result)
    require_file_path_hooks(page, instructions, result)
    require_runtime_lifecycle_hooks(page, instructions, result)
    require_code_fragment_hooks(page, instructions, result)
    require_cpp_object_storage_hooks(page, instructions, result)
    if exception_runtime_hooks:
        require_exception_runtime_hooks(page, instructions, result)
    if compiler_arithmetic_hooks:
        require_compiler_arithmetic_hooks(page, instructions, result)
    if register_context_hooks:
        require_register_context_hooks(page, instructions, result)
    if stdlib_core_hooks:
        require_stdlib_core_hooks(page, instructions, result)
    if time_runtime_hooks:
        require_time_runtime_hooks(page, instructions, result)
    if import_descriptor_hooks:
        require_import_descriptor_hooks(page, instructions, result)
    if engine_initialization_hooks:
        require_engine_initialization_hooks(page, instructions, result, taken_over)
    if record_history_hooks:
        require_record_history_hooks(page, instructions, result, taken_over)
    if match_engine_hooks:
        require_match_engine_hooks(page, instructions, result, taken_over)
    if match_actor_hooks:
        require_match_actor_hooks(page, instructions, result, taken_over)
    if actor_construction_hooks:
        require_actor_construction_hooks(page, instructions, result, taken_over)
    if spatial_role_hooks:
        require_spatial_role_hooks(page, instructions, result, taken_over)
    if marking_pressure_hooks:
        require_marking_pressure_hooks(page, instructions, result, taken_over)
    if match_random_hooks:
        require_match_random_hooks(page, instructions, result, taken_over)
    if actor_attributes_hooks:
        require_actor_attributes_hooks(page, instructions, result, taken_over)
    if awol_records_hooks:
        require_awol_records_hooks(page, instructions, result, taken_over)
    if contract_query_hooks:
        require_contract_query_hooks(page, instructions, result, taken_over)
    if contract_storage_hooks:
        require_contract_storage_hooks(page, instructions, result, taken_over)
    if contract_terms_hooks:
        require_contract_terms_hooks(page, instructions, result, taken_over)
    if contract_review_hooks:
        require_contract_review_hooks(page, instructions, result, taken_over)
    if transfer_manager_hooks:
        require_transfer_manager_hooks(page, instructions, result)
    if transfer_offer_hooks:
        require_transfer_offer_hooks(page, instructions, result, taken_over)
    if transfer_offer_unit_hooks:
        require_transfer_offer_unit_hooks(page, instructions, result)
    if injury_unit_hooks:
        require_injury_unit_hooks(page, instructions, result)
    if finance_hooks:
        require_finance_hooks(page, instructions, result)
    if human_manager_hooks:
        require_human_manager_hooks(page, instructions, result)
    if fog_of_war_hooks:
        require_fog_of_war_hooks(page, instructions, result)
    if comp_hooks:
        require_comp_hooks(page, instructions, result)
    if league_base_hooks:
        require_league_base_hooks(page, instructions, result)
    if cup_base_hooks:
        require_cup_base_hooks(page, instructions, result)
    if comp_util_hooks:
        require_comp_util_hooks(page, instructions, result)
    if player_regen_hooks:
        require_player_regen_hooks(page, instructions, result)
    if game_unit_hooks:
        require_game_unit_hooks(page, instructions, result)
    if font_engine_hooks:
        require_font_engine_hooks(page, instructions, result)
    if font_cpp_hooks:
        require_font_cpp_hooks(page, instructions, result)
    if graph_carbon_hooks:
        require_graph_carbon_hooks(page, instructions, result)
    if assertion_hooks:
        require_assertion_hooks(page, instructions, result)
    if league_engine_hooks:
        require_league_engine_hooks(page, instructions, result)
    if cup_engine_hooks:
        require_cup_engine_hooks(page, instructions, result)
    if match_official_hooks:
        require_match_official_hooks(page, instructions, result)
    if match_stats_hooks:
        require_match_stats_hooks(page, instructions, result)
    if weather_hooks:
        require_weather_hooks(page, instructions, result)
    if comp_stats_hooks:
        require_comp_stats_hooks(page, instructions, result)
    if fix_man_hooks:
        require_fix_man_hooks(page, instructions, result)
    if display_hooks:
        require_display_hooks(page, instructions, result)
    if club_shortlist_storage_hooks:
        require_club_shortlist_storage_hooks(page, instructions, result, taken_over)
    if shortlist_category_hooks:
        require_shortlist_category_hooks(page, instructions, result, taken_over)
    if shortlist_links_hooks:
        require_shortlist_links_hooks(page, instructions, result, taken_over)
    if shortlist_recruitment_hooks:
        require_shortlist_recruitment_hooks(page, instructions, result, taken_over)
    if shortlist_assessment_hooks:
        require_shortlist_assessment_hooks(page, instructions, result, taken_over)
    if shortlist_quotation_hooks:
        require_shortlist_quotation_hooks(page, instructions, result, taken_over)
    if shortlist_policy_hooks:
        require_shortlist_policy_hooks(page, instructions, result, taken_over)
    if profile_qualification_hooks:
        require_profile_qualification_hooks(page, instructions, result, taken_over)
    if contract_draft_hooks:
        require_contract_draft_hooks(page, instructions, result, taken_over)
    if contract_display_hooks:
        require_contract_display_hooks(page, instructions, result, taken_over)
    if money_value_hooks:
        require_money_value_hooks(page, instructions, result, taken_over)
    if money_text_hooks:
        require_money_text_hooks(page, instructions, result, taken_over)
    if money_configuration_hooks:
        require_money_configuration_hooks(page, instructions, result, taken_over)
    if game_config_hooks:
        require_game_config_hooks(page, instructions, result)
    if ruling_bodies_hooks:
        require_ruling_bodies_hooks(page, instructions, result)
    if preferences_actions_hooks:
        require_preferences_actions_hooks(page, instructions, result)
    if preferences_screen_hooks:
        require_preferences_screen_hooks(page, instructions, result)
    if localization_lookup_hooks:
        require_localization_lookup_hooks(page, instructions, result)
    if localization_format_hooks:
        require_localization_format_hooks(page, instructions, result)
    if localization_catalog_hooks:
        require_localization_catalog_hooks(page, instructions, result)
    if range_sampling_hooks:
        require_range_sampling_hooks(page, instructions, result, taken_over=taken_over)
    if match_target_hooks:
        require_match_target_hooks(page, instructions, result, taken_over)
    if match_selection_hooks:
        require_match_selection_hooks(page, instructions, result, taken_over)
    if match_selection_support_hooks:
        require_match_selection_support_hooks(page, instructions, result, taken_over)
    if actor_encounter_hooks:
        require_actor_encounter_hooks(page, instructions, result, taken_over)
    if match_event_hooks:
        require_match_event_hooks(page, instructions, result, taken_over)
    production_routes.verify_adapter_hooks(result, adapter_hooks)
    if actor_flags_hooks:
        require_actor_flags_hooks(page, instructions, result, taken_over)
    if actor_effects_hooks:
        require_actor_effects_hooks(page, instructions, result, taken_over)
    if actor_action_hooks:
        require_actor_action_hooks(page, instructions, result, taken_over=taken_over)
    if actor_policy_hooks:
        require_actor_policy_hooks(page, instructions, result, taken_over)
    if target_acceptance_hooks:
        require_target_acceptance_hooks(page, instructions, result, taken_over=taken_over)
    if team_spatial_hooks:
        require_team_spatial_hooks(page, instructions, result, taken_over)
    if pitch_distance_hooks:
        require_pitch_distance_hooks(page, instructions, result, taken_over)
    if actor_order_hooks:
        require_actor_order_hooks(page, instructions, result, taken_over)
    if movement_choice_hooks:
        require_movement_choice_hooks(page, instructions, result, taken_over)
    if team_line_hooks:
        require_team_line_hooks(page, instructions, result, taken_over)
    if ball_action_hooks:
        require_ball_action_hooks(page, instructions, result)
    if ball_contact_hooks:
        require_ball_contact_hooks(page, instructions, result, taken_over=taken_over)
    if match_discipline_hooks:
        require_match_discipline_hooks(page, instructions, result, taken_over)
    if player_movement_hooks:
        require_player_movement_hooks(page, instructions, result)
    if actor_motion_hooks:
        require_actor_motion_hooks(page, instructions, result, taken_over)
    if player_decision_hooks:
        require_player_decision_hooks(page, instructions, result, taken_over=taken_over)
    if record_query_hooks:
        require_record_query_hooks(page, instructions, result, taken_over)
    if record_group_hooks:
        require_record_group_hooks(page, instructions, result, taken_over)
    if aggregate_object_hooks:
        require_aggregate_object_hooks(page, instructions, result, taken_over)
    if tree_mutation_hooks:
        require_tree_mutation_hooks(page, instructions, result)
    if utility_object_hooks:
        require_utility_object_hooks(page, instructions, result)
    if native_service_hooks:
        require_native_service_hooks(page, instructions, result, taken_over)
    if contract_manager_hooks:
        require_contract_manager_hooks(page, instructions, result)
    return result


# Read-only audits of the indexed export. Each sees only its own connection and
# raises on a changed contract, so they run in parallel; the first failure stops generation.
SELECTABLE_INDEX_AUDITS = (
    require_integer_parsing_index, require_formatted_input_index, require_character_conversion_index,
    require_floating_input_index, require_formatted_output_index, require_allocator_index,
    require_stream_buffer_index, require_stream_io_index, require_file_controller_index,
    require_file_path_index, require_runtime_lifecycle_index, require_code_fragment_index,
    require_cpp_object_storage_index, require_exception_runtime_index, require_compiler_arithmetic_index,
    require_register_context_index, require_stdlib_core_index, require_time_runtime_index,
    require_import_descriptor_index, require_native_service_index, require_engine_initialization_index,
    require_utility_object_index, require_tree_mutation_index, require_aggregate_object_index,
    require_record_history_index, require_match_engine_index, require_match_actor_index,
    require_actor_construction_index, require_spatial_role_index, require_marking_pressure_index,
    require_player_decision_index, require_actor_motion_index, require_match_random_index,
    require_actor_attributes_index,
   
   
    require_awol_records_index, require_contract_query_index, require_contract_storage_index,
    require_contract_terms_index, require_contract_review_index, require_transfer_offer_index,
    require_club_shortlist_storage_index, require_shortlist_category_index, require_shortlist_links_index,
    require_shortlist_recruitment_index, require_shortlist_assessment_index,
    require_shortlist_quotation_index, require_shortlist_policy_index, require_profile_qualification_index,
    require_contract_draft_index, require_contract_display_index, require_money_value_index,
    require_money_text_index, require_money_configuration_index,
    require_preferences_actions_index, require_preferences_screen_index, require_localization_lookup_index,
    require_localization_format_index, require_localization_catalog_index, require_range_sampling_index,
    require_match_target_index, require_match_selection_index, require_match_selection_support_index,
    require_actor_encounter_index, require_match_event_index, require_actor_flags_index,
    require_actor_effects_index, require_target_acceptance_index, require_actor_action_index,
    require_actor_policy_index, require_team_spatial_index, require_pitch_distance_index,
    require_actor_order_index, require_movement_choice_index, require_team_line_index,
    require_ball_action_index, require_ball_contact_index, require_match_discipline_index,
    require_player_movement_index,
    require_record_query_index, require_record_group_index,
)
INDEX_AUDITS = (
    require_list_search, require_tactics_index, require_main_program_index, require_club_history_index,
    require_club_records_index, require_match_pl_index, require_match_eng_index, require_event_inventory,
    require_qsort4x_index, require_date_index, require_game_config_index, require_ruling_bodies_index, require_transfer_offer_unit_index, require_injury_unit_index, require_finance_index, require_human_manager_index, require_fog_of_war_index, require_comp_index, require_league_base_index, require_cup_base_index, require_display_index, require_bra_reg_central_index, require_bra_reg_parana_index, require_bra_reg_gaucho_index, require_european_cup_index, require_media_index, require_utils_index, require_file_screens_index,
    require_inter_amer_cup_index, require_euro_champ_qual_index, require_pol_cup_index, require_croatian_cup_index,
    require_fifa_rankings_index, require_cash_index, require_awol_index, require_siprint_index, require_database_index, require_match_man_index, require_manager_manager_index, require_discipline_index, require_cup_stage_index,
    require_transfer_manager_index, require_db_files_index, require_international_awards_index, require_nation_awards_index,
    require_dispute_index, require_award_manager_index, require_award_shortlist_index, require_transfer_screens_index,
    require_oceania_nations_index, require_news_index, require_news_screens_index, require_screen_manager_index,
    require_contract_manager_index, require_contract_screens_index, require_player_stats_index, require_shortlist_manager_index,
    require_comp_util_index, require_player_regen_index, require_game_unit_index, require_font_engine_index, require_font_cpp_index,
    require_graph_carbon_index, require_assertion_index, require_league_engine_index, require_cup_engine_index,
    require_match_official_index,
    require_match_stats_index,
    require_weather_index,
    require_comp_stats_index,
    require_fix_man_index,
    require_training_manager_index,
    require_training_schedule_index,
    require_training_edit_session_index,
    require_forward_copy_index,
    require_zipdir_index,
    require_record_list_index,
    require_virtual_staff_index,
    require_squad_manager_index, require_key_nation_index, require_fixture_filter_index, require_ruling_body_index,
    require_record_utils_index, require_linked_text_index,
)


def open_worker_index(export, selected, inlining=None, generation=None):
    global WORKER_DB, WORKER_SELECTED, WORKER_LEAVES, WORKER_GENERATION
    WORKER_DB = sqlite3.connect(f"file:{export / 'instructions.sqlite'}?mode=ro", uri=True)
    WORKER_SELECTED, WORKER_LEAVES, WORKER_GENERATION = selected, inlining, generation


def run_selectable_index_audit(audit):
    audit(WORKER_DB, WORKER_SELECTED)


def run_index_audit(audit):
    audit(WORKER_DB)


def generator_pool(jobs, *state):
    # Fork, not spawn: workers need the tables loaded in this process. The
    # parent holds no open database connection or thread when they start.
    return ProcessPoolExecutor(jobs, multiprocessing.get_context("fork"), open_worker_index, state)


def run_index_audits(pool, runner, audits):
    for _ in pool.map(runner, audits): pass


def generate_indexed_page(page):
    """One code page, plus what the parent merges from it. Generation only
    adds to these records and never reads them back, so pages are independent."""
    records = [json.loads(row[0]) for row in WORKER_DB.execute(
        "SELECT body FROM instructions WHERE address>=? AND address<? ORDER BY address",
        (page << 12, (page + 1) << 12))]
    inlining, direct_calls = Inlining(WORKER_LEAVES), DirectOwnerCalls()
    output, generation = WORKER_GENERATION
    path = output / f"page_{page:x}.cpp"
    content = generate_page(page, records, {r["address"] for r in records},
                            block_accounting=True, inlining=inlining, direct_owner_calls=direct_calls, **generation)
    digest = generation_freshness.write_unit(path, content)
    return {"name": path.name, "digest": digest, "count": len(records),
            "fused_sites": [(r["address"], fused_site_kind(r)) for r in records if fused_mnemonic(r)],
            "call_targets": {r["flows"][0] for r in records
                             if r.get("flow") == "UNCONDITIONAL_CALL" and r.get("flows")},
            "inlined": inlining.inlined, "special": inlining.special,
            "called": direct_calls.called, "entry_hooks": direct_calls.entry_hooks}



def main(argv=None, initial_inputs=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("export", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--root", action="append", type=integer, required=True)
    parser.add_argument("--limit", type=int, default=8192)
    parser.add_argument("--all-analyzed", action="store_true",
                        help="Stream every analyzed instruction into native compilation units")
    parser.add_argument("--legacy-unique-storage", action="store_true",
                        help="Materialize translation scratch for comparison with instruction-local temporaries")
    parser.add_argument("--jobs", type=int, default=os.cpu_count(), help="Parallel audit and page workers")
    parser.add_argument("--reuse-generated", type=Path,
                        help="Seed an empty output with independent copies of prior C++; every unit is regenerated and audited")
    args = parser.parse_args(argv)
    if args.all_analyzed and initial_inputs is None:
        initial_inputs = generation_freshness.inputs(args.export)
    routes = production_routes.resolve(production_routes.declarations(), OWNER_REPLACEMENTS)
    if args.limit < 1: raise ValueError("Instruction limit must be positive")
    metadata = json.loads((args.export / "program.json").read_text())
    if metadata["language"] != "PowerPC:BE:32:default":
        raise ValueError("Expected 32-bit big-endian PowerPC")
    if metadata["executableSHA256"] != "91692f95df17cf851e7c1d6dbdecd0bd0a5809ce1937133e209aee859a6b516b":
        raise ValueError("This port's loader layout requires the audited CM 01/02 Mac binary")
    with closing(sqlite3.connect(f"file:{args.export / 'instructions.sqlite'}?mode=ro", uri=True)) as db:
        identity = db.execute("SELECT value FROM metadata WHERE key='executableSHA256'").fetchone()
        if identity != (metadata["executableSHA256"],): raise ValueError("Wrong instruction index")
        selected, missing, seen = {}, set(), set()
        queue = deque(args.root)
        while not args.all_analyzed and queue and len(selected) < args.limit:
            address = queue.popleft()
            if address in seen: continue
            seen.add(address)
            result = db.execute("SELECT body FROM instructions WHERE address=?", (address,)).fetchone()
            if not result:
                missing.add(address)
                continue
            item = json.loads(result[0])
            selected[address] = item
            queue.extend(item["flows"])
            if "fallthrough" in item: queue.append(item["fallthrough"])
    with generator_pool(args.jobs, args.export, None if args.all_analyzed else selected) as pool:
        run_index_audits(pool, run_selectable_index_audit, SELECTABLE_INDEX_AUDITS)
        run_index_audits(pool, run_index_audit, INDEX_AUDITS)
    if args.all_analyzed:
        from actor_attributes_audit import load_actor_attributes_tables
        load_actor_attributes_tables(args.export)
        from awol_records_audit import load_awol_records_tables
        load_awol_records_tables(args.export)
        from contract_storage_audit import load_contract_storage_tables
        load_contract_storage_tables(args.export)
        from contract_terms_audit import load_contract_terms_tables
        load_contract_terms_tables(args.export)
        from contract_review_audit import load_contract_review_tables
        load_contract_review_tables(args.export)
        from transfer_offer_audit import load_transfer_offer_tables
        load_transfer_offer_tables(args.export)
        from club_shortlist_storage_audit import load_club_shortlist_storage_tables
        load_club_shortlist_storage_tables(args.export)
        from shortlist_category_audit import load_shortlist_category_tables
        load_shortlist_category_tables(args.export)
        from shortlist_links_audit import load_shortlist_links_tables
        load_shortlist_links_tables(args.export)
        from shortlist_recruitment_audit import load_shortlist_recruitment_tables
        load_shortlist_recruitment_tables(args.export)
        from shortlist_assessment_audit import load_shortlist_assessment_tables
        load_shortlist_assessment_tables(args.export)
        from shortlist_quotation_audit import load_shortlist_quotation_tables
        load_shortlist_quotation_tables(args.export)
        from shortlist_policy_audit import load_shortlist_policy_tables
        load_shortlist_policy_tables(args.export)
        from profile_qualification_audit import load_profile_qualification_tables
        load_profile_qualification_tables(args.export)
        from contract_draft_audit import load_contract_draft_tables
        load_contract_draft_tables(args.export)
        from contract_display_audit import load_contract_display_tables
        load_contract_display_tables(args.export)
        from money_value_audit import load_money_value_tables
        load_money_value_tables(args.export)
        from money_text_audit import load_money_text_tables
        load_money_text_tables(args.export)
        from money_configuration_audit import load_money_configuration_tables
        load_money_configuration_tables(args.export)
        from preferences_actions_audit import load_preferences_actions_tables
        load_preferences_actions_tables(args.export)
        from preferences_screen_audit import load_preferences_screen_tables
        load_preferences_screen_tables(args.export)
        from localization_lookup_audit import load_localization_lookup_tables
        load_localization_lookup_tables(args.export)
        from localization_format_audit import load_localization_format_tables
        load_localization_format_tables(args.export)
        from localization_catalog_audit import load_localization_catalog_tables
        load_localization_catalog_tables(args.export)
        from player_movement_audit import load_player_movement_tables
        load_player_movement_tables(args.export)
        from ball_action_audit import load_ball_action_tables
        load_ball_action_tables(args.export)
        from ball_contact_audit import load_ball_contact_tables
        load_ball_contact_tables(args.export)
        load_actor_action_table(args.export)
    with closing(sqlite3.connect(f"file:{args.export / 'instructions.sqlite'}?mode=ro", uri=True)) as db:
        native_leaves = load_leaves(db, None if args.all_analyzed else selected)
        native_sort = load_sort8(db, None if args.all_analyzed else selected)
        divisions = quotient_free_divisions(db)
        inlining = Inlining({target: body for target, body in inline_leaves(db, divisions).items()
                             if args.all_analyzed or all(address in selected for address in range(target, target + 4 * len(body) + 4, 4))})
    if args.reuse_generated:
        reused = seed_generated(args.reuse_generated, args.output)
        print(f"Seeded generated C++: {reused['clonedFiles']} copy-on-write files; {reused['copiedFiles']} regular copies", flush=True)
    args.output.mkdir(parents=True, exist_ok=True)
    # Invalidate completion before touching generated units, so interruption
    # cannot leave an old manifest claiming the new partial output is complete.
    (args.output / "compilation.json").unlink(missing_ok=True)
    pages = defaultdict(list)
    for address, item in sorted(selected.items()): pages[address >> 12].append(item)
    outputs = {}
    rendered = {}
    direct_calls = DirectOwnerCalls()
    production_hooks = production_hook_options(routes, complete=args.all_analyzed)
    call_targets = {item["flows"][0] for item in selected.values()
                    if item.get("flow") == "UNCONDITIONAL_CALL" and item.get("flows")}
    generated_count = len(selected)
    fused_sites = [(address, fused_site_kind(item)) for address, item in selected.items() if fused_mnemonic(item)]
    if args.all_analyzed:
        # Keep memory bounded to one code page. Game-derived instruction JSON
        # does not need to be held in a multi-gigabyte Python object graph.
        generated_count = 0
        with closing(sqlite3.connect(f"file:{args.export / 'instructions.sqlite'}?mode=ro", uri=True)) as db:
            page_ids = [row[0] for row in db.execute("SELECT DISTINCT address >> 12 FROM instructions ORDER BY address")]
        generation = (args.output, dict(local_temporaries=not args.legacy_unique_storage, userops=metadata['userops'],
                                        nontrapping_divisions=divisions, register_frame_lowering=True,
                                        **production_hooks))
        direct_owner_entries()  # Cached here, so workers don't each read the sources again.
        with generator_pool(args.jobs, args.export, None, inlining.leaves, generation) as pool:
            for page, result in zip(page_ids, pool.map(generate_indexed_page, page_ids)):
                fused_sites.extend(result["fused_sites"])
                call_targets.update(result["call_targets"])
                inlining.inlined.update(result["inlined"])
                inlining.special.update(result["special"])
                direct_calls.called.update(result["called"])
                direct_calls.entry_hooks.update(result["entry_hooks"])
                pages[page] = []
                outputs[result["name"]] = None
                rendered[result["name"]] = result["digest"]
                generated_count += result["count"]
        if generated_count != metadata["instructionCount"]: raise ValueError("Incomplete indexed listing")
        queue.clear()
    for page, instructions in pages.items():
        if not args.all_analyzed:
            outputs[f"page_{page:x}.cpp"] = generate_page(page, instructions, selected,
                                                       local_temporaries=not args.legacy_unique_storage,
                                                       userops=metadata['userops'], block_accounting=True, inlining=inlining,
                                        nontrapping_divisions=divisions, direct_owner_calls=direct_calls,
                                        **production_hooks)
    inlining.require_plain()
    direct_calls.require_standard()
    print(f"Inlined leaves: {len(inlining.inlined)} routines", flush=True)
    print(f"Owners called in place: {len(direct_calls.called)}", flush=True)
    code = ['#include "aot_runtime.hpp"', '#include "aot_integrity.hpp"', "namespace cm::aot {"]
    for page in pages: code.append(f"bool page_{page:x}(State&);")
    code += ["bool dispatch_page(State& s) {", "switch (s.pc >> 12) {"]
    for page in pages: code.append(f"case 0x{page:x}: return page_{page:x}(s);")
    code += ["default: return false;", "}", "}",
             "const char* import_name(std::uint32_t address) {", "switch (address) {"]
    imports = [symbol for symbol in metadata["symbols"]
               if symbol["space"] == "ram" and symbol["name"].startswith(".import::")]
    for symbol in imports:
        code.append(f"case {symbol['address']}: return {json.dumps(symbol['name'][9:])};")
    # The dispatcher skips import_name for PCs outside the import stubs.
    stubs = sorted(int(symbol["address"]) for symbol in imports) or [0, -4]
    code += ["default: return nullptr;", "}", "}",
             f"extern const std::uint32_t import_stubs_begin = 0x{stubs[0]:x}, import_stubs_end = 0x{stubs[-1] + 4:x};",
             "void load_program(State& s, const std::filesystem::path& directory) {"]
    for segment in metadata["segments"]:
        if segment["initialized"]:
            with (args.export / segment["file"]).open("rb") as stream:
                digest = hashlib.file_digest(stream, "sha256").hexdigest()
            code.append(f"load_verified(s.memory, {segment['address']}, directory / {json.dumps(segment['file'])}, {segment['size']}, {json.dumps(digest)});")
        else: code.append(f"s.memory.map({segment['address']}, {segment['size']});")
    # Ghidra's PEF loader represents imported transition vectors as four-byte
    # placeholders. Real CFM calls dereference an eight-byte {entry, TOC} pair.
    # Resolve the exact annotated import pointer slots, never scan/patch arbitrary
    # data words that happen to equal an import address.
    imports = {s["address"] for s in metadata["symbols"]
               if s["space"] == "ram" and s["name"].startswith(".import::")}
    vectors = [s for s in metadata["symbols"] if s["space"] == "ram" and s["name"].startswith(".TVect::")]
    code.append(f"s.memory.map(0x60000000, {len(vectors) * 8});")
    for index, vector in enumerate(vectors):
        address = vector["address"]
        segment = next(s for s in metadata["segments"]
                       if s["initialized"] and s["address"] <= address < s["address"] + s["size"])
        with (args.export / segment["file"]).open("rb") as stream:
            stream.seek(address - segment["address"])
            imported = struct.unpack(">I", stream.read(4))[0]
        if imported not in imports: raise ValueError("Unrecognized imported transition vector")
        native_vector = 0x60000000 + index * 8
        code += [f"s.memory.write<4>({address}, {native_vector});",
                 f"s.memory.write<4>({native_vector}, {imported});",
                 f"s.memory.write<4>({native_vector + 4}, 0);"]
    code += ["s.memory.map(0x70000000, 0x100000);", "s.wr<4>(4, 0x700fff00);",
             "s.wr<4>(8, 0x108bba90);", f"s.wr<4>(4128, return_sentinel);", "}", "}"]
    outputs["program.cpp"] = "\n".join(code) + "\n"
    outputs["fused_sites.cpp"] = render_fused_sites(fused_sites)
    outputs["leaves.cpp"] = render_leaves(inlining.leaves, metadata['userops'])
    outputs["divisions.cpp"] = render_divisions(divisions)
    outputs["watched_routines.cpp"] = render_watched_routines(call_targets)
    in_place, charged = direct_owner_table(direct_calls.entry_hooks, lambda page: outputs.get(f"page_{page:x}.cpp") or
                                           (args.output / f"page_{page:x}.cpp").read_text())
    require_watched_in_place(in_place, direct_calls.entry_hooks, observed_instructions(checks=False))
    print(f"Owners C++ calls in place: {len(in_place)} ({len(charged)} left out: entered through a charged case)", flush=True)
    outputs["direct_owners.cpp"] = render_direct_owners(in_place)
    outputs["native_record_fields.cpp"] = generate_native_record_fields(native_leaves,
        lambda page, records, chosen: generate_page(page, records, chosen,
            native_record_field_hooks=False, database_hooks=False, native_leaf_lowering=True, userops=metadata['userops'],
            block_accounting=True, nontrapping_divisions=divisions))
    sort_hooks = {name: False for name in inspect.signature(generate_page).parameters if name.endswith('_hooks')}
    outputs["native_sort8.cpp"] = generate_sort8(native_sort,
        lambda page, records, chosen: generate_page(page, records, chosen,
            **sort_hooks, native_leaf_lowering=True, userops=metadata['userops'], block_accounting=True,
            nontrapping_divisions=divisions))
    # Remove only stale generated pages, after all code generation has succeeded.
    for stale in args.output.glob("page_*.cpp"):
        if stale.name not in outputs: stale.unlink()
    for filename, content in outputs.items():
        if content is None: continue
        path = args.output / filename
        rendered[filename] = generation_freshness.write_unit(path, content)
    manifest = {"purpose": "Bounded ahead-of-time compilation experiment; not a playable game",
                "executableSHA256": metadata["executableSHA256"], "roots": args.root,
                "instructions": generated_count, "pages": len(pages),
                "allAnalyzedInstructions": args.all_analyzed,
                "instructionLocalTemporaries": not args.legacy_unique_storage,
                "semanticReplacements": [{"entry": f"0x{entry:x}", "module": module}
                                         for entry, module in OWNER_REPLACEMENTS
                                         if (args.all_analyzed and entry >> 12 in pages) or
                                         (entry in selected and module.removesuffix("_adapter") not in production_routes.ADAPTERS)],
                "sourceFixups": [
                    {"address": f"0x{address:x}", "purpose": purpose}
                    for address, purpose in (
                        *((site, f"Skip unused null-{label} descriptor lookup for default background")
                          for site, (_, _, _, label) in NULL_BACKGROUND_GETTER_CALLS.items()),
                        *((site, "Title value 0 for a club list opened without a nation")
                          for site in FIND_LIST_TITLE_READS),
                        *((site, "No club in a club list opened without a nation")
                          for site in FIND_LIST_FILTERS),
                        *((site, "Skip an ended transfer offer in a player profile's kept offer list")
                          for site in PROFILE_OFFER_READS),
                        (COMMENTARY_SOUND_READ, "No sound for a commentary event without lines"),
                        (COMMENTARY_PACE_READ, "Pace 0 for a commentary event without lines"),
                        (0x10774c24, "Require progress when an optimistic heap hint repeats a failed pool allocation"),
                        (0x1034f1f8, "Exclude the retired Inter-American Cup from ruling-body counts after 1998"),
                        (0x1034f318, "Skip creating the retired Inter-American Cup after 1998"),
                        (0x10345bb0, "Scope retirement creation policy to new careers, preserving loaded history"),
                        (0x10482ca0, "Suspend daily processing of the retired Inter-American Cup"),
                        (0x101312b8, "Exclude the retired Inter-American Cup from annual processing"),
                        (0x10131c00, "Skip the publisher opening splash and its wait"),
                        (0x1048aa94, "Cancel only unplayed post-1998 Inter-American fixtures while reading"),
                        (0x1049dfa8, "Suppress future host announcements for the retired Inter-American Cup"),
                        (0x102a9e74, "Omit the retired Inter-American Cup from the sidebar menu"))
                    if (args.all_analyzed and address >> 12 in pages) or address in selected],
                "quotientFreeDivisions": len(divisions),
                "missingStaticTargets": sorted(missing),
                "pendingTargets": sorted(set(queue) - seen), "files": sorted(outputs)}
    if args.all_analyzed:
        production_routes.verify_emission(routes, args.output)
        manifest["productionRoutes"] = routes
    generation_freshness.publish(args.output, manifest, args.export, initial_inputs, rendered)
    print(f"Generated {generated_count:,} original instructions across {len(pages)} native compilation units")
    print(f"Missing static targets: {len(missing)}; pending targets: {len(manifest['pendingTargets'])}")


if __name__ == "__main__":
    main()
