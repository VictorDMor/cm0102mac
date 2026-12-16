// Exercise each switch independently of the binding and of source discovery.
#include "compat/replay/original_routes.hpp"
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
#include "record_group_adapter.hpp"
#include "record_history_adapter.hpp"
#include "record_query_adapter.hpp"
#include "tree_mutation_adapter.hpp"
#include "utility_object_adapter.hpp"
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
    {"CM_AOT_MATCH_ENGINE_ORIGINAL", [](const State& s) { return match_engine_diagnostics(s).original; }},
    {"CM_AOT_MATCH_EVENT_ORIGINAL", [](const State& s) { return match_event_diagnostics(s).original; }},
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
    {"CM_AOT_TREE_MUTATION_ORIGINAL", [](const State& s) { return tree_mutation_diagnostics(s).original; }},
    {"CM_AOT_UTILITY_OBJECT_ORIGINAL", [](const State& s) { return utility_object_diagnostics(s).original; }},
};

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
