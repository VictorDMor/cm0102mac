cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(DisciplineRules LANGUAGES CXX)
    enable_testing()
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

add_library(cm_discipline_rules INTERFACE review.hpp suspension.hpp)
target_compile_features(cm_discipline_rules INTERFACE cxx_std_23)

function(discipline_check target rule)
    add_executable(${target} "../../../Tests/discipline/${rule}.cpp")
    # dev.sh discovers previously built checkers at the build root.
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    target_link_libraries(${target} PRIVATE cm_discipline_rules)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    add_test(NAME discipline_${rule}_rules COMMAND ${target})
endfunction()

discipline_check(cm-discipline-rule-checks review)
discipline_check(cm-discipline-suspension-checks suspension)
