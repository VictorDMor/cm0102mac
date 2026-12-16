cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(TrainingRules LANGUAGES CXX)
    enable_testing()
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

add_library(cm_training_rules INTERFACE adjustments.hpp aptitude.hpp archive.hpp coaching.hpp daily.hpp
    edit_session.hpp effects.hpp positions.hpp position_update.hpp progression.hpp retraining.hpp schedule_file.hpp
    schedules.hpp workload.hpp)
target_compile_features(cm_training_rules INTERFACE cxx_std_23)

function(training_rules_test name target source)
    add_executable(${target} "../../../Tests/training/${source}")
    set_target_properties(${target} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
    target_link_libraries(${target} PRIVATE cm_training_rules)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/..")
    add_test(NAME ${name} COMMAND ${target})
endfunction()
training_rules_test(training_rules cm-training-rule-checks rules.cpp)
training_rules_test(training_schedule_rules cm-training-schedule-rule-checks schedule/rules.cpp)
training_rules_test(training_edit_session_rules cm-training-edit-session-rule-checks edit/rules.cpp)
