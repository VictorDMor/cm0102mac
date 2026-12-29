#pragma once
#include "file_open_adapter.hpp"
#include "compat/runtime/native_call.hpp"

namespace cm::aot::file_open {
using Word = std::uint32_t;
using guest::Cpu;
using compat::NativeCall;

// Convert a C string to a Pascal string. Copy in forward order and write
// the length last. The source may already start at the destination payload.
inline void toPascal(State& s, SemanticDependencyDispatch*) {
    Cpu c(s);
    const Word output = c.r(3), source = c.r(4);
    Word next = source, dest = output + 1;
    while (const auto byte = c.u8(next++)) c.put8(dest++, byte);
    const Word consumed = next - source;
    c.put8(output, consumed - 1);
    c.set({{4, consumed}, {5, next}, {6, dest}});
    c.set_cr(0, (c.cr(0) & 0xf0) | 2 | (s.r<1>(guest::reg::xer_so) & 1));
    c.finish();
}
struct Metadata {
    static constexpr Word text = 0x54455854; // TEXT
    Word creator, type = text;

    void suffix(Cpu& cpu, Word lastFour) {
        // The compiler compares a wrapped difference with the low half
        // of each tag. Leave its flags at the conversion boundary.
        const auto matches = [&](Word tag) {
            cpu.compare_logical(0, lastFour - (tag & 0xffff0000), tag & 0xffff);
            return lastFour == tag;
        };
        if (matches(0x2e747874) || matches(0x2e6f7574)) { // .txt and .out
            creator = 0x43574945; // CWIE
        } else type = lastFour;
    }
};

struct OpenFile : NativeCall {
    Word path, mode;
    explicit OpenFile(State& s, SemanticDependencyDispatch* port)
        : NativeCall(s, 0x10739de0, port), path(cpu.r(3)), mode(cpu.r(4)) {}

    bool contains(char flag, Word back) {
        cpu.set({{3, mode}, {4, Word(flag)}});
        external(0x1077dd10, back);
        cpu.compare_logical(0, cpu.r(3), 0);
        return cpu.r(3) != 0;
    }
    void carbon(Word target, Word back) {
        external(target, back);
        cpu.set(2, cpu.u32(cpu.sp() + 0x14));
    }
    void prepare(Metadata metadata) {
        cpu.set(3, path);
        external(0x1077dbd0, 0x10739e44);
        const auto length = std::int32_t(cpu.r(3));
        cpu.compare(0, length, 3);
        if (length > 3) metadata.suffix(cpu, cpu.u32(path + Word(length) - 4));
        const auto name = cpu.sp() + 0x80, spec = cpu.sp() + 0x38;
        cpu.set({{3, name}, {4, path}, {30, metadata.creator}, {31, metadata.type}});
        external(0x1074c5d0, 0x10739e88);
        cpu.set({{3, 0}, {4, 0}, {5, name}, {6, spec}});
        carbon(0x1077fee0, 0x10739e9c);
        const auto error = std::int16_t(cpu.r(3));
        constexpr int fileNotFound = -43;
        cpu.compare(0, error, fileNotFound);
        if (error == fileNotFound) {
            cpu.set({{3, spec}, {4, metadata.creator}, {5, metadata.type}, {6, ~0u}});
            carbon(0x10780570, 0x10739ec0);
        }
    }
    void run() {
        constexpr Word bytes = 0x190;
        save<32>();
        spill(31);
        const auto settings = cpu.toc(-0x5bbc);
        spill(30);
        spill(29);
        spill(28);
        cpu.set({{5, settings}, {28, path}, {29, mode}, {31, Metadata::text}});
        push(bytes);
        const auto creator = cpu.u32(settings + 20);
        cpu.set(30, creator);
        if (contains('w', 0x10739e20) || contains('a', 0x10739e34)) prepare({creator});
        // A failed lookup or creation still reaches the stream controller.
        // Only the controller's result is returned to the caller.
        cpu.set({{3, path}, {4, mode}});
        external(0x107768f0, 0x10739ed0);
        restore<28>(bytes);
    }
};

inline void open(State& s, SemanticDependencyDispatch* port) {
    OpenFile(s, port).run();
}
} // namespace cm::aot::file_open
