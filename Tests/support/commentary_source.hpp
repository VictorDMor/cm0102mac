#pragma once
#include "commentary_oracle.hpp"
#include <algorithm>
#include <array>
#include <charconv>
#include <string_view>

namespace cm::checks::commentary::loading {
using namespace event_fixture;
constexpr Word entry = 0x10204d70;
constexpr Word file = fixture + 0x64000, field = fixture + 0x66000, fallback = weights - 0x200;
constexpr Word directory = logging + 0x1000, flags = fixture + 0x80;
constexpr Word language_table = fixture + 0x65000, playback_table = language_table + 64, history_table = playback_table + 256;
constexpr Word line_heap = fixture + 0x50000, text_heap = fixture + 0x70000;
constexpr Word opened = file + 0x10, language_calls = file + 0x14, notifications = file + 0x18;
constexpr Word reallocations = file + 0x1c, cursor = file + 0x20, exits = file + 0x24;
constexpr Word event_row(int index) { return catalog + std::uint32_t(index) * 20; }

inline void tables(Memory& m) {
    m.write<4>(toc - 0x52b4, language_table);
    m.write<4>(toc - 0x52b8, playback_table);
    m.write<4>(toc - 0x52bc, history_table);
    constexpr std::array<Word, 11> slots{
        0x4fa0, 0x4fa0, 0x4e3c, 0x4e64, 0x4e8c, 0x4eb4, 0x4f7c, 0x4edc, 0x4f04, 0x4f2c, 0x4f54
    };
    for (Word i = 0; i < slots.size(); ++i) m.write<4>(language_table + i * 4, 0x10200000 + slots[i]);
    for (Word i = 0; i < 55; ++i) {
        const bool valid = std::string_view("CDFNOPRTYcdfnoprty").contains(char('C' + i));
        m.write<4>(playback_table + i * 4, valid ? 0x10205dc8 : 0x10205d6c);
        m.write<4>(history_table + i * 4, valid ? 0x102060bc : 0x10206060);
    }
}

inline Word increment(Memory& m, Word address) {
    const Word old = m.read<4>(address);
    m.write<4>(address, old + 1);
    return old;
}
inline std::string value_at(Memory& m, Word address) {
    std::string result;
    for (unsigned i = 0; i < 4096; ++i) {
        const auto ch = m.read<1>(address + i);
        if (!ch) return result;
        result += char(ch);
    }
    throw std::logic_error("Unterminated test catalog field");
}

// The two runs own separate cursors, allocations and diagnostics. Each
// realloc moves the previous lines, including both text pointers.
struct Source {
    std::string data;
    Word first_language = 0, language = 0, previous = 0, loaded = 0;
    bool missing_local = false, missing_default = false, missing_sound = false, check_sound = true;
    bool empty = false, all_missing = false, fail_table = false, fail_text = false;
    bool fail_close = false;
    auto prepare() const {
        auto s = input(entry);
        auto& m = s->memory;
        m.write<4>(toc - 0x529c, fallback);
        m.write<4>(toc - 0x7bb8, field);
        m.write<4>(toc - 0x7410, file + 0x100);
        m.write<1>(toc - 0x3903, loaded);
        m.write<1>(toc - 0x390c, previous);
        m.write<1>(flags, 1);
        m.write<1>(file + 12, empty);
        m.write<4>(cursor, text_heap);
        m.copy_in(catalog, std::vector<std::uint8_t>(677 * 20, 0xab));
        tables(m);
        return s;
    }
    Word operator()(State& s, Word target, unsigned) const {
        auto& m = s.memory;
        const Word arg = s.r<4>(12), second = s.r<4>(16);
        switch (target) {
        case 0x10727880: return increment(m, language_calls) ? language : first_language;
        case 0x101fee90:
            m.write<1>(toc - 0x3903, 0);
            m.write<1>(toc - 0x390c, 255);
            return 0;
        case 0x10746280:
            require(arg == directory + 0xbf || arg == directory + 1, "Catalog path root");
            return second;
        case 0x10739de0:
            require(second == directory + 0xd7, "Catalog open mode");
            increment(m, opened);
            if (arg == directory + 0x151 ? missing_default : missing_local) return 0;
            if (!all_missing) {
                // Isolate the first twelve and final rows. Other rows use
                // a non-null table and a count of zero, with no warnings.
                for (int i = 12; i < 676; ++i) m.write<4>(event_row(i) + 8, fallback);
            }
            return file;
        case 0x10775c10: {
            require(arg == file, "Catalog cursor");
            const auto pos = increment(m, file);
            if (pos < data.size()) return std::uint8_t(data[pos]);
            m.write<1>(file + 12, 1);
            return UINT32_MAX;
        }
        case 0x1077f670: case 0x1077f6a0: {
            require(arg == field, "Catalog field address");
            const auto value = value_at(m, arg);
            std::int32_t parsed = 0;
            std::from_chars(value.data(), value.data() + value.size(), parsed);
            return Word(parsed);
        }
        case 0x107751b0: {
            const Word block = line_heap + 0x1000 * increment(m, reallocations);
            if (fail_table) return 0;
            require(second <= 0x1000 && second >= 0x10c && block < fixture + 0x60000, "Invalid line allocation");
            if (arg) {
                m.copy_in(block, m.copy_out(arg, second - 0x10c));
                m.clear(arg, second - 0x10c);
            }
            return block;
        }
        case 0x10775130: {
            if (fail_text) return 0;
            const Word next = m.read<4>(cursor);
            require(next + arg < fixture + 0x90000 && arg, "Catalog text allocation");
            m.write<4>(cursor, next + arg);
            return next;
        }
        case 0x1077dbd0: return Word(value_at(m, arg).size());
        case 0x1077dbf0:
            m.copy_in(arg, m.copy_out(second, value_at(m, second).size() + 1));
            return arg;
        case 0x1077dda0: return check_sound;
        case 0x10739d60: return !missing_sound;
        case 0x107766f0:
            require(arg == file || (missing_default && !arg), "Wrong catalog close");
            return fail_close ? UINT32_MAX : 0;
        case 0x1076f7d0:
            require(arg == UINT32_MAX, "Wrong catalog termination code");
            increment(m, exits);
            return 0;
        case 0x10769b60:
            increment(m, notifications);
            return 3;
        case 0x10739890: case 0x10768810: case 0x1077b720: case 0x10727890:
            return target ^ 0xabcde300;
        default: throw std::logic_error("Unexpected catalog dependency " + hex_address(target));
        }
    }
};
} // namespace cm::checks::commentary::loading
