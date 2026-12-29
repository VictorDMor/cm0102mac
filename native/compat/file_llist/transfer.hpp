#pragma once
#include "lifetime.hpp"

namespace cm::aot::file_llist {
// A file contains raw payloads followed by a big-endian 32-bit offset.
// Re-read the configured width at each transfer, including after callbacks.
enum class Notice { write, read, allocation };
struct Failure {
    Word site, nameSlot, extensionSlot, explanation, line;
    Notice kind = Notice::write;
};

struct Transfer : NativeCall {
    HistoryFile file;
    Word stream = 0;
    Word source, detail, title, message;
    Transfer(State& s, SemanticDependencyDispatch* port, Word entry)
        : NativeCall(s, entry, port), file{cpu.r(3)} {}

    void diagnostics(bool reading) {
        message = cpu.toc(-0x79e0);
        title = cpu.toc(-0x79dc);
        detail = cpu.toc(-0x7ba8);
        source = cpu.toc(-0x3e2c);
        cpu.set({{28, reading ? message : detail}, {29, title}, {30, reading ? detail : message}, {31, source}});
    }
    // Each report uses its own stack buffers and original source line.
    // The six calls have the same layout in all 33 diagnostics.
    void report(Failure error) {
        const Word name = cpu.sp() + error.nameSlot, ext = cpu.sp() + error.extensionSlot;
        const Word back = error.site;
        cpu.set({{3, source}, {4, 0}, {5, 0}, {6, name}, {7, ext}});
        external(0x10739890, back + 24);
        external(0x10768810, back + 28);
        cpu.set({{3, detail}, {4, source + 0x25}, {5, cpu.r(3)}, {6, name}, {7, ext},
                 {8, error.line}, {9, source + error.explanation}});
        external(0x1077b720, back + 60);
        const bool memory = error.kind == Notice::allocation, read = error.kind == Notice::read;
        cpu.set({{3, title}, {4, source + (memory ? 0x497 : read ? 0x66 : 0x160)}});
        external(0x10727890, back + 72);
        cpu.set({{3, message}, {4, source + (memory ? 0x4af : read ? 0x75 : 0x171)}, {5, detail}});
        external(0x10727890, back + 88);
        cpu.set({{3, title}, {4, message}, {5, 0}});
        external(0x10769b60, back + 104);
    }
    bool open(Word mode, Word back, unsigned saved) {
        cpu.set({{3, file.path(cpu)}, {4, source + mode}});
        external(0x10739de0, back);
        stream = cpu.r(3);
        cpu.set(saved, stream);
        record(stream);
        return stream != 0;
    }
    void close(Word back) {
        cpu.set(3, stream);
        external(0x107766f0, back);
    }
    Word tell(Word back) {
        cpu.set(3, stream);
        external(0x10777cc0, back);
        return cpu.r(3);
    }
    Word seek(Word position, Word origin, Word back) {
        cpu.set({{3, stream}, {4, position}, {5, origin}});
        external(0x10777f10, back);
        return cpu.r(3);
    }
    bool position(Word offset, Word back) {
        const auto status = seek(offset, 0, back);
        cpu.compare(0, std::int32_t(status), 0);
        return status == 0;
    }
    bool item(Word target, Word data, Word size, Word back) {
        cpu.set({{3, data}, {4, size}, {5, 1}, {6, stream}});
        external(target, back);
        cpu.compare_logical(0, cpu.r(3), 1);
        return cpu.r(3) == 1;
    }
    bool read(Word data, Word size, Word back) { return item(0x10775fe0, data, size, back); }
    bool write(Word data, Word size, Word back) { return item(0x10776360, data, size, back); }
};
} // namespace cm::aot::file_llist
