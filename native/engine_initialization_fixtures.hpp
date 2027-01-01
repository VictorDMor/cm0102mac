#pragma once
#include "platform.hpp"
#include "semantic_io_checks.hpp"
#include "engine_initialization_adapter.hpp"
#include "database_adapter.hpp"
#include "display_adapter.hpp"
#include "guest_frame_observation.hpp"
#include "routine_check.hpp"
#include "siprint_adapter.hpp"
#include "setup_start_adapter.hpp"
#include "compat/runtime/family_dispatch.hpp"
#include <unistd.h>
#include <copyfile.h>
#include <cstdlib>

namespace cm::engine_initialization_checks {
// The legacy adapter no longer sees these entries. Observe their native
// frames and use each module's own route for the reference side.
inline constexpr auto setup_date = setup_start::Index::find(0x103563e0);
static_assert(setup_date != setup_start::Index::missing);
inline void original_dates(State& s, std::uint32_t entry) {
    compat::original_family_body(s, entry, setup_start_diagnostics(s));
}
struct ModuleOwner {
    std::uint32_t entry, end;
    bool (*invoke)(State&, std::uint32_t);
    RoutineRunner original;
};
inline constexpr ModuleOwner owners[] = {
    {0x100de3b0, 0x100de408, try_modern_database, database_run_original},
    {0x103563e0, 0x1035640c, try_modern_setup_start, original_dates},
    {0x107259a0, 0x107259fc, try_modern_display, display_run_original},
    {0x1074d340, 0x1074d37c, try_modern_siprint, siprint_run_original},
};
inline const ModuleOwner* module_owner(std::uint32_t entry) {
    for (const auto& owner : owners) if (owner.entry == entry) return &owner;
    return nullptr;
}

class ModuleFrames {
    static inline ModuleFrames* active = nullptr;
    State& state;
    std::array<unsigned, engine_initialization::entries.size()> counts{};
    static void observe(State& s, std::uint32_t entry) noexcept {
        if (&s != &active->state || !module_owner(entry)) return;
        for (unsigned i = 0; i < active->counts.size(); ++i)
            if (entry == engine_initialization::entries[i]) ++active->counts[i];
    }
public:
    explicit ModuleFrames(State& s) : state(s) {
        cm::semantic_io_checks::require(!native_scope_probe, "Initializer probe already installed");
        active = this;
        native_scope_probe = observe;
    }
    ~ModuleFrames() { native_scope_probe = nullptr; active = nullptr; }
    ModuleFrames(const ModuleFrames&) = delete;
    ModuleFrames& operator=(const ModuleFrames&) = delete;
    void check(unsigned i, bool fallback = false) const {
        const auto& d = engine_initialization_diagnostics(state);
        cm::semantic_io_checks::require(counts[i] == unsigned(!fallback) && !d.calls[i] && !d.returns[i] &&
            !d.original_calls[i] && !d.profile_original_calls[i] && !d.transfers[i] && !d.faults[i] && !d.budget_stops[i],
            hex_address(engine_initialization::entries[i]) + " module frame count outside the legacy adapter");
    }
};

// Both independent platforms see the same private resource-file copy. User
// state stays separate; no installed game, save or preference is written.
struct NativeEnvironment {
    std::filesystem::path path;
    NativeEnvironment(State& original, State& modern) {
        auto pattern = (std::filesystem::temp_directory_path() / "cm-initialization-XXXXXX").string();
        cm::semantic_io_checks::require(mkdtemp(pattern.data()), "Private native initialization environment");
        path = pattern; std::filesystem::create_directory(path / "Game");
        const char* source = std::getenv("CM_AOT_ORIGINAL_APPLICATION");
        cm::semantic_io_checks::require(source && *source, "Explicit original resource file for production initialization checks");
        const auto resource_file = path / "Game/CM 01-02";
        cm::semantic_io_checks::require(copyfile(source, resource_file.c_str(), nullptr, COPYFILE_ALL) == 0,
            "Private original resource file copy with resource fork and metadata");
        original.platform = std::make_shared<NativePlatform>(path / "Game", path / "OriginalUser", AudioMode::offline);
        modern.platform = std::make_shared<NativePlatform>(path / "Game", path / "ModernUser", AudioMode::offline);
    }
    ~NativeEnvironment() { std::error_code ignored; std::filesystem::remove_all(path, ignored); }
};
inline void prepare_initializer(State& original, State& modern, unsigned index) {
    if (index != 19) return;
    // The final array constructor queries the file controller through its CFM
    // vectors. The original startup root creates that controller at entry 16
    // before entry 19. Preserve that real prerequisite in isolated entry checks.
    for (State* state : {&original, &modern}) {
        auto& diagnostics = engine_initialization_diagnostics(*state);
        diagnostics.original = true;
        state->wr<4>(4128, return_sentinel);
        state->pc = engine_initialization::entries[16];
        run_until(*state, return_sentinel);
        cm::semantic_io_checks::require(state->pc == return_sentinel &&
            state->memory.read<4>(state->memory.read<4>(state->r<4>(8) - 0x3e70) + 4) != 0,
            "Original file-controller prerequisite published its CFM vector");
        diagnostics = EngineInitializationDiagnostics{};
    }
    cm::semantic_io_checks::Image(original).compare(modern, "Identical original initializer prerequisite");
    cm::semantic_io_checks::require(original.executed == modern.executed,
        "Identical original prerequisite accounting");
}
}
