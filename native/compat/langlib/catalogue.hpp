#pragma once
#include "compat/langlib/records.hpp"
#include "compat/runtime/source_alert.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "file_controller_adapter.hpp"
#include "stream_buffer_adapter.hpp"
#include "stream_io_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "localization_lookup_adapter.hpp"

namespace cm::aot::langlib {
using Observer = SemanticGuestObserver;
using Signed = std::int32_t;
constexpr Word byte(Word n) { return Word(std::int8_t(n)); }
constexpr Word half(Word n) { return Word(std::int16_t(n)); }

// The fixed record owns three strings. The final ten words describe
// argument positions. A disk row instead reserves inline text fields.
struct Record {
    Word at;
    static constexpr Word size = 52, textSize = 550, patternSize = 30, arguments = 10;
    static constexpr Word columnSize = textSize + arguments * 4;
    Word key() const { return at; }
    Word pattern() const { return at + 4; }
    Word translation() const { return at + 8; }
    Word argument(Word index) const { return at + 12 + index * 4; }
};

struct CatalogueCall : LanguageCall {
    guest::Cpu& c = cpu;
    Observer* observer;
    CatalogueCall(State& s, Word entry, Port* port, Observer* observer)
        : LanguageCall(s, entry, port), observer(observer) {}
    Word global(int offset) const { return c.r(2) + offset; }
    Word local(Word offset) const { return c.sp() + offset; }
    Word language() const { return c.u8(global(-0x35ac)); }
    Word rowCount() const { return c.toc(-0x3594); }
    Word languages() const { return c.toc(-0x3598); }
    Word column() const { return c.toc(-0x35a0); }
    Record row(Word index) const { return {c.toc(-0x3590) + Record::size * index}; }
    void checkpoint(Word pc) {
        if (observer) observer->before_step(c.s, pc);
    }
    void args(std::initializer_list<Word> values) {
        unsigned reg = 3;
        for (auto value : values) c.set(reg++, value);
    }
    template<Word Entry> Word storage(Word back) {
        auto& s = c.s;
        service<Entry, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        return c.r(3);
    }
    void release(Word field, Word back) {
        const Word pointer = c.u32(field);
        c.compare_logical(0, pointer, 0);
        if (pointer) {
            c.set(3, c.u32(field));
            storage<0x10773610>(back);
        }
    }
    void read(Word stream, Word dest, Word width, Word count, Word back) {
        args({dest, width, count, stream});
        auto& s = c.s;
        service<0x10775fe0, try_modern_stream_io, stream_io_entries>(
            back, s.stream_io_original, s.stream_io_entry_original, s.stream_io_original_resume, s.stream_io_observer);
    }
    void close(Word stream, Word back) {
        c.set(3, stream);
        auto& s = c.s;
        service<0x107766f0, try_modern_stream_buffer, stream_buffer_entries>(
            back, s.stream_buffer_original, s.stream_buffer_entry_original,
            s.stream_buffer_original_resume, s.stream_buffer_observer);
    }
    void seek(Word stream, Word distance, Word back, Word origin = 1) {
        args({stream, distance, origin});
        auto& s = c.s;
        service<0x10777f10, try_modern_file_controller, file_controller_entries>(
            back, s.file_controller_original, s.file_controller_entry_original,
            s.file_controller_original_resume, s.file_controller_observer);
    }
};
} // namespace cm::aot::langlib
