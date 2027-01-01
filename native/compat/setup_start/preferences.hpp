#pragma once
#include "launch.hpp"
#include "date_adapter.hpp"
#include "match_debugging.hpp"
#include "new_screens.hpp"
#include "parallel_matches.hpp"
#include "settings_toggle.hpp"
#include <optional>

namespace cm::aot::setup_start {
inline void initializeSeasonDates(State& s, Port* port) {
    Launch call(s, 0x103563e0, port);
    call.save<32>();
    call.load(3, -0x7a9c);
    call.push(0x40);
    call.owned<try_modern_date>(0x10715880, 0x103563f4);
    call.load(3, -0x63c8);
    call.owned<try_modern_date>(0x10715880, 0x103563fc);
    call.restore<32>(0x40);
}

// Both callers publish a private editable copy in slot zero. An unsuccessful
// allocation still publishes a null slot and installs the opening mode.
struct PreferencesSession : Launch {
    using Launch::Launch;
    void beginOptions() {
        if (native_debugging_available()) begin_debugging_options();
        if (new_screens_available()) begin_new_screens_options();
        if (parallel_matches_available()) begin_parallel_matches_options();
        save<32>();
        spill(31);
    }
    Word allocateCopy(std::optional<Word> reference, Word allocationBack, Word copyBack) {
        auto& s = c.s;
        c.set(3, 0x150);
        service<0x10773520, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            allocationBack, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        const auto edit = keep(29, c.r(3));
        record(edit);
        if (edit) {
            // The start screen fetches the cell only after allocation. The
            // in-game opener keeps the cell but rereads the primary object.
            if (!reference) reference = load(4, -0x7ac8);
            c.set(4, c.u32(*reference));
            owned<try_modern_game_config>(0x1013f410, copyBack);
        }
        return edit;
    }
    void publish(Word copy, Word mode, Word back) {
        history(0, copy, back);
        history(1, mode, back + 20);
    }
    void fromStart() {
        beginOptions();
        manager.base = load(31, -0x7bb0);
        c.set(6, 1);
        spill(30);
        const auto mode = keep(30, c.r(3));
        load(4, -0x4eb4);
        c.set(3, manager.base);
        spill(29);
        c.set(7, 0);
        load(5, -0x4eb8);
        c.set(8, 0);
        push(0x50);
        if (flag(invoke<0x1073e4b0>(0x1033ceac)))
            publish(allocateCopy(std::nullopt, 0x1033cebc, 0x1033ced0), mode & 255, 0x1033cee4);
        restore<29>(0x50);
    }
    void fromGame() {
        beginOptions();
        load(5, -0x4eb8);
        spill(30);
        load(4, -0x4eb4);
        spill(29);
        const auto reference = load(30, -0x7ac8);
        save_link();
        const bool active = flag(c.r(3));
        manager.base = load(31, -0x7bb0);
        allocate_frame(0x50);
        const Word back = active ? 0x1033cfc4 : 0x1033cf64;
        if (flag(invoke<0x1073e4b0>(back, {manager.base, c.r(4), c.r(5), 1, 0, 0})))
            publish(allocateCopy(reference, back + 16, back + 32), active ? 3 : 2, back + 52);
        restore<29>(0x50);
    }
};
inline void openPreferences(State& s, Port* port) {
    PreferencesSession(s, 0x1033ce70, port).fromStart();
}
inline void reopenPreferences(State& s, Port* port) {
    PreferencesSession(s, 0x1033cf20, port).fromGame();
}
} // namespace cm::aot::setup_start
