cmake_minimum_required(VERSION 3.28)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(DisciplineRules LANGUAGES CXX)
    enable_testing()
    set(CMAKE_CXX_EXTENSIONS OFF)
endif()

add_library(cm_discipline_rules INTERFACE review.hpp)
target_compile_features(cm_discipline_rules INTERFACE cxx_std_23)

add_executable(cm-discipline-rule-checks ../../../Tests/discipline/review.cpp)
# dev.sh discovers previously built checkers at the build root.
set_target_properties(cm-discipline-rule-checks PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
target_link_libraries(cm-discipline-rule-checks PRIVATE cm_discipline_rules)
target_include_directories(cm-discipline-rule-checks PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
add_test(NAME discipline_review_rules COMMAND cm-discipline-rule-checks)
