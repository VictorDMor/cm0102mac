#pragma once
#include "layout.hpp"
#include "compat/runtime/source_alert.hpp"
#include "discipline_adapter.hpp"
#include "record_list_adapter.hpp"
#include "ruling_body_adapter.hpp"

namespace cm::aot::ruling_body {
class Call final : public compat::NativeCall {
public:
    using NativeCall::NativeCall;
    void book(Word target, Word back) {
        const auto& d = ruling_body_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_ruling_body>(target, back, d.resume == target, d.observer);
    }
    void list(Word target, Word back) {
        const auto& d = record_list_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_record_list>(target, back, d.resume == target, d.observer);
    }
    void discipline(Word target, Word back) { owned<try_modern_discipline>(target, back); }
    void method(Word back) {
        external(0x10781320, back);
        cpu.set(2, cpu.u32(cpu.sp() + 0x14));
    }
    void alert(Word pool, Word message, compat::AlertSite site) {
        compat::source_alert(*this, pool, message, site, {0, 0x10, 0x1d});
    }
    void stop_game() {
        cpu.set(3, cpu.toc(slot::running));
        cpu.set(0, 0);
        cpu.put8(cpu.r(3), 0);
    }
    bool present(Word address) {
        cpu.compare_logical(0, address, 0);
        return address != 0;
    }
    bool same(Word a, Word b) {
        cpu.compare_logical(0, a, b);
        return a == b;
    }
    bool equal(std::int32_t a, std::int32_t b) {
        cpu.compare(0, a, b);
        return a == b;
    }
    bool byte(Word value) {
        cpu.set(0, Word(std::int8_t(value)));
        record(cpu.r(0));
        return cpu.r(0) != 0;
    }
};
} // namespace cm::aot::ruling_body
