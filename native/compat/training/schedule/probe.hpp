#pragma once
#include "file.hpp"
#include "training_schedule_adapter.hpp"
#include <bit>

namespace cm::aot::training::schedule {
inline bool probe_header(Call& call, Word path, Word header) {
    auto& c = call.cpu;
    clear_bytes(call, header, file::header.block.bytes(), 0x103d6bbc);
    c.compare_logical(0, path, 0);
    if (!path) {
        call.report(c.r(31), c.r(30), {0x2b7, 0x40, 0x38, 0x103d6bdc}, alert_text);
        // Unlike the description routines, the stop cell is resolved
        // only after the dialog returns.
        c.set(4, c.toc(slot::running));
        c.set({{0, 0}, {3, 0}});
        c.put8(c.r(4), 0);
        return false;
    }
    c.set({{3, path}, {4, c.r(31) + binary_read}});
    call.external(0x10739de0, 0x103d6c2c);
    const auto stream = c.r(3);
    c.set(30, stream);
    call.record(stream);
    if (!stream) return false;
    const bool complete = transfer_part<true>(call, stream, header, file::header.block, 0x103d6c50);
    close_stream(call, stream, complete ? 0x103d6c70 : 0x103d6c60);
    if (!complete || !signature(c, header)) return false;
    const auto version = Word(c.i8(header + 4));
    c.s.wr<1>(guest::reg::xer_ca, version <= file::version);
    c.set(0, std::countl_zero(file::version - version));
    return version == file::version;
}

inline void probe(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d6b80, services);
    auto& c = call.cpu;
    const auto path = c.r(3), header = c.r(4);
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(literals));
    c.set(5, file::header.block.bytes());
    call.spill(30);
    c.set(30, c.toc(slot::messages));
    call.spill(29);
    c.set({{29, header}, {4, 0}});
    call.spill(28);
    c.set({{28, path}, {3, header}});
    call.push(0x70);
    const auto accepted = probe_header(call, path, header);
    call.restore<28>(0x70, accepted);
}

inline void filter(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x103d6b40, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, 2);
    call.push(0xb0);
    c.set(4, c.sp() + 0x38);
    call.owned<try_modern_training_schedule>(0x103d6b80, 0x103d6b5c);
    const auto accepted = std::int8_t(c.r(3));
    c.set(0, Word(accepted));
    call.record(Word(accepted));
    if (accepted) c.set(31, 1);
    call.restore<31>(0xb0, c.r(31));
}
} // namespace cm::aot::training::schedule
