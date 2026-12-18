#pragma once
#include "call.hpp"

namespace cm::aot::linked_text {
namespace lifetime {
inline void initialize(Call& call, Document object) {
    auto& c = call.cpu;
    call.save_link();
    c.set(0, 0);
    call.allocate_frame(0x40);
    c.put32(object.text(), 0);
    c.put32(object.links(), 0);
}

// Destruction leaves both pointer fields intact. Clear publishes each
// null only after releasing that field, before examining the next one.
inline void release(Call& call, Document object, bool reset) {
    auto& c = call.cpu;
    c.set(3, c.u32(object.text()));
    if (call.present(c.r(3))) {
        call.storage<0x10773610>(reset ? 0x1074c594 : 0x1074b7f0);
        if (reset) {
            c.set(0, 0);
            c.put32(object.text(), 0);
        }
    }
    c.set(3, c.u32(object.links()));
    if (call.present(c.r(3))) {
        c.set(4, 1);
        call.lifetime(0x10738c20, reset ? 0x1074c5b0 : 0x1074b804);
        if (reset) {
            c.set(0, 0);
            c.put32(object.links(), 0);
        }
    }
}
} // namespace lifetime

inline void construct(State& s, SemanticDependencyDispatch* services) {
    Call call(s, entry::construct, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    const bool seeded = call.present(c.r(4));
    c.set(31, c.r(3));
    lifetime::initialize(call, {c.r(31)});
    if (seeded) call.text(entry::assign, 0x1074b70c);
    call.restore<31>(0x40, c.r(31));
}

inline void duplicate(State& s, SemanticDependencyDispatch* services) {
    Call call(s, entry::duplicate, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    const Document source{c.r(4)};
    c.set(31, source.at);
    call.record(source.at);
    call.spill(30);
    c.set(30, c.r(3));
    lifetime::initialize(call, {c.r(30)});
    if (source.at) {
        c.set(4, c.u32(source.text()));
        if (call.present(c.r(4))) call.text(entry::assign, 0x1074b76c);
        c.set(3, c.u32(source.links()));
        if (call.present(c.r(3))) {
            call.rewind({c.r(3)});
            while (const Link link{call.next(source, 4, 0x1074b79c)}) {
                c.set(5, c.u32(link.kind()));
                c.set(3, c.r(30));
                c.set(6, c.u32(link.id()));
                call.text(entry::add_link, 0x1074b794);
            }
        }
    }
    call.restore<30>(0x40, c.r(30));
}

inline void destroy(State& s, SemanticDependencyDispatch* services) {
    Call call(s, entry::destroy, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(4));
    call.spill(30);
    c.set(30, c.r(3));
    call.record(c.r(30));
    call.push(0x40);
    if (c.r(30)) {
        lifetime::release(call, {c.r(30)}, false);
        const auto mode = std::int16_t(c.r(31));
        c.set(0, Word(mode));
        call.record(c.r(0));
        if (mode > 0) {
            c.set(3, c.r(30));
            call.storage<0x107735a0>(0x1074b814);
        }
    }
    call.restore<30>(0x40, c.r(30));
}

inline void clear(State& s, SemanticDependencyDispatch* services) {
    Call call(s, entry::clear, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(3));
    call.push(0x40);
    lifetime::release(call, {c.r(31)}, true);
    call.restore<31>(0x40, 1);
}
} // namespace cm::aot::linked_text
