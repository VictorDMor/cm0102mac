#pragma once
#include "transfer.hpp"
#include "compat/record_list/layout.hpp"

namespace cm::aot::file_llist {
struct Reader : Transfer {
    Word first, last, buffer;
    Reader(State& s, SemanticDependencyDispatch* port)
        : Transfer(s, port, 0x10749fd0), first(cpu.r(4)), last(cpu.r(5)) {}

    // Import playback can restore a different list address during an open.
    // The caller fetches the live slot again for append, cleanup and return.
    Word destination() const { return cpu.r(22); }
    void release(Word back) {
        cpu.set(3, buffer);
        external(0x10775170, back);
    }
    Word discard(Word back) {
        cpu.set({{3, destination()}, {4, 1}});
        external(0x10738c20, back);
        release(back + 8);
        return 0;
    }
    void append(Word back) {
        const auto size = std::int16_t(file.width(cpu));
        cpu.set({{3, destination()}, {4, buffer}, {5, Word(size)}});
        external(0x10738d10, back);
    }
    void follow(Word link, Word back) {
        // A short link read leaves all or part of the previous word in place.
        cpu.set({{3, link}, {4, 4}, {5, 1}, {6, stream}});
        external(0x10775fe0, back);
    }
    Word load() {
        cpu.compare(0, std::int32_t(last), -1);
        if (last == absent) return 0;
        cpu.set(3, file.width(cpu));
        external(0x10775130, 0x1074a014);
        buffer = cpu.r(3);
        cpu.set(26, buffer);
        record(buffer);
        if (!buffer) {
            report({0x1074a01c, 0xbc, 0x54, 0x463, 0x21f, Notice::allocation});
            return 0;
        }
        cpu.set(3, record_list::List::bytes);
        external(0x10773520, 0x1074a094);
        const auto list = cpu.r(3);
        cpu.set(22, list);
        record(list);
        if (list) external(0x10738c00, 0x1074a0a0);
        if (!open(0x5bf, 0x1074a0ac, 27)) {
            report({0x1074a0b4, 0x9c, 0x4c, 0x5c2, 0x22a, Notice::read});
            return discard(0x1074a128);
        }
        seek(first, 0, 0x1074a144);
        if (!read(buffer, file.width(cpu), 0x1074a158)) {
            report({0x1074a160, 0x7c, 0x44, 0x5f0, 0x236, Notice::read});
            close(0x1074a1d0);
            return discard(0x1074a1dc);
        }
        append(0x1074a200);
        const auto link = cpu.sp() + 0x38;
        follow(link, 0x1074a214);
        for (;;) {
            const Word next = cpu.u32(link);
            cpu.compare(0, std::int32_t(next), -1);
            if (next == absent) break;
            cpu.compare(0, std::int32_t(first), std::int32_t(last));
            if (first == last) break;
            seek(cpu.u32(link), 0, 0x1074a234);
            if (!read(buffer, file.width(cpu), 0x1074a248)) {
                report({0x1074a250, 0x5c, 0x3c, 0x5f0, 0x250, Notice::read});
                close(0x1074a2c0);
                return discard(0x1074a2cc);
            }
            append(0x1074a2f4);
            const Word current = cpu.u32(link);
            cpu.compare(0, std::int32_t(current), std::int32_t(last));
            if (current == last) break;
            follow(link, 0x1074a314);
        }
        close(0x1074a328);
        release(0x1074a330);
        return destination();
    }
    void run() {
        save<22>();
        diagnostics(true);
        cpu.set({{23, file.address}, {24, first}, {25, last}});
        push(0x110);
        finish<22>(0x110, load());
    }
};

inline void readList(State& s, SemanticDependencyDispatch* port) {
    Reader(s, port).run();
}
} // namespace cm::aot::file_llist
