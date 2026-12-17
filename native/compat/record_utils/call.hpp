#pragma once
#include "compat/runtime/source_alert.hpp"

namespace cm::aot::record_utils {
using Word = std::uint32_t;
constexpr int texts = -0x5030, message = -0x7ba8, running = -0x7bac;

class Call final : public compat::NativeCall {
public:
    using NativeCall::NativeCall;
    bool present(Word pointer) {
        cpu.compare_logical(0, pointer, 0);
        return pointer != 0;
    }
    // Small routines interleave individual register saves with global
    // loads. Their error path looks up the running flag after the dialog.
    void small_frame() {
        save<32>();
        spill(31);
        present(cpu.r(3));
        cpu.set(31, cpu.toc(texts));
        spill(30);
        cpu.set(30, cpu.toc(message));
        push(0x70);
    }
    void alert(Word pool, Word output, compat::AlertSite site) {
        compat::source_alert(*this, pool, output, site, {0, 0x11, 0x1e});
    }
    void stop(Word flag) {
        cpu.set({{0, 0}, {3, 0}});
        cpu.put8(flag, 0);
    }
    // Player identity and venue text instead retain the running flag
    // from entry. A dialog can change the global it came from.
    void guarded_frame(Word pointer) {
        save<32>();
        spill(31);
        present(pointer);
        cpu.set(31, cpu.toc(texts));
        spill(30);
        cpu.set(30, cpu.toc(message));
        spill(29);
        cpu.set(29, cpu.toc(running));
        push(0xa0);
    }
    void reject(compat::AlertSite site) {
        alert(cpu.r(31), cpu.r(30), site);
        stop(cpu.r(29));
        restore<29>(0xa0);
    }
    void missing(Word line, Word back) {
        alert(cpu.r(31), cpu.r(30), {line, 0x40, 0x38, back});
        cpu.set(4, cpu.toc(running));
        stop(cpu.r(4));
        restore<30>(0x70);
    }
};
} // namespace cm::aot::record_utils
