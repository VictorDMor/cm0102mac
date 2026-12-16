#pragma once
#include "compat/runtime/native_call.hpp"
#include "stream_io_adapter.hpp"
#include "file_controller_adapter.hpp"
#include "stream_buffer_adapter.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "string_core_adapter.hpp"
#include "zipdir_adapter.hpp"
#include "engine/archive/directory.hpp"

namespace cm::aot::zipdir {
using Word = std::uint32_t;
namespace rules = cm::engine::archive;

class Call final : public compat::NativeCall {
public:
    using NativeCall::NativeCall;

    // Stack auditing attributes each byte to the start of its original
    // instruction block. Keep split prologues and the two kinds of
    // decompressed output distinct without charging guest instructions.
    void writer(Word site) {
        if (cpu.s.memory.date_observer) [[unlikely]] cpu.s.pc = site;
    }

    void archive(Word target, Word back) { owned<try_modern_zipdir>(target, back); }

    template <Word Entry> void storage(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }

    void close(Word back) {
        auto& s = cpu.s;
        service<0x107766f0, try_modern_stream_buffer, stream_buffer_entries>(
            back, s.stream_buffer_original, s.stream_buffer_entry_original, s.stream_buffer_original_resume,
            s.stream_buffer_observer);
    }

    template <Word Entry> void string(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_string_core, string_core_entries>(back, s.string_original, s.string_entry_original,
                                                                    s.string_original_resume, s.string_observer);
    }

    template <Word Entry> void position(Word back) {
        auto& s = cpu.s;
        service<Entry, try_modern_file_controller, file_controller_entries>(
            back, s.file_controller_original, s.file_controller_entry_original, s.file_controller_original_resume,
            s.file_controller_observer);
    }

    template <bool Loading> void transfer(Word back) {
        auto& s = cpu.s;
        constexpr Word target = Loading ? 0x10775fe0 : 0x10776360;
        service<target, try_modern_stream_io, stream_io_entries>(back, s.stream_io_original, s.stream_io_entry_original,
                                                                 s.stream_io_original_resume, s.stream_io_observer);
    }

    // Single-register saves have no transfer cursor, unlike stmw/lmw.
    void spill(unsigned reg) { cpu.put32(cpu.sp() - 4 * (32 - reg), cpu.r(reg)); }
    template <unsigned First> void restore(Word bytes) {
        cpu.set(0, cpu.u32(cpu.sp() + bytes + 8));
        cpu.set(1, cpu.sp() + bytes);
        cpu.set_lr(cpu.r(0));
        for (unsigned n = 32; n-- > First;) cpu.set(n, cpu.u32(cpu.sp() - 4 * (32 - n)));
        cpu.finish();
    }
};
} // namespace cm::aot::zipdir
