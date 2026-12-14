#pragma once

#include "commentary_oracle.hpp"
#include <algorithm>
#include <optional>

namespace cm::checks::commentary::history {
using namespace event_fixture;
constexpr Word writer = 0x10204710, reader = 0x10204b20;
constexpr Word info = fixture + 0x55000, first = fixture + 0x70000, second = first + 0x5000;
constexpr Word directory = logging + 0x1000, manager = fixture + 0x64000, failure = fixture + 0x80;
constexpr Word data = 0x40, position = 4, opened = 8, closed = 12, created = 16, attempted = 20;
constexpr Word quantity = queue + 6, packets = queue + 0x978;
constexpr Word missing = UINT32_MAX;
constexpr Word version = 1, serial = 237;
struct Header {
    Word id = serial, count = 6, type = version, length = 12;
};

// Each run gets its own stream positions, flags, byte buffers and global
// serial in the fixture image. No file access escapes the comparison.
struct Files {
    std::optional<Header> a = Header{}, b{};
    Word category = 1, requested = 3, offset = 12, lookup = serial;
    Word limit = UINT32_MAX;
    bool create_error = false, seek_error = false, close_error = false;
    bool bad_tell = false, header_error = false;
    std::optional<Word> result{}, new_count{};

    static void seed_file(State& s, Word file, const std::optional<Header>& header) {
        auto& m = s.memory;
        m.write<4>(file, header ? header->length : missing);
        if (!header) return;
        m.write<4>(file + data, header->type);
        m.write<4>(file + data + 4, header->id);
        m.write<4>(file + data + 8, header->count);
        for (Word i = 12; i < header->length; ++i)
            m.write<1>(file + data + i, (i * 47 + (file == first ? 89 : 53)) & 255);
    }
    std::unique_ptr<State> prepare(Word entry) const {
        auto s = input(entry);
        auto& m = s->memory;
        seed_file(*s, first, a);
        seed_file(*s, second, b);
        m.write<4>(toc - 0x7b4c, manager);
        m.write<4>(manager, manager + 0x100);
        m.write<4>(manager + 0x118, 0x7fffffff);
        m.write<1>(failure, 0xff);
        m.write<4>(info, offset);
        m.write<4>(info + 4, requested);
        m.write<4>(info + 8, lookup);
        m.write<1>(info + 12, category);
        m.write<2>(quantity, entry == writer ? requested : 0x5a5a);
        for (Word i = 0; i < 160; ++i) m.write<1>(packets + i, (i * 17 + 3) & 255);
        s->wr<4>(12, queue);
        s->wr<4>(16, info);
        s->wr<4>(20, category);
        return s;
    }

    Word operator()(State& s, Word target, unsigned) const {
        auto& m = s.memory;
        const Word arg = s.r<4>(12), size = s.r<4>(16), count = s.r<4>(20), handle = s.r<4>(24);
        const auto valid = [&](Word file) {
            require((file == first || file == second) && m.read<4>(file + opened), "Invalid history handle");
        };
        switch (target) {
        case 0x10746280: {
            require(arg == directory + 0xac, "Incorrect history directory");
            const bool special = std::uint8_t(category) != 0;
            if (size == directory + (special ? 0x5e : 0x82)) return first;
            require(size == directory + (special ? 0x70 : 0x97), "Incorrect history file");
            return second;
        }
        case 0x10739de0: {
            require(arg == first || arg == second, "Unknown history path");
            const bool create = size == directory + 0xb9;
            require(create || size == directory + 0xb5 || size == directory + 0xbc, "Invalid open mode");
            m.write<4>(arg + attempted, m.read<4>(arg + attempted) + 1);
            if (create) {
                if (create_error) return 0;
                m.write<4>(arg, 0);
                m.write<4>(arg + created, 1);
            } else if (m.read<4>(arg) == missing) return 0;
            m.write<4>(arg + position, 0);
            m.write<4>(arg + opened, 1);
            return arg;
        }
        case 0x10777f10:
            valid(arg);
            require(count == 0 || count == 2, "Invalid history seek origin");
            if (seek_error) return UINT32_MAX;
            m.write<4>(arg + position, size + (count == 2 ? Word(m.read<4>(arg)) : 0));
            return 0;
        case 0x10777cc0:
            valid(arg);
            return bad_tell ? UINT32_MAX : Word(m.read<4>(arg + position));
        case 0x107766f0:
            valid(arg);
            m.write<4>(arg + opened, 0);
            m.write<4>(arg + closed, m.read<4>(arg + closed) + 1);
            return close_error ? UINT32_MAX : 0;
        case 0x10775fe0: case 0x10776360: {
            valid(handle);
            const bool write = target == 0x10776360;
            const bool header = size == 4;
            require((header && count == 1) || size == 20, "Invalid history item size");
            const Word length = m.read<4>(handle), cursor = m.read<4>(handle + position);
            if (!header && new_count) m.write<4>(info + 4, *new_count);
            if (header && header_error) return 0;
            const auto available = write ? 0x4000u : length;
            const auto end = std::min<std::uint64_t>({std::uint64_t(size) * count, header ? 4 : limit,
                                                      cursor < available ? available - cursor : 0});
            require(cursor < 0x4000 || !end, "History stream outside the fixture");
            const auto base = handle + data + cursor;
            for (Word i = 0; i < end; ++i) {
                const auto from = write ? arg : base;
                const auto to = write ? base : arg;
                m.write<1>(to + i, m.read<1>(from + i));
            }
            m.write<4>(handle + position, cursor + end);
            if (write && end && cursor + end > length) m.write<4>(handle, cursor + end);
            return !header && result ? *result : Word(end / size);
        }
        case 0x10739890: case 0x10768810: case 0x1077b720: case 0x10769b60:
            return target ^ 0x01234567;
        default: throw std::logic_error("Unexpected history dependency " + hex_address(target));
        }
    }
};
} // namespace cm::checks::commentary::history
