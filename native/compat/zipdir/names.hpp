#pragma once
#include "alerts.hpp"
#include "engine/archive/names.hpp"
#include "utils_adapter.hpp"
#include <bit>

namespace cm::aot::zipdir {

struct MemberNames {
    Call& call;
    guest::Cpu& c;
    Word mask, filename;

    bool reserved() {
        call.string<0x1077dc90>(0x10748990);
        c.compare(0, std::int32_t(c.r(3)), 0);
        return !c.r(3);
    }
    bool equal() {
        c.set({{3, filename}, {4, mask}});
        call.string<0x1077dc90>(0x107489ac);
        c.compare(0, std::int32_t(c.r(3)), 0);
        return !c.r(3);
    }
    void advance(Word pattern, Word name) { c.set({{31, pattern}, {30, name}, {27, filename + name}}); }
    std::uint8_t token(Word pattern) {
        c.set(26, mask + pattern);
        const auto byte = c.u8(mask + pattern);
        c.set({{3, byte}, {0, Word(std::int8_t(byte))}});
        call.record(c.r(0));
        if (byte) c.compare(0, std::int8_t(byte), '*');
        return byte;
    }
    bool followed_by_dot(Word pattern) {
        c.set(0, c.u8(mask + pattern + 1));
        c.compare(0, std::int32_t(c.r(0)), '.');
        return c.r(0) == '.';
    }
    bool trailing(Word pattern) {
        c.set(3, mask + pattern);
        c.set(0, Word(c.i8(c.r(3) + 1)));
        c.set(0, std::countl_zero(c.r(0)));
        return c.r(0) == 32;
    }
    bool dot(Word name) {
        c.set(26, filename + name);
        c.set(0, c.u8(c.r(26)));
        c.compare(0, std::int32_t(c.r(0)), '.');
        return c.r(0) == '.';
    }
    bool another_dot(Word name) {
        c.set({{3, filename + name + 1}, {4, '.'}});
        call.string<0x1077dd10>(0x10748a20);
        c.compare_logical(0, c.r(3), 0);
        return c.r(3) != 0;
    }
    bool present(Word name) {
        c.set(0, Word(c.i8(filename + name)));
        call.record(c.r(0));
        return c.r(0) != 0;
    }
    bool same_letter(Word pattern, Word name) {
        // Keep the game's character table, including bytes above ASCII.
        c.set(3, c.u8(filename + name));
        call.owned<try_modern_utils>(0x10746780, 0x10748a50);
        c.set(0, c.u8(mask + pattern));
        c.set({{26, c.r(3) & 255}, {3, c.r(0)}});
        call.owned<try_modern_utils>(0x10746780, 0x10748a60);
        c.set(0, c.r(3) & 255);
        c.compare_logical(0, c.r(0), c.r(26));
        return c.r(0) == c.r(26);
    }
};

inline void matches(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10748960, services);
    auto& c = call.cpu;
    call.save<26>();
    c.set(5, c.toc(slot::strings));
    const auto filename = c.r(4);
    const auto mask = c.r(3);
    c.set({{29, filename}, {28, mask}, {31, 0}, {3, filename}, {4, c.r(5) + 0x64}, {30, 0}});
    call.push(0x50);
    MemberNames text{call, c, mask, filename};
    call.finish<26>(0x50, rules::matches(text));
}
} // namespace cm::aot::zipdir
