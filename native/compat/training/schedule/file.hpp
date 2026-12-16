#pragma once
#include "record.hpp"
#include "stream_buffer_adapter.hpp"
#include "stream_io_adapter.hpp"

namespace cm::aot::training::schedule {
inline constexpr Word binary_read = 0x1ae, binary_write = 0x1b1;
inline constexpr std::array<Word, 6> offsets{Record::header, Record::levels,    Record::name,
                                             Record::type,   Record::positions, Record::detail};

inline void close_stream(Call& call, Word stream, Word back) {
    auto& s = call.cpu.s;
    call.cpu.set(3, stream);
    call.service<0x107766f0, try_modern_stream_buffer, stream_buffer_entries>(
        back, s.stream_buffer_original, s.stream_buffer_entry_original, s.stream_buffer_original_resume,
        s.stream_buffer_observer);
}

template <bool Loading>
inline bool transfer_part(Call& call, Word stream, Word address, rules::archive::Block block, Word back) {
    auto& c = call.cpu;
    auto& s = c.s;
    c.set({{3, address}, {4, block.stride}, {5, block.count}, {6, stream}});
    call.service<Loading ? 0x10775fe0 : 0x10776360, try_modern_stream_io, stream_io_entries>(
        back, s.stream_io_original, s.stream_io_entry_original, s.stream_io_original_resume, s.stream_io_observer);
    c.compare_logical(0, c.r(3), block.count);
    return c.r(3) == block.count;
}

inline bool signature(guest::Cpu& c, Word header) {
    const auto value = c.u32(header);
    const Word low = file::signature & 0xffffu;
    c.set({{3, value}, {0, value - (file::signature - low)}});
    c.compare_logical(0, c.r(0), low);
    return value == file::signature;
}

template <bool Loading> class ScheduleFile {
    Call& call;
    guest::Cpu& c;
    Record plan;
    Word path, stream = 0;
    [[nodiscard]] Word scratch() const { return c.sp() + 0x38; }
    [[nodiscard]] static constexpr Word continuation(file::Field field) {
        constexpr std::array<Word, 6> reads{0x103d6510, 0x103d658c, 0x103d65b8, 0x103d65e4, 0x103d6610, 0x103d663c};
        constexpr std::array<Word, 6> writes{0x103d6700, 0x103d672c, 0x103d6758, 0x103d6784, 0x103d67b0, 0x103d67dc};
        return (Loading ? reads : writes)[unsigned(field)];
    }

public:
    explicit ScheduleFile(Call& call) : call(call), c(call.cpu), plan{c.r(3)}, path(c.r(4)) {}
    bool open() {
        if (!path) return false;
        const auto pool = c.toc(literals);
        c.set({{3, path}, {4, pool + (Loading ? binary_read : binary_write)}});
        call.external(0x10739de0, Loading ? 0x103d64ec : 0x103d66dc);
        stream = c.r(3);
        c.set(31, stream);
        call.record(stream);
        return stream != 0;
    }
    bool transfer(file::Part part) {
        const bool stage = Loading && part.field == file::Field::header;
        const auto address = stage ? scratch() : plan.address + offsets[unsigned(part.field)];
        return transfer_part<Loading>(call, stream, address, part.block, continuation(part.field));
    }
    bool check_signature() { return signature(c, scratch()); }
    bool check_version() {
        c.set(0, c.u8(scratch() + 4));
        c.compare(0, c.r(0), file::version);
        return c.r(0) == file::version;
    }
    void publish_header() {
        c.set({{3, scratch()}, {4, plan.address + Record::header}, {5, file::header.block.bytes()}});
        // BlockMoveData is an import descriptor. Its tail transfers to
        // the platform bridge, saving the original TOC in this frame.
        call.external(0x1077fc28, 0x103d6574);
        c.set(2, c.u32(c.sp() + 0x14));
    }
    bool fail(file::Field field) {
        close_stream(call, stream, continuation(field) + 0x10);
        return false;
    }
    bool bad_signature() {
        close_stream(call, stream, 0x103d6540);
        return false;
    }
    bool bad_version() {
        close_stream(call, stream, 0x103d655c);
        return false;
    }
    void close() { close_stream(call, stream, Loading ? 0x103d665c : 0x103d67fc); }
    void mark_saved() {
        c.set({{3, path}, {4, 0}, {5, 0}, {6, plan.address + Record::filename}, {7, 0}});
        call.owned<try_modern_assertion>(0x10739890, Loading ? 0x103d6674 : 0x103d6814);
        c.set({{0, 1}, {3, 1}});
        c.put8(plan.address + Record::saved, 1);
        c.put8(plan.address + Record::named, 1);
    }
};

template <bool Loading> inline void transfer(State& s, SemanticDependencyDispatch* services) {
    Call call(s, Loading ? 0x103d64b0 : 0x103d66a0, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    call.spill(30);
    c.set(30, c.r(4));
    call.record(c.r(4));
    call.spill(29);
    c.set(29, c.r(3));
    constexpr auto frame = Loading ? 0xc0 : 0x50;
    call.push(frame);
    ScheduleFile<Loading> stream(call);
    const bool ok = file::transfer<Loading>(stream);
    call.restore<29>(frame, ok);
}
} // namespace cm::aot::training::schedule
