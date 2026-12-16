#pragma once
#include "member.hpp"
#include "engine/archive/position.hpp"

namespace cm::aot::zipdir {

struct MemberCursor {
    Call& call;
    guest::Cpu& c;
    Member file;

    Word entry() {
        const auto index = c.u32(file.base + Member::index);
        c.set({{0, index * rules::entry_size}, {3, file.base + index * rules::entry_size}});
        return file.entry(index);
    }
    Word start() {
        c.set(0, c.u32(entry()));
        return c.r(0);
    }
    Word current() {
        c.set(3, c.u32(file.base));
        call.position<0x10777cc0>(0x10748060);
        return c.r(3);
    }
    Word end() {
        const auto selected = entry();
        c.set(0, c.u32(selected + Directory::length));
        c.set(3, c.u32(selected));
        return c.r(3) + c.r(0);
    }
    rules::Extent bounds(Word target) {
        c.set(4, target);
        const auto selected = entry();
        c.set(5, c.u32(selected));
        const rules::Extent extent{c.r(5), c.u32(selected + Directory::length)};
        c.set(0, extent.end());
        c.compare(0, std::int32_t(target), std::int32_t(extent.end()));
        if (std::int32_t(target) < std::int32_t(extent.end()))
            c.compare(0, std::int32_t(target), std::int32_t(extent.start));
        return extent;
    }
    bool select(Word position) {
        c.set(0, position);
        c.put32(file.base + Member::position, position);
        c.set(0, c.u8(file.base + Member::format));
        c.compare_logical(0, c.r(0), rules::compressed);
        return c.r(0) == rules::compressed;
    }
    Word move(Word target) {
        c.set(3, c.u32(file.base));
        c.set({{4, target}, {5, 0}});
        call.position<0x10777f10>(0x10748138);
        return c.r(3);
    }
    void rewind() {
        const auto index = c.u32(file.base + Member::index);
        c.set({{0, index}, {5, 0}});
        c.set(3, c.u32(file.base));
        c.set({{0, index * rules::entry_size}, {4, file.base + index * rules::entry_size}});
        c.set(4, c.u32(file.entry(index)));
        call.position<0x10777f10>(0x107480ec);
        c.set({{0, 0}, {30, 0}});
        c.put32(file.base + Member::count, 0);
        c.put32(file.base + Member::used, 0);
    }
    Word position(Word i) {
        c.set(0, c.u32(file.base + Member::position));
        c.compare(0, std::int32_t(i), std::int32_t(c.r(0)));
        return c.r(0);
    }
    void discard() {
        c.set({{6, file.base}, {3, c.sp() + 0x38}, {4, 1}, {5, 1}});
        call.archive(0x10747a80, 0x10748114);
        c.set(30, c.r(30) + 1);
    }
    Word seek(Word origin, Word offset) {
        if (!file.base) return rules::seek_failure;
        c.set(0, c.u8(file.base + Member::mode));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) return rules::seek_failure;
        c.compare(0, std::int32_t(origin), 1);
        if (origin != 1) c.compare(0, std::int32_t(origin), std::int32_t(origin) < 1 ? 0 : 3);
        return rules::seek(*this, origin, offset);
    }
};

inline void seek_member(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10747fe0, services);
    auto& c = call.cpu;
    c.set(0, c.lr());
    call.spill(31);
    c.set(31, c.r(3));
    call.record(c.r(31));
    call.spill(30);
    c.set(30, c.r(4));
    call.push(0x50);
    MemberCursor cursor{call, c, {c.r(31)}};
    c.set(3, cursor.seek(c.r(5), c.r(30)));
    call.restore<30>(0x50);
}

inline void tell_member(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10748150, services);
    auto& c = call.cpu;
    const Member file{c.r(3)};
    c.set(0, c.lr());
    call.writer(0x10748154);
    call.spill(31);
    c.set(31, file.base);
    call.record(file.base);
    call.push(0x40);
    if (!file.base) {
        c.set(3, rules::seek_failure);
    } else {
        // The two formats use opposite conventions: absolute for a
        // compressed entry, stream position relative to the entry otherwise.
        c.set(0, c.u8(file.base + Member::format));
        c.compare_logical(0, c.r(0), rules::compressed);
        if (c.r(0) == rules::compressed) {
            const auto index = c.u32(file.base + Member::index);
            c.set(0, index);
            c.set(4, c.u32(file.base + Member::position));
            c.set({{0, index * rules::entry_size}, {3, file.base + index * rules::entry_size}});
            c.set(0, c.u32(file.entry(index)));
            c.set(3, c.r(4) + c.r(0));
        } else {
            c.set(3, c.u32(file.base));
            call.position<0x10777cc0>(0x107481a0);
            const auto index = c.u32(file.base + Member::index);
            c.set({{0, index * rules::entry_size}, {4, file.base + index * rules::entry_size}});
            c.set(0, c.u32(file.entry(index)));
            c.set(3, c.r(3) - c.r(0));
        }
    }
    call.restore<31>(0x40);
}
} // namespace cm::aot::zipdir
