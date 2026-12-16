#pragma once
#include "member.hpp"

namespace cm::aot::zipdir {

class MemberWriter {
    Call& call;
    guest::Cpu& c;
    const Member file;
    const Word source, items, bytes;
    Word consumed = 0;

    // Each half of an escaped byte can fill the window separately. The
    // marker survives a flush, but the value must be fetched again after it.
    enum class Part { marker, value, literal };
    void emit(Part part, Word back, Word count = 0, bool saturated = false) {
        const bool marker = part == Part::marker;
        c.set(part == Part::value ? 6 : 4, file.base + 0xa0000);
        c.set(3, 0x30000);
        const auto buffered = c.u32(file.base + Member::buffered);
        c.set({{5, buffered}, {0, rules::buffer_size}});
        if (marker) {
            if (!saturated) c.set(3, count + rules::literal_limit);
            c.set(26, rules::marker(count));
        }
        c.compare(0, std::int32_t(buffered), rules::buffer_size);
        if (std::int32_t(buffered) < std::int32_t(rules::buffer_size)) {
            if (part == Part::value) c.set(4, c.u8(file.base + Member::value));
            c.set({{0, buffered + 1}, {3, buffered + 0x70000}});
            c.put32(file.base + Member::buffered, buffered + 1);
            c.set(3, buffered + Member::out);
            c.put8(file.base + Member::out + buffered, c.r(marker ? 26 : part == Part::value ? 4 : 7));
            return;
        }
        c.set(3, file.base + 0x70000);
        c.set(6, c.u32(file.base));
        c.set({{4, 1}, {3, file.base + Member::out}});
        call.transfer<false>(back);
        // A partial or failed write still starts a new one-byte window.
        c.set({{3, file.base + 0xa0000}, {0, 1}});
        c.put32(file.base + Member::buffered, 1);
        c.set(3, file.base + 0x70000);
        if (!marker) c.set(0, c.u8(file.base + Member::value));
        c.put8(file.base + Member::out, c.r(marker ? 26 : 0));
    }

    // The first byte of a new run stays pending until the following byte
    // differs, the count saturates, or the member closes.
    void begin() {
        c.set({{0, 1}, {30, consumed + 1}});
        c.put32(file.base + Member::count, 1);
        c.set(0, c.u8(source + consumed));
        c.set(27, source + ++consumed);
        c.put8(file.base + Member::value, c.r(0));
    }

    void accept() {
        const auto count = c.u32(file.base + Member::count);
        c.set(6, count);
        c.compare(0, std::int32_t(count), 0);
        if (!count) return begin();
        const auto value = c.u8(file.base + Member::value);
        c.set(7, value);
        const auto next = c.u8(source + consumed);
        c.set(0, next);
        c.compare_logical(0, value, next);
        if (value == next) {
            c.set(7, count + rules::literal_limit);
            c.compare(0, std::int32_t(c.r(7)), 0xff);
            if (rules::can_extend(count)) {
                c.set({{0, count + 1}, {27, source + consumed + 1}});
                c.put32(file.base + Member::count, count + 1);
                c.set(30, ++consumed);
                return;
            }
            emit(Part::marker, 0x10747dbc, count, true);
            emit(Part::value, 0x10747e18);
        } else {
            c.compare(0, std::int32_t(count), 1);
            if (std::int32_t(count) <= 1) c.compare_logical(0, value, rules::literal_limit);
            if (rules::needs_marker(count, value)) {
                emit(Part::marker, 0x10747ea8, count);
                emit(Part::value, 0x10747f04);
            } else {
                emit(Part::literal, 0x10747f64);
            }
        }
        begin();
    }

public:
    explicit MemberWriter(Call& call)
        : call(call), c(call.cpu), file{c.r(6)}, source(c.r(3)), items(c.r(5)), bytes(c.r(4) * items) {
        call.writer(0x10747cc4);
        call.save<26>();
        c.set(29, file.base);
        call.record(file.base);
        c.set(28, items);
        call.push(0x50);
    }

    Word run() {
        if (!file.base) return 0;
        c.set(0, c.u8(file.base + Member::mode));
        c.compare_logical(0, c.r(0), 1);
        if (c.r(0) != 1) return 0;
        const auto index = c.u32(file.base + Member::index);
        const auto length = file.entry(index) + Directory::length;
        c.set({{31, bytes}, {30, 0}, {0, index * rules::entry_size}, {6, file.base + index * rules::entry_size}});
        c.set(0, c.u32(length) + bytes);
        c.put32(length, c.r(0));
        c.set(0, c.u32(file.base + Member::position) + bytes);
        c.put32(file.base + Member::position, c.r(0));
        c.set(0, c.u8(file.base + Member::format));
        c.compare_logical(0, c.r(0), rules::compressed);
        if (c.r(0) != rules::compressed) {
            c.set(6, c.u32(file.base));
            call.transfer<false>(0x10747fc8);
            return c.r(3);
        }
        c.set(27, source);
        while (true) {
            c.compare(0, std::int32_t(consumed), std::int32_t(bytes));
            if (std::int32_t(consumed) >= std::int32_t(bytes)) return items;
            accept();
        }
    }
};

inline void write_member(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10747cc0, services);
    MemberWriter writer(call);
    call.finish<26>(0x50, writer.run());
}
} // namespace cm::aot::zipdir
