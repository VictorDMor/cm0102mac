#pragma once
#include "services.hpp"

namespace cm::checks::schedule::stream {
constexpr Word open = 0x10739de0, read = 0x10775fe0, write = 0x10776360, close = 0x107766f0, move = 0x1077fc28;
constexpr Word stream = fixture + 0x2400, bytes = stream + 0x10, position = stream + 4, closes = stream + 8;
constexpr Word size = 144, header = 108, record_header = 40, saved = 148, filename = 45;
constexpr Word before = 0xd3;

inline auto record(Word entry) {
    auto state = input(entry);
    guest::Cpu c(*state);
    c.set({{3, entry == probe ? path : plan}, {4, entry == probe ? buffer : path}});
    c.put32(plan + record_header, 0x200cb);
    c.put8(plan + record_header + 4, 1);
    c.put8(plan + saved, 0);
    c.put8(plan + saved + 1, 0);
    c.put8(running + 1, 1);
    for (Word j = 0; j < size; ++j) {
        c.put8(bytes + j, entry == write_file ? before : 0x35 + 109 * j);
        c.put8(buffer + j, 0xaf);
    }
    if (entry != write_file) {
        c.put32(bytes, 0x200cb);
        c.put8(bytes + 4, 1);
    }
    return state;
}

struct Device {
    Word available = size;
    bool refuse = false;
    Word extra_at = 0xffffffff;
    bool corrupt_on_close = false;
    bool change_on_open = false;

    Word operator()(State& s, Word target, unsigned i) const {
        guest::Cpu c(s);
        const auto destination = c.r(3);
        switch (target) {
        case clear:
            require(!c.r(4) && c.r(5) == header, "probe clears full header");
            for (Word j = 0; j < header; ++j) c.put8(destination + j, 0);
            return destination;
        case open:
            require(destination == path && (c.r(4) == pool + 0x1ae || c.r(4) == pool + 0x1b1), "file mode");
            if (change_on_open) {
                c.put8(plan + 8, 0x51);
                c.put8(plan + record_header + 10, 0x5a);
            }
            return refuse ? 0 : stream;
        case read:
        case write: {
            const auto cursor = c.u32(position);
            require(c.r(6) == stream && cursor <= available && !c.u8(closes), "stream cursor");
            const auto width = c.r(4), count = c.r(5);
            require(width && count && cursor + width * count <= size, "stream request");
            const auto n = std::min(width * count, available - cursor);
            for (Word j = 0; j < n; ++j) {
                const auto file = bytes + cursor + j;
                if (target == read)
                    c.put8(destination + j, c.u8(file));
                else
                    c.put8(file, c.u8(destination + j));
            }
            c.put32(position, cursor + n);
            return n / width + Word(cursor == extra_at);
        }
        case move: {
            require(destination == stack - 0xc0 + 0x38 && c.r(4) == c.r(29) + record_header && c.r(5) == header,
                    "header publication");
            for (Word j = 0; j < header; ++j) c.put8(c.r(4) + j, c.u8(destination + j));
            c.put32(c.sp() + 0x14, c.r(2));
            c.set(2, 0x14253647);
            return 0;
        }
        case close:
            require(destination == stream && !c.u8(closes), "stream closed twice");
            c.put8(closes, 1);
            if (corrupt_on_close) c.put8(buffer + 4, 0xfe);
            return 0xffffffffu; // the close result does not undo a transfer
        case split:
            if (destination != path) break;
            require(!c.r(4) && !c.r(5) && c.r(6) == plan + filename && !c.r(7) && c.u8(closes), "path after close");
            c.put8(c.r(6), 0x77);
            c.put8(c.r(6) + 1, 0);
            return 0;
        default:
            break;
        }
        return dialog(s, target, i);
    }
};
} // namespace cm::checks::schedule::stream
