#pragma once
#include "calendar.hpp"
#include "engine/key_nation/table.hpp"
#include "compat/runtime/native_call.hpp"
#include "compat/runtime/source_alert.hpp"
#include "key_nation_adapter.hpp"
#include "database_adapter.hpp"
#include "date_adapter.hpp"

namespace cm::aot::key_nation {
using Word = std::uint32_t;
namespace rules = cm::engine::key_nation;
namespace slot {
inline constexpr int text = -0x5424, message = -0x7ba8, running = -0x7bac;
}
struct Nation {
    static constexpr Word bytes = 0x128, id = 0x68, region = 0x74, name = 0xae, alternate_name = 0xe1, active = 0x120;
    static constexpr Word field(bool alternate) { return alternate ? alternate_name : name; }
};
struct Club {
    static constexpr Word league = 0x14, nation = 0x2c;
};
class Call final : public compat::NativeCall {
public:
    using NativeCall::NativeCall;
    void manager(Word entry, Word back) {
        const auto& d = key_nation_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_key_nation>(entry, back, d.resume == entry, d.observer);
    }
    bool outside(Word back) {
        owned<try_modern_database>(0x100c7d00, back);
        return byte(3);
    }
    void alert(Word pool, Word message, compat::AlertSite site) {
        compat::source_alert(*this, pool, message, site, {0, 0xf, 0x1c});
    }
    void fail() {
        cpu.set(4, cpu.toc(slot::running));
        cpu.set({{0, 0}, {3, 0}});
        cpu.put8(cpu.r(4), cpu.r(0));
    }
    bool byte(unsigned reg) {
        cpu.set(0, Word(std::int8_t(cpu.r(reg))));
        record(cpu.r(0));
        return cpu.r(0) != 0;
    }
    bool nonnull(unsigned reg) {
        cpu.compare_logical(0, cpu.r(reg), 0);
        return cpu.r(reg) != 0;
    }
    bool equal(unsigned a, unsigned b) {
        cpu.compare_logical(0, cpu.r(a), cpu.r(b));
        return cpu.r(a) == cpu.r(b);
    }
    bool more(unsigned reg) {
        cpu.set(0, Word(std::int8_t(cpu.r(reg))));
        cpu.compare(0, std::int32_t(cpu.r(0)), rules::count);
        return std::int32_t(cpu.r(0)) < rules::count;
    }
    bool counted() {
        auto& s = cpu.s;
        const auto left = Word(s.r<4>(guest::reg::ctr)) - 1;
        s.wr<4>(guest::reg::ctr, left);
        return left != 0;
    }
};
} // namespace cm::aot::key_nation
