#pragma once
#include "event_call.hpp"
#include "event_layout.hpp"
#include "engine/match/archive.hpp"
#include "file_controller_adapter.hpp"
#include "formatted_output_adapter.hpp"
#include "stream_buffer_adapter.hpp"
#include "stream_io_adapter.hpp"

namespace cm::aot::match_event::native {
namespace detail {
namespace archive = engine::match::archive;

class ArchiveIO : protected EventLayout {
protected:
    using Word = std::uint32_t;
    using File = archive::File;
    using Mode = archive::Mode;
    EventCall& call;
    guest::Cpu& c;
    explicit ArchiveIO(EventCall& call) : call(call), c(call.cpu) {}

    Word open_file(Word pool, Word name, Word mode, Word back) {
        c.set(4, name);
        c.set(3, pool + 0xac);
        call.external(0x10746280, back);
        c.set(4, pool + mode);
        call.external(0x10739de0, back + 8);
        call.record(c.r(3));
        return c.r(3);
    }
    void seek(Word handle, Word offset, Word origin, Word back) {
        c.set({{3, handle}, {4, offset}, {5, origin}});
        auto& s = c.s;
        call.service<0x10777f10, try_modern_file_controller, file_controller_entries>(
            back, s.file_controller_original, s.file_controller_entry_original, s.file_controller_original_resume,
            s.file_controller_observer);
    }
    void read(Word back) {
        // The original page also calls this stream owner in place.
        call.external(0x10775fe0, back);
    }
    void read_word(Word handle, Word field, Word back) {
        c.set({{6, handle}, {3, c.sp() + field}, {4, 4}, {5, 1}});
        read(back);
    }
    void close_file(Word back) {
        auto& s = c.s;
        call.service<0x107766f0, try_modern_stream_buffer, stream_buffer_entries>(
            back, s.stream_buffer_original, s.stream_buffer_entry_original, s.stream_buffer_original_resume,
            s.stream_buffer_observer);
    }

    struct ErrorSite {
        Word first_buffer, second_buffer, line, back;
    };
    void error(ErrorSite site, Word pool, Word message, Word flag, Word handle) {
        const auto buffers = [&] {
            c.set(6, c.sp() + site.first_buffer);
            c.set(7, c.sp() + site.second_buffer);
        };
        c.set(3, pool + 0x18);
        buffers();
        c.set(4, 0);
        c.set(5, 0);
        call.external(0x10739890, site.back);
        call.external(0x10768810, site.back + 4);
        c.set(5, c.r(3));
        c.set(3, message);
        c.set(4, pool + 0x29);
        buffers();
        c.set(8, site.line);
        auto& s = c.s;
        call.service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            site.back + 0x20, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
        c.set({{4, message}, {3, pool + 0x36}, {5, 0}});
        call.external(0x10769b60, site.back + 0x30);
        c.set(0, 0);
        c.set(3, handle);
        c.put8(flag, 0);
    }
};

// The stack holds a serial for each file and the current header. A short
// header read leaves the corresponding bytes intact, including bytes
// retained from the previous file. Keep every header access in guest memory.
class ArchiveWriter : private ArchiveIO {
    static constexpr Word version = 0x48, total = 0x44, current = 0x40;
    static constexpr Word serial_offset(File file) { return file == File::first ? 0x3c : 0x38; }

    void write(Word back) {
        auto& s = c.s;
        call.service<0x10776360, try_modern_stream_io, stream_io_entries>(
            back, s.stream_io_original, s.stream_io_entry_original, s.stream_io_original_resume, s.stream_io_observer);
    }
    void word_args(Word offset) {
        c.set({{6, c.r(28)}, {3, c.sp() + offset}, {4, 4}, {5, 1}});
    }
public:
    explicit ArchiveWriter(EventCall& call) : ArchiveIO(call) {}
    void select_files() {
        c.set(0, std::uint32_t(std::int8_t(c.r(24))));
        call.record(c.r(0));
        c.set(27, c.r(31) + (c.r(0) ? 0x5e : 0x82));
        c.set(26, c.r(31) + (c.r(0) ? 0x70 : 0x97));
        c.set(25, archive::capacity);
    }
    bool open(File file, Mode mode) {
        const bool create = mode == Mode::create;
        const bool first = file == File::first;
        if (!create && !first) c.compare_logical(0, c.r(28), 0);
        const auto back = create ? 0x102049b0u : first ? 0x10204788u : 0x10204880u;
        c.set(28, open_file(c.r(31), c.r(first ? 27 : 26), create ? 0xb9 : 0xb5, back));
        return c.r(28) != 0;
    }
    Word header(File file) {
        const auto back = file == File::first ? 0x102047a4u : 0x1020489cu;
        seek(c.r(28), 0, 0, back);
        read_word(c.r(28), version, back + 0x14);
        read_word(c.r(28), serial_offset(file), back + 0x28);
        read_word(c.r(28), total, back + 0x3c);
        c.set(0, c.u32(c.sp() + version));
        c.set(3, c.u32(c.sp() + serial_offset(file)));
        c.compare(0, std::int32_t(c.r(0)), archive::format);
        c.put32(c.sp() + current, c.r(3));
        return c.r(0);
    }
    std::int32_t matches() {
        c.set(0, c.u32(c.sp() + total));
        c.compare(0, std::int32_t(c.r(0)), archive::capacity);
        return std::int32_t(c.r(0));
    }
    void invalid(File file) {
        const auto site = file == File::first ? ErrorSite{0xa4, 0x5c, 0xb57, 0x1020480c}
                                              : ErrorSite{0x84, 0x54, 0xb76, 0x10204904};
        error(site, c.r(31), c.r(30), c.r(29), c.r(28));
    }
    void close_invalid(File file) {
        close_file(file == File::first ? 0x1020484c : 0x10204944);
    }
    void selected() { c.compare_logical(0, c.r(28), 0); }
    void cannot_create() {
        error({0x64, 0x4c, 0xb9f, 0x102049d8}, c.r(31), c.r(30), c.r(29), 0);
    }
    void close(File file) {
        const bool first = file == File::first;
        const auto back = first ? 0x10204868u : 0x10204960u;
        c.set(3, c.r(28));
        close_file(back);
        c.set(28, 0);
    }
    std::int32_t serial(File file) {
        const bool first = file == File::first;
        if (first) c.compare_logical(0, c.r(28), 0);
        const auto value = std::int32_t(c.u32(c.sp() + serial_offset(file)));
        c.set(first ? 3 : 0, std::uint32_t(value));
        c.compare(0, value, -1);
        if (!first && value != -1) c.compare(0, std::int32_t(c.r(3)), value);
        return value;
    }
    void initialize() {
        c.set(3, c.toc(-0x7b4c));
        c.set(4, archive::format);
        c.set(0, 0);
        c.put32(c.sp() + version, archive::format);
        c.set(7, c.u32(c.r(3)));
        c.set(6, c.r(28));
        c.put32(c.sp() + total, 0);
        word_args(version);
        c.set(8, c.u32(c.r(7) + 0x18));
        const auto next = c.r(8) + 1;
        c.set(0, next);
        c.put32(c.sp() + current, next);
        c.put32(c.r(7) + 0x18, next);
        write(0x10204a54);
        word_args(current);
        write(0x10204a68);
        word_args(total);
        write(0x10204a7c);
    }
    void publish_location() {
        seek(c.r(28), 0, 2, 0x10204a8c);
        c.set(3, c.r(28));
        auto& s = c.s;
        call.service<0x10777cc0, try_modern_file_controller, file_controller_entries>(
            0x10204a94, s.file_controller_original, s.file_controller_entry_original, s.file_controller_original_resume,
            s.file_controller_observer);
        c.put32(c.r(23), c.r(3));
        c.set({{6, c.r(28)}, {3, c.r(22) + archive(0)}, {4, archive::packet_bytes}});
        c.set(0, std::uint32_t(c.i16(c.r(22) + 6)));
        c.put32(c.r(23) + 4, c.r(0));
        c.set(0, c.u32(c.sp() + current));
        c.put32(c.r(23) + 8, c.r(0));
        c.put8(c.r(23) + 12, c.r(24));
    }
    Word write_packets() {
        c.set(5, std::uint32_t(c.i16(c.r(22) + 6)));
        write(0x10204ac0);
        return c.r(3);
    }
    void update_count(bool written) {
        const auto next = c.u32(c.sp() + total) + 1;
        c.set({{3, c.r(28)}, {0, next}, {4, 8}, {5, written}});
        c.put32(c.sp() + total, next);
        c.set(22, written);
        seek(c.r(28), 8, 0, 0x10204aec);
        word_args(total);
        write(0x10204b00);
    }
    void finish() {
        c.set(3, c.r(28));
        close_file(0x10204b08);
    }
};

class ArchiveReader : private ArchiveIO {
public:
    explicit ArchiveReader(EventCall& call) : ArchiveIO(call) {}
    void select_files() {
        const auto category = c.u8(c.r(30) + 12);
        c.set(0, std::uint32_t(std::int8_t(category)));
        call.record(c.r(0));
        c.set(4, c.r(28) + (category ? 0x5e : 0x82));
        c.set(25, c.r(28) + (category ? 0x70 : 0x97));
    }
    bool open(File file, Mode) {
        const bool first = file == File::first;
        if (!first) c.compare_logical(0, c.r(26), 0);
        const auto name = c.r(first ? 4 : 25);
        c.set(26, open_file(c.r(28), name, 0xbc, first ? 0x10204b80 : 0x10204c4c));
        if (!first && !c.r(26)) c.compare_logical(0, 0, 0);
        return c.r(26) != 0;
    }
    Word header(File file) {
        const auto back = file == File::first ? 0x10204ba4u : 0x10204c70u;
        read_word(c.r(26), 0x3c, back);
        read_word(c.r(26), 0x38, back + 0x14);
        c.set(0, c.u32(c.sp() + 0x3c));
        c.compare(0, std::int32_t(c.r(0)), archive::format);
        return c.r(0);
    }
    void invalid(File file) {
        const auto site = file == File::first ? ErrorSite{0x70, 0x48, 0xbf1, 0x10204bdc}
                                              : ErrorSite{0x50, 0x40, 0xc0c, 0x10204ca8};
        error(site, c.r(28), c.r(27), c.r(31), 0);
    }
    bool same_serial() {
        c.set(3, c.u32(c.sp() + 0x38));
        c.set(0, c.u32(c.r(30) + 8));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        return c.r(3) == c.r(0);
    }
    void close(File file) {
        c.set(3, c.r(26));
        close_file(file == File::first ? 0x10204c34 : 0x10204d00);
        c.set(26, 0);
        if (file == File::second) c.compare_logical(0, 0, 0);
    }
    Word read_packets() {
        c.compare_logical(0, c.r(26), 0);
        seek(c.r(26), c.u32(c.r(30)), 0, 0x10204d24);
        c.set(5, c.u32(c.r(30) + 4));
        c.set({{6, c.r(26)}, {3, c.r(29) + archive(0)}, {4, archive::packet_bytes}});
        read(0x10204d38);
        return c.r(3);
    }
    void restore_count(bool read_any) {
        c.set(0, c.u32(c.r(30) + 4));
        c.set(3, c.r(26));
        c.set(4, read_any);
        c.put16(c.r(29) + 6, c.r(0));
        c.set(26, read_any);
    }
    void finish() { close_file(0x10204d58); }
};
} // namespace detail

inline void write_history(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x10204710, dependencies);
    auto& c = call.cpu;
    call.save<22>();
    c.set(23, c.r(4));
    call.record(c.r(23));
    c.set(4, 0);
    c.set(29, c.toc(-0x7bac));
    c.set(22, c.r(3));
    c.set(30, c.toc(-0x7ba8));
    c.set(24, c.r(5));
    c.set(31, c.toc(-0x52a0));
    call.save_link();
    c.set(0, UINT32_MAX);
    call.allocate_frame(0xf0);
    c.put32(c.sp() + 0x3c, UINT32_MAX);
    c.put32(c.sp() + 0x48, 0);
    c.put32(c.sp() + 0x38, UINT32_MAX);
    if (!c.r(23)) return call.finish<22>(0xf0, 0);
    detail::ArchiveWriter files(call);
    files.select_files();
    call.finish<22>(0xf0, engine::match::archive::append(files));
}

inline void read_history(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x10204b20, dependencies);
    auto& c = call.cpu;
    call.save<25>();
    c.set(30, c.r(4));
    call.record(c.r(30));
    c.set(31, c.toc(-0x7bac));
    c.set(27, c.toc(-0x7ba8));
    c.set(29, c.r(3));
    c.set(28, c.toc(-0x52a0));
    call.save_link();
    c.set(0, 0);
    call.allocate_frame(0xb0);
    c.put32(c.sp() + 0x3c, 0);
    if (!c.r(30)) return call.finish<25>(0xb0, 0);
    detail::ArchiveReader files(call);
    files.select_files();
    call.finish<25>(0xb0, engine::match::archive::load(files));
}
} // namespace cm::aot::match_event::native
