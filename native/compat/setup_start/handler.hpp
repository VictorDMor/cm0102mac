#pragma once
#include "launch.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "file_controller_adapter.hpp"
#include "file_screens_adapter.hpp"
#include "preferences_actions_adapter.hpp"
#include "setup_start_adapter.hpp"
#include "start_screen.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::setup_start {
struct Handler : Launch {
    using Launch::Launch;
    Word event{}, running{};
    void begin() {
        save<17>();
        manager.base = load(29, -0x7bb0);
        event = keep(31, c.r(3));
        load(24, -0x63c4);
        load(20, -0x4e34);
        load(25, -0x7a80);
        load(26, -0x7bc8);
        load(27, -0x7bb8);
        preferences = load(28, -0x7ac8);
        quick = load(21, -0x743c);
        running = load(22, -0x7bac);
        message = load(23, -0x7ba8);
        pool = load(30, -0x4e18);
        push(0x770);
    }
    void settings(bool user, Word back) {
        c.set(3, user);
        owned<try_modern_preferences_actions>(0x1033ce70, back);
    }
    bool configuration() {
        // When both files exist, prepare the quick start before auto setup.
        const auto quickConfig = pool + 0xcd, autoConfig = pool + 0xdd;
        const bool preparing = flag(invoke<0x10739d60>(0x103349d4, {quickConfig}));
        if (preparing && !flag(invoke<0x10341cb0>(0x103349e4, {quickConfig})))
            alert({0x2b5, 0xd0, 0x68, 0x10334a04}, running);
        if (flag(invoke<0x10739d60>(preparing ? 0x10334a44 : 0x10334acc, {autoConfig}))) {
            if (!flag(invoke<0x10341f50>(preparing ? 0x10334a58 : 0x10334ae0, {autoConfig, 0}))) {
                if (preparing)
                    alert({0x2bc, 0xb0, 0x60, 0x10334a78}, running);
                else
                    alert({0x2cc, 0x90, 0x58, 0x10334b00}, running);
            }
            return true;
        }
        if (preparing) invoke<0x1076f7d0>(0x10334ac0, {0});
        return false;
    }
    void freePath(Word file, Word back) {
        auto& s = c.s;
        c.set(3, file);
        service<0x10773610, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    Word open(Word file, FileAction action) {
        choose(file, action, 0x10334bbc);
        if (!flag(invoke<0x10346bc0>(0x10334bd0, {file}))) {
            freePath(file, 0x10334be0);
            if (flag(c.u8(c.toc(-0x63cc)))) {
                const bool isQuick = flag(c.u8(quick));
                invoke<0x10340d40>(isQuick ? 0x10334c04 : 0x10334c10, {!isQuick});
                return handled;
            }
            if (flag(c.u8(c.toc(-0x63d0)))) {
                const bool isQuick = flag(c.u8(quick));
                invoke<0x103410b0>(isQuick ? 0x10334c3c : 0x10334c48, {!isQuick});
                return handled;
            }
            alert({0x30e, 0x70, 0x50, 0x10334c68}, running);
            invoke<0x1076f7d0>(0x10334ca8, {Word(-1)});
        }
        freePath(file, 0x10334cb0);
        reconfigure(action, 0x10334cb8);
        const Word ready = invoke<0x103556e0>(0x10334cd4, {0});
        c.compare(0, std::int32_t(ready), 0);
        if (!ready) {
            invoke<0x10338a90>(0x10334ce0);
            invoke<0x10339920>(0x10334ce4);
            return handled;
        }
        if (!flag(invoke<0x10354eb0>(0x10334cf0))) return leave;
        invoke<0x10338a90>(0x10334cfc);
        return handled;
    }
    void showError(Word file) {
        const bool deleting = file != 0;
        if (deleting) c.set(5, file);
        const auto body = keep(18, invoke<0x10727890>(deleting ? 0x10334d64 : 0x10335110,
                                                      {c.r(27), pool + (deleting ? 0xfd : 0x15e)}));
        const auto title =
            keep(17, invoke<0x10727890>(deleting ? 0x10334d74 : 0x10335120,
                                        {c.sp() + (deleting ? 0x668 : 0xf0), pool + (deleting ? 0xec : 0x147)}));
        invoke<0x10355cf0>(deleting ? 0x10334d7c : 0x10335128);
        c.set({{4, title}, {5, body}, {6, 0}, {7, Word(c.i16(c.r(26)))}, {8, Word(c.i16(c.r(25)))}, {9, 0}});
        owned<try_modern_file_screens>(0x100f05a0, deleting ? 0x10334da0 : 0x1033514c);
    }
    // A cancelled dialog or a successful deletion falls through to the
    // current control. A failed deletion displays the error and consumes it.
    Word pending() {
        if (!flag(c.u8(manager.base + 0x2c5f))) return 0;
        const Word request = keep(19, manager.action());
        const auto action = FileAction(keep(18, c.u32(request)));
        const bool loading = action == FileAction::quick || action == FileAction::saved;
        if (!loading && action != FileAction::remove) return 0;
        // Each accepted action reaches the settings call on an equality branch.
        c.compare(0, 0, 0);
        c.set(3, c.u32(preferences));
        c.put32(request, 0);
        invoke<0x1013feb0>(loading ? 0x10334b74 : 0x10334d2c);
        const Word slot = keep(loading ? 3 : 17, manager.path());
        const Word file = keep(loading ? 17 : 19, c.u32(slot));
        const bool selected = present(file);
        c.put32(slot, 0);
        if (!selected) return 0;
        if (loading) {
            c.compare(0, std::int32_t(action), 4);
            return open(file, action);
        }
        auto& s = c.s;
        c.set(3, file);
        service<0x10776690, try_modern_file_controller, file_controller_entries>(
            0x10334d4c, s.file_controller_original, s.file_controller_entry_original,
            s.file_controller_original_resume, s.file_controller_observer);
        const Word error = c.r(3);
        c.compare(0, std::int32_t(error), 0);
        if (error) {
            showError(file);
            freePath(file, 0x10334da8);
            return handled;
        }
        freePath(file, 0x10334db8);
        c.put32(slot, 0);
        return 0;
    }
    void browser(FileAction action) {
        const bool isQuick = action == FileAction::quick, resume = action == FileAction::saved;
        Word folder, filename = 0;
        if (isQuick) {
            c.set({{3, pool + 2}, {4, pool + 0x130}});
            owned<try_modern_utils>(0x10746280, 0x10334e70);
            folder = c.r(20);
            invoke<0x1077dbf0>(0x10334e7c, {folder, c.r(3)});
        } else {
            const Word config = c.u32(preferences);
            folder = config + 12;
            if (resume) {
                keep(21, config);
                filename = keep(20, config + 0x10c);
            } else {
                c.set(4, config);
                keep(20, folder);
            }
        }
        const Word position = isQuick ? 0x10334e84 : resume ? 0x10334f50 : 0x1033501c;
        const Word x = keep(19, Word(std::int16_t(invoke<0x10355d30>(position, {0}))));
        const Word y = keep(18, Word(std::int16_t(invoke<0x10355d30>(position + 12, {1}))));
        const Word titleBuffer = c.sp() + (isQuick ? 0x4d8 : resume ? 0x348 : 0x1b8);
        const Word title = keep(17, invoke<0x10727890>(position + 28, {titleBuffer, pool + 0x131}));
        invoke<0x10727890>(position + 44, {titleBuffer + 0xc8, pool + (isQuick ? 0x58 : resume ? 0x69 : 0x7c)});
        c.put32(c.sp() + 0x38, x);
        c.put32(c.sp() + 0x3c, Word(action));
        c.put32(c.sp() + 0x40, 0);
        c.put32(c.sp() + 0x44, isQuick);
        c.put32(c.sp() + 0x48, 0);
        c.put32(c.sp() + 0x4c, 1);
        c.set({{4, title},
               {5, action == FileAction::remove ? 2u : 0u},
               {6, folder},
               {7, pool + (isQuick ? 0x13d : 0x142)},
               {8, filename},
               {9, isQuick ? c.toc(-0x4e38) : c.r(24)},
               {10, y},
               {11, 0}});
        owned<try_modern_file_screens>(0x100edf20, isQuick ? 0x10334ef4 : resume ? 0x10334fc0 : 0x1033508c);
    }
    void connect() {
        if (flag(invoke<0x1073f450>(0x103350e8, {manager.base, 0, 0}))) {
            invoke<0x1073f4e0>(0x103350f8, {manager.base});
            invoke<0x10337850>(0x103350fc);
        } else
            showError(0);
    }
    // Resolve the signed control index once. The original tests the same
    // action for each button, with no intervening write or callback.
    int choice() {
        const Word screen = keep(3, c.u32(manager.base + Word(c.i16(manager.base + 0x2c58)) * 0x2c0 + 0x24));
        const auto index = std::int16_t(event);
        const Word controls = screen + 0xc0000 + Word(index) * 0x17c;
        const auto id = index == -1 ? 0 : std::int16_t(c.u32(controls - 0x5794));
        c.set(4, id ? controls : manager.base + 0x260000);
        return id ? id : c.i16(manager.fallback());
    }
    Word run() {
        if (present(invoke<0x1073ef70>(0x1033498c, {manager.base, 0}))) {
            history(0, 0, 0x103349a8);
            settings(false, 0x103349b0);
            return handled;
        }
        owned<try_modern_setup_start>(0x103417b0, 0x103349bc);
        const auto result = std::int16_t(c.r(3));
        record(Word(result));
        if (result) return Word(result);
        if (configuration()) return leave;
        if (const Word status = pending()) return status;
        using enum start_screen::Choice;
        const int action = choice();
        // A match leaves EQ set. The final comparison for other events is against -3.
        c.compare(0, action, action >= int(new_game) && action <= int(web_sites) ? action : -3);
        switch (action) {
        case new_game:
            invoke<0x10335330>(0x10334e18);
            break;
        case quick_start:
            browser(FileAction::quick);
            break;
        case resume:
            browser(FileAction::saved);
            break;
        case erase:
            browser(FileAction::remove);
            break;
        case network:
            connect();
            break;
        case options:
            settings(true, 0x103351a0);
            break;
        case hall_of_fame:
            invoke<0x1033fc60>(0x103351f0);
            break;
        case credits:
            invoke<0x105e9a40>(0x10335240);
            break;
        case web_sites:
            invoke<0x1062c300>(0x10335290);
            break;
        case -3:
            return 0;
        default: {
            const Word menu = invoke<0x102a54b0>(0x103352ec, {event});
            c.compare(0, std::int32_t(menu), 0);
            if (menu) return menu;
            const Word fallback = invoke<0x102a83a0>(0x10335300, {event});
            carry(fallback | (0 - fallback), 31);
            return fallback;
        }
        }
        return handled;
    }
};
inline void handleEvent(State& s, Port* port) {
    Handler call(s, 0x10334940, port);
    call.begin();
    call.finish<17>(0x770, call.run());
}
} // namespace cm::aot::setup_start
