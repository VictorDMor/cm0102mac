#pragma once
#include "notice.hpp"

namespace cm::aot::record_utils {
namespace notice {
struct Saved {
    unsigned first, second, third, flag, output, pool;
};
struct Frame {
    Saved args;
    Word bytes;
    compat::AlertSite bad_first, bad_other;
    bool begin(Call& call, bool reading) const {
        auto& c = call.cpu;
        call.save<26>();
        c.set(args.first, c.r(3));
        call.record(c.r(3));
        c.set(args.flag, c.toc(running));
        c.set(args.output, c.toc(message));
        c.set(args.second, c.r(4));
        c.set(args.pool, c.toc(texts));
        c.set(args.third, c.r(5));
        call.push(bytes);
        // The cursor is dereferenced by the transfer itself. Only
        // pointers to the item and to the record have diagnostics.
        const bool missing = !c.r(3);
        if (!missing && call.present(c.r(reading ? 5 : 4))) return true;
        call.alert(c.r(args.pool), c.r(args.output), missing ? bad_first : bad_other);
        call.stop(c.r(args.flag));
        call.finish<26>(bytes, 0);
        return false;
    }
};
template <class Row> void write(State& s, SemanticDependencyDispatch* services, Word root, Frame frame) {
    Call call(s, root, services);
    if (!frame.begin(call, false)) return;
    auto& c = call.cpu;
    transfer(Writer{{call, c.r(4), c.r(5)}}, Row{c.r(3)});
    call.finish<26>(frame.bytes, 1);
}
template <class Row> void read(State& s, SemanticDependencyDispatch* services, Word root, Frame frame) {
    Call call(s, root, services);
    if (!frame.begin(call, true)) return;
    auto& c = call.cpu;
    transfer(Reader{{call, c.r(3), c.r(4)}}, Row{c.r(5)});
    call.finish<26>(frame.bytes, 1);
}
constexpr Saved standard{29, 30, 31, 26, 27, 28};
} // namespace notice
inline void write_match(State& s, SemanticDependencyDispatch* services) {
    notice::write<MatchRecord>(
        s, services, 0x1030dcd0,
        {notice::standard, 0xa0, {0x160, 0x68, 0x40, 0x1030dd14}, {0x168, 0x48, 0x38, 0x1030dd74}});
}
inline void read_match(State& s, SemanticDependencyDispatch* services) {
    notice::read<MatchRecord>(
        s, services, 0x1030dee0,
        {notice::standard, 0xb0, {0x18e, 0x70, 0x48, 0x1030df24}, {0x196, 0x50, 0x40, 0x1030df84}});
}
inline void write_person(State& s, SemanticDependencyDispatch* services) {
    notice::write<PersonRecord>(
        s, services, 0x1030e110,
        {{31, 26, 27, 28, 29, 30}, 0xa0, {0x1bb, 0x68, 0x40, 0x1030e154}, {0x1c3, 0x48, 0x38, 0x1030e1b4}});
}
inline void read_person(State& s, SemanticDependencyDispatch* services) {
    notice::read<PersonRecord>(
        s, services, 0x1030e2a0,
        {notice::standard, 0xb0, {0x1e4, 0x70, 0x48, 0x1030e2e4}, {0x1ec, 0x50, 0x40, 0x1030e344}});
}
inline void write_total(State& s, SemanticDependencyDispatch* services) {
    notice::write<DatedTotal>(
        s, services, 0x1030e450,
        {{26, 27, 28, 29, 30, 31}, 0xa0, {0x20c, 0x68, 0x40, 0x1030e494}, {0x214, 0x48, 0x38, 0x1030e4f4}});
}
inline void read_total(State& s, SemanticDependencyDispatch* services) {
    notice::read<DatedTotal>(
        s, services, 0x1030e5d0,
        {notice::standard, 0xb0, {0x234, 0x78, 0x50, 0x1030e614}, {0x23c, 0x58, 0x48, 0x1030e674}});
}
} // namespace cm::aot::record_utils
