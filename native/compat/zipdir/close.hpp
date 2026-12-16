#pragma once
#include "member.hpp"

namespace cm::aot::zipdir {

// The caller owns a writable cell, not a stable handle. In particular,
// closing a stream and releasing its object each start with a fresh load.
struct MemberClose {
    Call& call;
    guest::Cpu& c;
    Word cell;

    void drain(Member file) {
        c.set(0, c.u8(file.base + Member::mode));
        c.compare_logical(0, c.r(0), 1);
        c.set(3, file.base + 0xa0000);
        if (c.r(0) != 1) {
            c.set(0, 0);
            c.put32(file.base + Member::available, 0);
            const auto live = c.u32(cell);
            c.set(3, live + 0xa0000);
            c.put32(live + Member::cursor, 0);
            return;
        }
        c.set(5, c.u32(file.base + Member::buffered));
        c.compare(0, std::int32_t(c.r(5)), 0);
        if (std::int32_t(c.r(5)) <= 0) return;
        c.set(3, file.base + 0x70000);
        c.set(6, c.u32(file.base));
        c.set({{4, 1}, {3, file.base + Member::out}});
        call.transfer<false>(0x10747950);
        const auto live = c.u32(cell);
        c.set({{0, 0}, {3, live + 0xa0000}});
        c.put32(live + Member::buffered, 0);
    }

    void last_run(Member file) {
        const auto count = c.u32(file.base + Member::count);
        c.set(5, count);
        c.compare(0, std::int32_t(count), 0);
        if (!count) return;
        c.compare(0, std::int32_t(count), 1);
        if (std::int32_t(count) <= 1) {
            c.set(3, file.base + Member::value);
            const auto value = c.u8(file.base + Member::value);
            c.set(0, value);
            c.compare_logical(0, value, rules::literal_limit);
            if (!rules::needs_marker(count, value)) {
                c.set(6, c.u32(file.base));
                c.set({{4, 1}, {5, 1}});
                return call.transfer<false>(0x10747a20);
            }
        }
        // Closing writes the marker and the value separately, without
        // buffering. A short write does not prevent the next transfer.
        c.set({{0, count + rules::literal_limit}, {3, c.sp() + 0x38}});
        call.writer(0x107479d4);
        c.put8(c.r(3), rules::marker(count));
        c.set({{4, 1}, {5, 1}});
        c.set(6, c.u32(cell));
        c.set(6, c.u32(c.r(6)));
        call.transfer<false>(0x107479f4);
        c.set(3, c.u32(cell));
        c.set({{4, 1}, {5, 1}});
        c.set(6, c.u32(c.r(3)));
        c.set(3, c.r(3) + Member::value);
        call.transfer<false>(0x10747a0c);
    }

    void publish(Member file) {
        c.set(0, c.u8(file.base + Member::mode));
        c.compare_logical(0, c.r(0), 1);
        if (c.r(0) != 1) return;
        const auto index = c.u32(file.base + Member::index);
        c.set({{0, index * rules::entry_size}, {3, file.base + index * rules::entry_size}});
        c.set(0, c.u32(file.entry(index) + Directory::length));
        c.compare(0, std::int32_t(c.r(0)), 0);
        if (!c.r(0)) return;
        c.set(0, c.u8(file.base + Member::format));
        c.compare_logical(0, c.r(0), rules::compressed);
        if (c.r(0) == rules::compressed) last_run(file);
        c.set(3, c.u32(cell));
        c.set({{4, 0}, {5, 0}});
        c.set(3, c.u32(c.r(3)));
        call.position<0x10777f10>(0x10747a34);
        c.set(3, c.u32(cell));
        c.set(4, c.u32(c.r(3)));
        c.set(3, c.r(3) + Member::directory);
        call.archive(0x10748b80, 0x10747a44);
    }

    void run() {
        c.set(4, c.u32(cell));
        c.compare_logical(0, c.r(4), 0);
        if (!c.r(4)) return;
        drain({c.r(4)});
        c.set(4, c.u32(cell));
        publish({c.r(4)});
        c.set(3, c.u32(cell));
        c.set(3, c.u32(c.r(3)));
        call.close(0x10747a50);
        c.set(3, c.u32(cell));
        c.set(0, 0);
        c.put32(c.r(3), 0);
        c.set(3, c.u32(cell));
        call.storage<0x107735a0>(0x10747a64);
        c.set(0, 0);
        c.put32(cell, 0);
    }
};

inline void close_member(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10747900, services);
    auto& c = call.cpu;
    c.set(0, c.lr());
    call.writer(0x10747904);
    call.spill(31);
    c.set(31, c.r(3));
    call.push(0x50);
    MemberClose{call, c, c.r(31)}.run();
    call.restore<31>(0x50);
}
} // namespace cm::aot::zipdir
