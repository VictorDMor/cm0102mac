#pragma once
#include "transport.hpp"

namespace cm::aot::tcpip {
// Open Transport uses the same option block as input and output. The
// descriptor lengths differ. Both point into guest memory.
struct Options : Call {
    using Call::Call;
    void request(Word option, Word bytes) {
        c.put32(local(0x50), option);
        c.put32(local(0x4c), bytes);
        c.put32(local(0x54), 4);
        c.put32(local(0x40), option);
        c.put32(local(0x38), bytes);
    }
    Word outcome(Word option) {
        const auto status = c.u32(option + 12);
        c.compare_logical(0, status, 32);
        return status == 32 ? 0 : status;
    }
};
inline void setOption(State& s, Port* port) {
    Options f(s, 0x1074ed70, port);
    auto& c = f.c;
    const Word endpoint = c.r(3), level = c.r(4), key = c.r(5), value = c.r(6);
    f.save<32>();
    f.push(112);
    const Word option = f.local(0x58);
    c.put32(option + 4, level);
    c.put32(option + 8, key);
    c.put32(option, 20);
    c.put32(option + 12, 0);
    c.put32(option + 16, value);
    f.request(option, 20);
    Word result = f.platform(0x107811b8, 0x1074edc0, {endpoint, f.local(0x48), f.local(0x38), value, option, 0, 20});
    if (!f.failed(result)) result = f.outcome(option);
    f.restore<32>(112, result);
}
inline void setOptionPair(State& s, Port* port) {
    Options f(s, 0x1074edf0, port);
    auto& c = f.c;
    f.save<27>();
    const Word endpoint = f.keep(27, c.r(3)), level = f.keep(28, c.r(4)), key = f.keep(29, c.r(5)),
               pair = f.keep(31, c.r(6));
    f.push(112);
    const Word option = f.keep(30, f.platform(0x1077fc70, 0x1074ee18, {24}));
    f.record(option);
    if (!option) return f.finish<27>(112, Word(-152));
    c.put32(option, 24);
    c.put32(option + 4, level);
    c.put32(option + 8, key);
    c.put32(option + 12, 0);
    c.put32(option + 16, c.u32(pair));
    const Word second = c.u32(pair + 4);
    c.put32(option + 20, second);
    f.request(option, 24);
    Word result = f.platform(0x107811b8, 0x1074ee7c, {endpoint, f.local(0x48), f.local(0x38), second, 24});
    f.record(result);
    if (!result) result = f.outcome(option);
    c.set(31, result);
    f.platform(0x1077fc58, 0x1074eea0, {option});
    f.finish<27>(112, result);
}

struct Factory : Call {
    using Call::Call;
    Word endpoint() const { return c.u32(local(0x3c)); }
    bool configure(Word mode) {
        if (failed(platform(0x10781188, 0x10745bfc, {endpoint()}))) return false;
        if (failed(platform(0x107811a0, 0x10745c10, {endpoint()}))) return false;
        record(mode);
        if (mode) return !failed(invoke(0x1074ed70, 0x10745cb4, {endpoint(), 0, 32, 1}));
        if (failed(invoke(0x1074ed70, 0x10745c38, {endpoint(), 0, 4, 1}))) return false;
        record(0);
        c.put32(local(0x40), 1);
        const Word peer = endpoint();
        c.put32(local(0x44), Word(-3));
        if (failed(invoke(0x1074edf0, 0x10745c6c, {peer, 6, 8, local(0x40)}))) return false;
        record(0);
        if (failed(invoke(0x1074ed70, 0x10745c90, {endpoint(), 6, 1, 1}))) return false;
        record(0);
        return true;
    }
};
inline void openEndpoint(State& s, Port* port) {
    Factory f(s, 0x10745ba0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word mode = f.keep(31, c.r(5));
    f.spill(30);
    const Transport t{f.keep(30, c.r(3))};
    const Word configuration = c.r(4);
    f.push(80);
    c.put32(f.local(0x3c), 0);
    const Word spec = f.platform(0x10781158, 0x10745bcc, {configuration});
    const Word endpoint = f.platform(0x10781170, 0x10745be4, {spec, 0, 0, f.local(0x38), c.u32(t.context())});
    const Word status = c.u32(f.local(0x38));
    c.put32(f.local(0x3c), endpoint);
    if (!f.failed(status) && f.configure(mode & 255)) return f.restore<30>(80, f.endpoint());
    if (f.present(f.endpoint())) f.release(t, f.local(0x3c), 0x10745cdc);
    f.restore<30>(80, 0);
}
} // namespace cm::aot::tcpip
