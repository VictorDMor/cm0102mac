#pragma once
#include "compat/runtime/source_alert.hpp"
#include "press_news_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "game_config_adapter.hpp"
#include "file_screens_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "main_program_adapter.hpp"
#include "screen_manager_adapter.hpp"
#include "string_core_adapter.hpp"
#include "setup_start_adapter.hpp"

namespace cm::aot::setup_start {
using Word = std::uint32_t;
using Port = SemanticDependencyDispatch;
enum class BrowserOrigin { startup, host };
enum class FileAction : Word { quick = 4, saved = 5, remove = 6 };
constexpr Word handled = Word(-4), leave = Word(-5);

// The screen manager owns a pending command and the file dialog's result.
struct Manager {
    Word base{};
    Word action() const { return base + 0x2581a0; }
    Word path() const { return base + 0x2581a4; }
    Word fallback() const { return base + 0x25819e; }
};

struct Launch : compat::NativeCall {
    using NativeCall::NativeCall;
    guest::Cpu& c = cpu;
    Manager manager;
    Word preferences{}, quick{}, pool{}, message{};
    Word keep(unsigned reg, Word value) {
        c.set(reg, value);
        return value;
    }
    Word load(unsigned reg, int slot) { return keep(reg, c.toc(slot)); }
    bool flag(Word value) {
        const auto b = std::int8_t(value);
        record(Word(b));
        return b != 0;
    }
    bool present(Word value) {
        c.compare_logical(0, value, 0);
        return value != 0;
    }
    template <Word target> Word invoke(Word back, std::initializer_list<Word> args = {}) {
        unsigned i = 3;
        for (auto arg : args)
            c.set(i++, arg);
        auto& s = c.s;
        if constexpr (target == 0x1077dda0 || target == 0x1077dbf0 || target == 0x1077dbd0 ||
                      target == 0x1077dc90 || target == 0x1077dc60)
            service<target, try_modern_string_core, string_core_entries>(
                back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        else if constexpr (target == 0x1073ef70 || target == 0x1073e4b0 || target == 0x1073f1e0 ||
                           target == 0x1073f450 || target == 0x1073f4e0 || target == 0x1073eb00 ||
                           target == 0x10744250 || target == 0x107442f0 || target == 0x1073ea20 ||
                           target == 0x10743510 || target == 0x107444e0 || target == 0x107445a0 ||
                           target == 0x1073f900 || target == 0x10744430 || target == 0x1073c700 ||
                           target == 0x10744390 || target == 0x1073fdf0 || target == 0x1073ff10 ||
                           target == 0x1073ff80 || target == 0x1073ffe0 || target == 0x10743120 ||
                           target == 0x1073da60 || target == 0x1073c5a0)
            owned<try_modern_screen_manager>(target, back);
        else if constexpr (Index::find(target) != Index::missing)
            owned<try_modern_setup_start>(target, back);
        else if constexpr (target == 0x10739890)
            owned<try_modern_assertion>(target, back);
        else if constexpr (target == 0x1013feb0 || target == 0x1013f680 || target == 0x1013fb60)
            owned<try_modern_game_config>(target, back);
        else if constexpr (target == 0x10727890)
            owned<try_modern_localization_format>(target, back);
        else if constexpr (target == 0x100edaf0)
            owned<try_modern_press_news>(target, back);
        else if constexpr (target == 0x1076f7d0)
            owned<try_modern_main_program>(target, back);
        else
            external(target, back);
        return c.r(3);
    }
    void alert(compat::AlertSite site, Word running) {
        compat::source_alert(*this, pool, message, site, {13, 23, 36});
        c.put8(running, 0);
    }
    void formatted(Word back, Word format, Word first, Word second = 0) {
        c.set({{3, message}, {4, pool + format}, {5, first}});
        if (second) c.set(6, second);
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }
    void freePath(Word file, Word back) {
        auto& s = c.s;
        c.set(3, file);
        service<0x10773610, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    void choose(Word file, FileAction action, Word splitBack) {
        if (action == FileAction::quick) {
            c.put8(quick, 1);
        } else {
            invoke<0x10739890>(splitBack, {file, 0, 0, c.u32(preferences) + 0x10c, 0});
            c.put8(c.toc(-0x62ac), 1);
        }
    }
    // The startup and host dialogs use different titles and frames,
    // but share the file browser's colours, filters and option words.
    void showBrowser(FileAction action, Word folder, Word filename, Word position, Word titleBuffer,
                     Word subtitle, BrowserOrigin origin) {
        const bool host = origin == BrowserOrigin::host;
        const unsigned saved = host ? 21 : 19;
        const bool isQuick = action == FileAction::quick;
        const Word x = keep(saved, Word(std::int16_t(invoke<0x10355d30>(position, {0}))));
        const Word y = keep(saved - 1, Word(std::int16_t(invoke<0x10355d30>(position + 12, {1}))));
        const Word title = keep(saved - 2, invoke<0x10727890>(position + 28, {titleBuffer, pool + 0x131}));
        invoke<0x10727890>(position + 44, {titleBuffer + 0xc8, pool + subtitle});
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
               {9, isQuick ? c.toc(-0x4e38) : host ? c.toc(-0x63c4) : c.r(24)},
               {10, y},
               {11, 0}});
        owned<try_modern_file_screens>(0x100edf20, position + 0x70);
    }
    void reconfigure(FileAction action, Word back) {
        invoke<0x1013feb0>(back, {c.u32(preferences)});
        c.compare(0, std::int32_t(action), 4);
        if (action == FileAction::quick) c.put8(c.toc(-0x63c0), 0);
    }
    void history(Word index, Word value, Word back) { invoke<0x1073f1e0>(back, {manager.base, index, value, 0}); }
    void managerList(Word builder, Word handler, Word back) {
        if (flag(invoke<0x1073e4b0>(back, {manager.base, builder, handler, 0, 0, 0})))
            for (Word i = 0; i < 5; ++i)
                history(i, 0, back + 0x1c + i * 20);
    }
};

struct Command : Launch {
    using Launch::Launch;
    Word path() const { return c.sp() + 0x68; }
    Word extension() const { return c.sp() + 0x40; }
    void begin() {
        save<19>();
        pool = load(31, -0x4e18);
        load(20, -0x4ee0);
        load(21, -0x4edc);
        load(22, -0x4ed8);
        load(23, -0x4ed4);
        preferences = load(24, -0x7ac8);
        load(25, -0x4e24);
        load(26, -0x4e20);
        load(27, -0x745c);
        manager.base = load(28, -0x7bb0);
        quick = load(29, -0x743c);
        message = load(30, -0x7ba8);
        c.set({{3, c.toc(-0x7410)}, {4, pool + 0x10a5}});
        push(0xc0);
    }
    // Mark the option consumed before checking the file type. The original
    // accepts a quoted argument or copies through the first literal space.
    void argument(Word cursor) {
        c.put8(cursor, '+');
        Word ch = c.u8(cursor);
        while (ch && ch != ' ')
            ch = c.u8(++cursor);
        // The second scan starts at the first space or the terminator.
        do {
            ch = c.u8(cursor);
            if (ch != ' ') break;
            ++cursor;
        } while (true);
        const bool quoted = ch == '"';
        if (quoted) ++cursor;
        const Word delimiter = quoted ? '"' : ' ';
        Word out = path();
        for (;;) {
            ch = c.u8(cursor++);
            c.put8(out++, ch);
            if (!ch) break;
            if (ch == delimiter) {
                c.put8(out - 1, 0);
                break;
            }
        }
    }
    void errorHistory(bool first) {
        const bool isQuick = flag(c.u8(quick));
        const Word site = first ? (isQuick ? 0x103419dc : 0x10341a18) : (isQuick ? 0x10341a74 : 0x10341ab0);
        const Word screen = first ? 23 : 21;
        if (flag(invoke<0x1073e4b0>(site, {manager.base, c.r(screen), c.r(screen - 1), c.u8(c.r(27)), 0, 0})))
            history(0, !isQuick, site + 0x1c);
    }
    void resetHistory(Word back) {
        managerList(c.r(26), c.r(25), back);
    }
    Word run() {
        const Word option = invoke<0x1077dda0>(0x103417fc);
        if (!present(option)) return 0;
        argument(option);
        invoke<0x10739890>(0x103418f4, {path(), 0, 0, 0, extension()});
        FileAction action;
        if (present(invoke<0x1077dda0>(0x10341900, {extension(), pool + 0x142})))
            action = FileAction::saved;
        else if (present(invoke<0x1077dda0>(0x1034191c, {extension(), pool + 0x13d})))
            action = FileAction::quick;
        else
            return 0;
        keep(19, Word(action));
        c.put32(manager.action(), 0);
        invoke<0x1013feb0>(0x10341948, {c.u32(preferences)});
        c.compare(0, std::int32_t(action), 4);
        c.set(4, 0);
        c.put32(manager.path(), 0);
        choose(path(), action, 0x10341988);
        if (!flag(invoke<0x10346bc0>(0x1034199c, {path()}))) {
            if (flag(c.u8(c.toc(-0x63cc)))) {
                errorHistory(true);
                return handled;
            }
            if (flag(c.u8(c.toc(-0x63d0)))) {
                errorHistory(false);
                return handled;
            }
            compat::source_alert(*this, pool, message, {0x16cd, 0x48, 0x38, 0x10341aec}, {13, 23, 36});
            c.set(4, c.toc(-0x7bac));
            c.put8(c.r(4), 0);
            invoke<0x1076f7d0>(0x10341b30, {Word(-1)});
        }
        reconfigure(action, 0x10341b38);
        const auto ready = invoke<0x103556e0>(0x10341b58, {0});
        c.compare(0, std::int32_t(ready), 0);
        if (!ready) {
            resetHistory(0x10341b7c);
            invoke<0x10339920>(0x10341bec);
            return handled;
        }
        if (!flag(invoke<0x10354eb0>(0x10341bf8))) return leave;
        resetHistory(0x10341c1c);
        return handled;
    }
};
inline void loadCommand(State& s, Port* port) {
    Command call(s, 0x103417b0, port);
    call.begin();
    call.finish<19>(0xc0, call.run());
}
} // namespace cm::aot::setup_start
