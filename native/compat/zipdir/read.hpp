#pragma once
#include "member.hpp"

namespace cm::aot::zipdir {

class MemberReader {
    Call& call;
    guest::Cpu& c;
    const Member file;
    const Word destination, width;
    Word bytes, produced = 0;
    static constexpr Word high = 0xa0000;

    bool remaining() {
        c.compare(0, std::int32_t(produced), std::int32_t(bytes));
        return std::int32_t(produced) < std::int32_t(bytes);
    }

    // The stream refills once per missing token byte. Even a zero reply
    // consumes the previous first byte of the buffer and sets the cursor to one.
    std::uint8_t next_byte(Word back) {
        const auto cursor = c.u32(file.base + Member::cursor);
        c.set(3, cursor);
        const auto available = c.u32(file.base + Member::available);
        c.set(0, available);
        c.compare(0, std::int32_t(cursor), std::int32_t(available));
        if (std::int32_t(cursor) < std::int32_t(available)) {
            c.set({{0, cursor + 1}, {3, cursor + 0x40000}});
            c.put32(file.base + Member::cursor, cursor + 1);
            c.set(3, cursor + Member::in);
            c.set(0, c.u8(file.base + Member::in + cursor));
        } else {
            c.set({{3, file.base + 0x40000}, {4, 0x30000}, {5, rules::buffer_size}});
            c.set(6, c.u32(file.base));
            c.set({{4, 1}, {3, file.base + Member::in}});
            call.transfer<true>(back);
            c.set({{4, file.base + high}, {0, 1}});
            c.put32(file.base + Member::available, c.r(3));
            c.set(3, file.base + 0x40000);
            c.put32(file.base + Member::cursor, 1);
            c.set(0, c.u8(file.base + Member::in));
        }
        return std::uint8_t(c.r(0));
    }

    // Only borrow bytes within a mapped, unobserved, non-aliasing window.
    // Reacquire both spans after every refill. A callback can change the map.
    void buffered() {
        auto& memory = c.s.memory;
        const auto at = destination + produced;
        const auto size = bytes - produced;
        const auto end = std::uint64_t(file.base) + Member::bytes;
        // A wrapped signed limit can leave data to decode at width zero.
        // The ensuing division trap exposes the last token's registers.
        if (!width || size < 4 || end > (std::uint64_t{1} << 32)) return;
        // Extraction reads directly into the other buffer of this member.
        // Never cross either edge into compressed data or live cursors.
        const auto past = std::uint64_t(at) + size;
        const bool extracting = at >= file.base + Member::out && past <= file.base + Member::cursor;
        if (!extracting && at < end && past > file.base) return;
        if (!GuestRegisterFrame::unobserved_scratch(memory, file.base + Member::used, 9) ||
            !GuestRegisterFrame::unobserved_scratch(memory, file.base + Member::cursor, 12))
            return;
        const auto cursor = c.u32(file.base + Member::cursor);
        const auto limit = c.u32(file.base + Member::available);
        if (limit > rules::buffer_size || cursor >= limit) return;
        const auto* input = GuestRegisterFrame::readable_span(memory, file.base + Member::in + cursor, limit - cursor);
        auto* output = GuestRegisterFrame::writable_span(memory, at, size);
        if (!input || !output) return;
        const auto result = rules::decode({input, limit - cursor}, {output, size});
        if (!result.consumed) return;
        produced += result.produced;
        c.set(29, produced);
        c.set(25, destination + produced - (result.pending_length ? result.last_used : 0));
        c.put32(file.base + Member::cursor, cursor + result.consumed);
        if (result.last_used) {
            c.put8(file.base + Member::value, result.value);
            c.set(4, result.last_used);
            if (result.pending_length) {
                c.put32(file.base + Member::count, result.pending_length);
                c.put32(file.base + Member::used, result.last_used);
            }
        }
    }

    void drain() {
        c.set(3, destination + produced);
        for (;;) {
            c.set(4, c.u32(file.base + Member::used));
            c.set(0, c.u32(file.base + Member::count));
            c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
            if (std::int32_t(c.r(4)) >= std::int32_t(c.r(0)) || !remaining()) return;
            call.writer(0x10747b28);
            c.set(0, c.u8(file.base + Member::value));
            c.set(29, ++produced);
            c.put8(c.r(3), c.r(0));
            c.set(3, c.r(3) + 1);
            c.set(4, c.u32(file.base + Member::used));
            c.set(0, c.r(4) + 1);
            c.put32(file.base + Member::used, c.r(0));
        }
    }

    void decode() {
        while (remaining()) {
            c.set(0, c.u32(file.base + Member::count));
            c.compare(0, std::int32_t(c.r(0)), 0);
            if (c.r(0)) drain();
            if (!remaining()) break;

            c.set({{0, 0}, {31, file.base + high}});
            c.put32(file.base + Member::count, 0);
            c.set(25, destination + produced);
            c.put32(file.base + Member::used, 0);
            do {
                buffered();
                if (produced == bytes) break;
                const auto token = next_byte(0x10747bbc);
                c.set(3, token);
                c.compare_logical(0, token, rules::literal_limit);
                if (rules::is_literal(token)) {
                    call.writer(0x10747be0);
                    c.put8(c.r(25), token);
                    c.set(29, ++produced);
                    c.set(25, c.r(25) + 1);
                } else {
                    c.set({{0, rules::repetitions(token)}, {4, file.base + high}});
                    c.put32(file.base + Member::count, c.r(0));
                    const auto value = next_byte(0x10747c44);
                    c.put8(file.base + Member::value, value);
                }
                c.set(0, c.u32(file.base + Member::count));
                c.compare(0, std::int32_t(c.r(0)), 0);
            } while (!c.r(0) && remaining());
        }
    }

public:
    explicit MemberReader(Call& call)
        : call(call), c(call.cpu), file{c.r(6)}, destination(c.r(3)), width(c.r(4)), bytes(width * c.r(5)) {
        call.writer(0x10747a84);
        call.save<25>();
        c.set(28, file.base);
        call.record(file.base);
        c.set({{26, destination}, {27, width}});
        call.push(0x60);
    }

    Word run() {
        if (!file.base) return 0;
        c.set(0, c.u8(file.base + Member::mode));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) return 0;
        const auto index = c.u32(file.base + Member::index);
        c.set({{0, index}, {30, bytes}});
        const auto position = c.u32(file.base + Member::position);
        c.set({{4, position}, {29, 0}, {0, index * rules::entry_size}, {3, file.base + index * rules::entry_size}});
        const auto length = c.u32(file.entry(index) + Directory::length);
        c.set({{3, length}, {0, length - bytes}});
        c.compare(0, std::int32_t(position), std::int32_t(length - bytes));
        if (std::int32_t(position) > std::int32_t(length - bytes)) {
            bytes = length - position;
            c.set(30, bytes);
            call.record(bytes);
            if (std::int32_t(bytes) <= 0) return 0;
        }
        // A live position can change between the limit check and the advance.
        c.set(0, c.u32(file.base + Member::position) + bytes);
        c.put32(file.base + Member::position, c.r(0));
        c.set(0, c.u8(file.base + Member::format));
        c.compare_logical(0, c.r(0), rules::compressed);
        if (c.r(0) == rules::compressed) {
            decode();
            if (!width) [[unlikely]]
                c.s.pc = 0x10747c7c;
            return Word(divide_signed<4>(bytes, width));
        }

        // Plain streams back out the incomplete last item. Compressed ones
        // consume the remaining bytes even if they do not form a whole item.
        if (!width) [[unlikely]]
            c.s.pc = 0x10747c84;
        const auto items = Word(divide_signed<4>(bytes, width));
        c.set(5, items);
        c.set(0, c.u32(file.base + Member::position));
        c.set({{3, destination}, {4, width}, {6, bytes - items * width}});
        c.set(0, c.r(0) - c.r(6));
        c.put32(file.base + Member::position, c.r(0));
        c.set(6, c.u32(file.base));
        call.transfer<true>(0x10747cac);
        return c.r(3);
    }
};

inline void read_member(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10747a80, services);
    MemberReader reader(call);
    call.finish<25>(0x60, reader.run());
}
} // namespace cm::aot::zipdir
