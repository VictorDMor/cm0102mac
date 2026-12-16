#pragma once
#include "support/isolated_oracle.hpp"
#include "compat/zipdir/call.hpp"

namespace cm::aot {
bool zipdir_reference(State&, std::uint32_t root, bool first);
}
namespace cm::checks::zip {
using namespace cm::checks::isolated;
namespace owner = cm::aot::zipdir;
inline Suite<zipdir_reference> suite("ZIPDIR");
inline constexpr Word directory = fixture + 0x183, stream = fixture + 0x811;
inline constexpr Word file_read = 0x10775fe0, file_write = 0x10776360;
inline constexpr Word open_member = 0x107475b0, close_member = 0x10747900;
inline constexpr Word read_member = 0x10747a80, write_member = 0x10747cc0;
inline constexpr Word seek_member = 0x10747fe0, tell_member = 0x10748150;
inline constexpr Word archive_kind = 0x107481d0, list_names = 0x10748300;
inline constexpr Word unpack = 0x10748460, pack = 0x107485f0, total_size = 0x10748810, matches = 0x10748960;
inline constexpr Word file_open = 0x10739de0, make_path = 0x10739b40;
inline constexpr Word split = 0x10739890, context = 0x10768810, message = 0x1077b720, dialog = 0x10769b60;
inline constexpr Word equal = 0x1077dc90, copy_name = 0x1077dbf0;
inline constexpr Word strings = fixture + 0x421, errors = fixture + 0x540, assertion = fixture + 0x609;
inline constexpr Word running = fixture + 0x729, path = fixture + 0x932, name = fixture + 0xaaa;
inline constexpr Word allocate = 0x10773520, release = 0x107735a0;
inline constexpr Word file_seek = 0x10777f10, file_tell = 0x10777cc0, file_close = 0x107766f0;
inline constexpr Word read_directory = 0x10748ab0, write_directory = 0x10748b80;

inline auto input(Word entry) {
    auto state = std::make_unique<State>();
    auto& s = *state;
    s.pc = entry;
    s.registers.fill(0xa5);
    s.unique.fill(0xb7);
    s.budget = 1'000'000;
    s.memory.map(fixture, 0x2000);
    s.memory.map(stack - 0x1000, 0x1800);
    s.memory.map(toc - 0x8000, 0x9000);
    guest::Cpu c(s);
    for (unsigned i = 0; i < 32; ++i) s.wr<1>(1280 + i, 0);
    c.set({{1, stack}, {2, toc}, {3, directory}, {4, stream}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x7bb8, errors);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x7ba8, assertion);
    c.put32(toc - 0x3e30, strings);
    c.put8(running, 1);
    return state;
}

inline constexpr auto reply = [](State&, Word, unsigned n) -> Word { return 0x8300 + 13 * n; };

// Keep these offsets independent of the production layout. The archive is
// unaligned and sparse, with holes after the short windows used by the tests.
inline constexpr Word handle = fixture + 0x10003, data = fixture + 0x1029;
inline constexpr Word window = handle + 0x40764, output = handle + 0x714a4;
inline constexpr Word cursor = handle + 0xa21e4, buffered = cursor + 4, available = cursor + 8;
inline constexpr Word record = handle + 36 + 2 * 264;
inline auto member(Word entry, Word format = 4) {
    auto state = input(entry);
    auto& mem = state->memory;
    mem.map(handle, 0x1000);
    mem.map(window, 0x420);
    mem.map(output, 0x420);
    mem.map(cursor - 16, 28);
    guest::Cpu c(*state);
    c.set({{3, data}, {4, 1}, {5, 8}, {6, handle}});
    c.put32(handle, stream);
    c.put8(handle + 4, entry == write_member);
    c.put32(handle + 8, 5);
    c.put32(handle + 12, 2);
    c.put8(handle + 28, format);
    c.put32(handle + 32, 3);
    c.put32(record, 0x70008);
    c.put32(record + 4, 0x2789);
    return state;
}

void check_directory();
void check_read();
void check_write();
void check_position();
void check_close();
void check_open();
void check_catalog();
void check_names();
void check_transfer();
} // namespace cm::checks::zip
