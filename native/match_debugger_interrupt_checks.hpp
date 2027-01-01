#pragma once
#include "aot_runtime.hpp"

namespace cm::aot::match_debugger {
// A native intervention can finish without stepping another generated
// instruction. Inject the runtime's budget failure just after the selected
// store, when the edit is visible but the session has not accepted it.
template<unsigned Width>
bool interrupt_after_write(State& state, std::uint32_t address, std::uint32_t value, const auto& action) {
    struct Cut final : MemoryObserver {
        State& state;
        MemoryObserver* previous;
        std::uint32_t address, value;
        bool reached = false;
        Cut(State& s, std::uint32_t target, std::uint32_t expected)
            : state(s), previous(s.memory.observer), address(target), value(expected) { s.memory.observer = this; }
        ~Cut() { state.memory.observer = previous; }
        void mapped(std::uint32_t at, std::uint64_t size) override { if (previous) previous->mapped(at, size); }
        void cleared(std::uint32_t at, std::uint64_t size) override { if (previous) previous->cleared(at, size); }
        void written(std::uint32_t at, const std::uint8_t* bytes, std::size_t size) override {
            if (previous && previous->observes_write(at, size)) previous->written(at, bytes, size);
            if (at != address || size != Width || read_be<Width>(bytes) != value) return;
            reached = true;
            state.budget = state.executed;
            instruction_budget_exhausted();
        }
    } cut(state, address, value);
    try { action(); }
    catch (const std::runtime_error& error) {
        if (!cut.reached || std::string_view(error.what()) != "Native instruction budget exhausted") throw;
        return true;
    }
    return false;
}
}
