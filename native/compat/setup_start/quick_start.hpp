#pragma once
#include "launch.hpp"
#include "file_controller_adapter.hpp"
#include "file_open_adapter.hpp"
#include "stream_buffer_adapter.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::setup_start {
// Both configuration readers share line handling and the file removal
// switch. A failed open never enters the close or removal paths.
struct Configuration : Launch {
    using Launch::Launch;
    Word running{}, path{};
    Word at(Word offset) const { return c.sp() + offset; }
    Word open(Word back) {
        c.set({{3, path}, {4, pool + 0x10ab}});
        owned<try_modern_file_open>(0x10739de0, back);
        record(c.r(3));
        return c.r(3);
    }
    bool readLine(Word file, Word line, Word back) {
        c.set({{3, file}, {4, line}});
        owned<try_modern_utils>(0x10746f80, back);
        return flag(c.r(3));
    }
    void trim(Word line, Word back) {
        c.set(3, line);
        owned<try_modern_utils>(0x10745fc0, back);
    }
    bool prefix(Word text, Word offset, Word length, Word back) {
        auto& s = c.s;
        c.set({{3, text}, {4, pool + offset}, {5, length}});
        service<0x107394e0, try_modern_string_core, string_core_entries>(
            back, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        c.compare(0, std::int32_t(c.r(3)), 0);
        return c.r(3) == 0;
    }
    Word resolve(Word folder, Word name, Word back) {
        c.set({{3, folder}, {4, name}});
        owned<try_modern_utils>(0x10746280, back);
        return c.r(3);
    }
    void close(Word file, Word back) {
        auto& s = c.s;
        c.set(3, file);
        service<0x107766f0, try_modern_stream_buffer, stream_buffer_entries>(
            back, s.stream_buffer_original, s.stream_buffer_entry_original, s.stream_buffer_original_resume,
            s.stream_buffer_observer);
    }
    void remove(Word file, Word back) {
        auto& s = c.s;
        c.set(3, file);
        service<0x10776690, try_modern_file_controller, file_controller_entries>(
            back, s.file_controller_original, s.file_controller_entry_original, s.file_controller_original_resume,
            s.file_controller_observer);
    }
};

struct QuickStarts : Configuration {
    using Configuration::Configuration;
    Word diagnostic{};
    Word line() const { return at(0x700); }
    Word search() const { return at(0x3f0); }
    Word source() const { return at(0x1f0); }
    Word baseName() const { return at(0xb0); }

    bool prepare(Word pattern) {
        const auto drive = at(0xd0), folder = at(0x2f0), output = at(0xf0);
        invoke<0x10739890>(0x10341df8, {pattern, drive, folder, 0, 0});
        invoke<0x10739b40>(0x10341e10, {source(), drive, folder, search(), 0});
        invoke<0x10739890>(0x10341e28, {search(), 0, 0, baseName(), 0});
        invoke<0x10739b40>(0x10341e40, {output, 0, 0, baseName(), pool + 0x13d});
        const auto destination = resolve(pool + 2, output, 0x10341e4c);
        invoke<0x1077dbf0>(0x10341e58, {output, destination});
        if (flag(invoke<0x10739d60>(0x10341e60, {output}))) return true;
        if (flag(invoke<0x10341f50>(0x10341e74, {source(), baseName()}))) return true;
        const auto buffer = message;
        message = diagnostic;
        formatted(0x10341e8c, 0x10b9, source());
        message = buffer;
        alert({0x1738, 0x50, 0x38, 0x10341ea4}, running);
        return false;
    }
    bool scan(Word file) {
        keep(24, 1);
        while (readLine(file, line(), 0x10341f10)) {
            trim(line(), 0x10341da8);
            if (!prefix(line(), 0x10ad, 11, 0x10341db8)) continue;
            const auto pattern = keep(26, line() + 11);
            auto result = invoke<0x10739690>(0x10341dd4, {pattern, search(), 0});
            for (;;) {
                c.compare(0, std::int8_t(result), 0);
                if (std::int8_t(result)) break;
                if (!prepare(pattern)) {
                    keep(24, 0);
                    break;
                }
                result = invoke<0x107397d0>(0x10341ef0, {search()});
            }
            // A failure abandons only this search. Later lines still run.
            invoke<0x107156a0>(0x10341f04, {search()});
        }
        close(file, 0x10341f20);
        if (flag(c.u8(load(3, -0x62c8)))) remove(path, 0x10341f38);
        return c.r(24) != 0;
    }
    bool process() {
        if (!path) {
            alert({0x1706, 0x90, 0x48, 0x10341cf0}, running);
            return false;
        }
        const auto file = keep(25, open(0x10341d38));
        if (file) return scan(file);
        alert({0x170e, 0x70, 0x40, 0x10341d58}, running);
        return false;
    }
    void run() {
        save<24>();
        path = keep(31, c.r(3));
        record(path);
        diagnostic = load(27, -0x7bb8);
        running = load(28, -0x7bac);
        message = load(29, -0x7ba8);
        pool = load(30, -0x4e18);
        push(0xb10);
        finish<24>(0xb10, process());
    }
};
inline void prepareQuickStarts(State& s, Port* port) { QuickStarts(s, 0x10341cb0, port).run(); }
} // namespace cm::aot::setup_start
