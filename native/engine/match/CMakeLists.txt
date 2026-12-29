cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(MatchRules LANGUAGES CXX)
    enable_testing()
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

add_library(cm_match_rules INTERFACE attendance.hpp attendance_places.hpp attendance_places.inc
    venue.hpp hosts.hpp captain.hpp city.hpp condition.hpp ../random/draw.hpp space.hpp tendencies.hpp
    events.hpp qualification.hpp transitions.hpp emission.hpp archive.hpp catalog.hpp catalog_import.hpp
    commentary.hpp expansion.hpp mentions.hpp)
target_compile_features(cm_match_rules INTERFACE cxx_std_23)

foreach(rule IN ITEMS attendance venue captain space tendency events commentary catalog expansion)
    set(target cm-match-${rule}-rule-checks)
    add_executable(${target} "../../../Tests/match/${rule}.cpp")
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    target_link_libraries(${target} PRIVATE cm_match_rules)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_SOURCE_DIR}/..")
endforeach()
add_test(NAME match_attendance_rules COMMAND cm-match-attendance-rule-checks)
add_test(NAME match_venue_rules COMMAND cm-match-venue-rule-checks)
add_test(NAME match_captain_rules COMMAND cm-match-captain-rule-checks)
add_test(NAME match_space_rules COMMAND cm-match-space-rule-checks)
add_test(NAME match_tendency_rules COMMAND cm-match-tendency-rule-checks)
add_test(NAME match_event_rules COMMAND cm-match-events-rule-checks)
add_test(NAME match_commentary_rules COMMAND cm-match-commentary-rule-checks)
add_test(NAME match_catalog_rules COMMAND cm-match-catalog-rule-checks)
add_test(NAME match_expansion_rules COMMAND cm-match-expansion-rule-checks)
