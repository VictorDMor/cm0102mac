#include "compat/zipdir/close.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {
inline constexpr Word cell = fixture + 0x93;

void prepare(guest::Cpu& c) {
    c.set(3, cell);
    c.put32(cell, handle);
    c.put8(handle + 4, 1);
    c.put32(buffered, 8);
    c.put32(handle + 20, 2);
    c.put8(handle + 24, 0x73);
}

void shutdown() {
    auto state = member(close_member);
    auto& s = *state;
    guest::Cpu c(s);
    c.set(3, cell);
    suite.compare(s, owner::close_member);
    prepare(c);
    for (Word format : {3u, 4u})
        for (Word mode : {0u, 1u, 2u})
            for (Word n : {0u, 1u, 2u, 127u, UINT32_MAX}) {
                c.put8(handle + 28, format);
                c.put8(handle + 4, mode);
                c.put32(handle + 20, n);
                for (Word value : {128u, 129u}) {
                    c.put8(handle + 24, value);
                    for (Word size : {0u, 1u, UINT32_MAX}) {
                        c.put32(buffered, size);
                        c.put32(cursor, 9);
                        c.put32(available, 13);
                        auto result = suite.compare(s, owner::close_member,
                                                    {.reply = reply, .mutation = true, .repeat_unobserved = true});
                        guest::Cpu live(*result);
                        require(!live.u32(cell) && !live.u32(handle), "Release the stream and clear its owner");
                        if (mode != 1) require(!live.u32(cursor) && !live.u32(available), "Clear the read window");
                    }
                }
            }
    prepare(c);
    auto transfer = [](State& s, Word target, unsigned n) -> Word {
        guest::Cpu live(s);
        constexpr Word expected[]{file_write, file_write, file_write, file_seek, write_directory, file_close, release};
        require(n <= 7 && target == expected[n - 1], "Complete shutdown after short writes");
        if (target == file_write) {
            require(live.r(4) == 1 && live.r(6) == stream && live.r(5) == (n == 1 ? 8u : 1u),
                    "Buffered and pending writes");
            if (n == 1) require(live.r(3) == output, "Write buffer first");
            if (n == 2) {
                require(live.r(3) == stack - 0x18 && live.u8(live.r(3)) == 0x82, "Write marker from stack");
                live.put8(handle + 24, 0x42);
            }
            if (n == 3) require(live.r(3) == handle + 24 && live.u8(live.r(3)) == 0x42, "Read pending byte again");
        }
        if (target == file_seek) require(live.r(3) == stream && !live.r(4) && !live.r(5), "Rewind before directory");
        if (target == write_directory) require(live.r(3) == handle + 28 && live.r(4) == stream, "Publish directory");
        if (target == release) require(!live.u32(handle) && live.u32(cell) == handle, "Clear stream before release");
        return 0;
    };
    suite.compare(s, owner::close_member, {.reply = transfer, .repeat_unobserved = true});
    for (unsigned at = 1; at <= 7; ++at) suite.compare(s, owner::close_member, {.reply = transfer, .stop_at = at});
    c.put32(handle + 20, 1);
    suite.compare(s, owner::close_member, {.reply = reply, .stop_at = 2});
    c.put32(record + 4, 0);
    auto empty = suite.compare(s, owner::close_member, {.reply = [](State&, Word target, unsigned n) -> Word {
                                   require(n <= 3 && target == (n == 1   ? file_write
                                                                : n == 2 ? file_close
                                                                         : release),
                                           "Empty entry skips directory");
                                   return 0;
                               }});
    require(!empty->memory.read<4>(cell), "Clear an empty writer");
}

void redirected() {
    auto state = member(close_member);
    auto& s = *state;
    guest::Cpu c(s);
    prepare(c);
    for (unsigned when : {1u, 2u, 3u, 4u, 5u, 6u, 7u}) {
        auto swap = [=](State& s, Word, unsigned n) -> Word {
            if (n == when) s.memory.write<4>(cell, handle + 4);
            return 1;
        };
        auto result = suite.compare(s, owner::close_member, {.reply = swap, .repeat_unobserved = true});
        require(!result->memory.read<4>(cell), "Clear the original owner cell");
    }
    c.put8(handle + 4, 0);
    c.put32(buffered, 73);
    const auto changed =
        suite.compare(s, owner::close_member, {.reply = reply, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                                   if (at == available && !e.mutated) {
                                                       e.mutated = true;
                                                       s.memory.write<4>(cell, handle + 4);
                                                   }
                                               }});
    require(!changed->memory.read<4>(buffered), "Read the cell before clearing the cursor");
}

void close_faults() {
    auto state = member(close_member);
    auto& s = *state;
    guest::Cpu c(s);
    prepare(c);
    for (unsigned when : {1u, 2u, 3u, 4u, 5u, 6u})
        suite.compare(s, owner::close_member,
                      {.reply = [=](State& s, Word, unsigned n) -> Word {
                           if (n == when) s.memory.write<4>(cell, fixture - 0x100);
                           return 0;
                       },
                       .fault = true,
                       .repeat_unobserved = true});
    c.put32(handle + 12, 512);
    suite.compare(s, owner::close_member, {.reply = reply, .fault = true});
    c.set(3, fixture - 1);
    suite.compare(s, owner::close_member, {.fault = true});
    c.set(1, stack - 0x1000 + 8);
    suite.compare(s, owner::close_member, {.fault = true});
}
} // namespace

void check_close() {
    shutdown();
    redirected();
    close_faults();
    suite.report(close_member, 96, {file_write, file_seek, write_directory, file_close, release});
}
} // namespace cm::checks::zip
