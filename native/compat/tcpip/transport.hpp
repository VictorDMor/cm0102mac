#pragma once
#include "compat/runtime/native_call.hpp"
#include "compat/runtime/source_alert.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "import_descriptor_adapter.hpp"
#include "tcpip_adapter.hpp"

namespace cm::aot::tcpip {
using Word = std::uint32_t;
using Int = std::int32_t;
using Port = SemanticDependencyDispatch;
constexpr Word invalid = Word(-1), disconnected = Word(-2);
constexpr Int noData = -3162;

// Prefix of a network session. Each occupied table cell holds the
// guest endpoint reference, independent of the session's peer numbers.
struct Transport {
    Word base;
    Word slots() const { return base; }
    Word capacity() const { return base + 4; }
    Word listener() const { return base + 8; }
    Word datagram() const { return base + 12; }
    Word context() const { return base + 16; }
    Word active() const { return base + 20; }
};

struct Call : compat::NativeCall {
    using NativeCall::NativeCall;
    guest::Cpu& c = cpu;
    Word local(Word offset) const { return c.sp() + offset; }
    Word keep(unsigned reg, Word value) {
        c.set(reg, value);
        return value;
    }
    bool present(Word value) {
        c.compare_logical(0, value, 0);
        return value != 0;
    }
    bool failed(Word status) {
        c.compare(0, Int(status), 0);
        return status != 0;
    }
    void args(std::initializer_list<Word> words) {
        unsigned n = 3;
        for (Word word : words) c.set(n++, word);
    }
    Word invoke(Word entry, Word back, std::initializer_list<Word> words) {
        args(words);
        owned<try_modern_tcpip>(entry, back);
        return c.r(3);
    }
    // An import descriptor tails to the current CFM target. Both the
    // descriptor and the caller's TOC slot remain live guest state.
    Word platform(Word descriptor, Word back, std::initializer_list<Word> words) {
        args(words);
        owned<try_modern_import_descriptor>(descriptor, back);
        c.set(2, c.u32(local(20)));
        return c.r(3);
    }
    void release(Transport t, Word slot, Word back) { invoke(0x10745d00, back, {t.base, slot}); }
    bool activate(Transport t, Word back, bool inlined) {
        const Word active = c.u8(t.active());
        if (inlined) c.set(3, active);
        record(Word(std::int8_t(active)));
        if (active) return true;
        const Word status = platform(0x10781230, back, {1, t.context()});
        const bool ready = !failed(status);
        if (ready) c.put8(t.active(), 1);
        if (inlined) record(ready);
        return ready;
    }
};

inline void initialize(State& s, Port* port) {
    Call f(s, 0x107450b0, port);
    f.save<32>();
    f.spill(31);
    const Transport t{f.keep(31, f.c.r(3))};
    f.push(64);
    f.restore<31>(64, f.activate(t, 0x107450dc, false));
}

inline void freeSlot(State& s, Port* port) {
    Call f(s, 0x10745db0, port);
    auto& c = f.c;
    const Transport t{c.r(3)};
    for (Word i = 0;; ++i) {
        c.set({{5, 4 * i}, {6, i}});
        const Int count = c.i16(t.capacity());
        c.compare(0, Int(i), count);
        if (Int(i) >= count) {
            c.set(3, invalid);
            break;
        }
        const Word slots = f.keep(4, c.u32(t.slots()));
        if (!f.present(c.u32(slots + 4 * i))) {
            c.set(3, i);
            break;
        }
    }
    c.finish();
}
} // namespace cm::aot::tcpip
