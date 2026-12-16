#include "compat/zipdir/position.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {

void tell() {
    auto state = member(tell_member);
    auto& s = *state;
    guest::Cpu c(s);
    c.set(3, 0);
    suite.compare(s, owner::tell_member);
    c.set(3, handle);
    for (Word format : {3u, 4u, 255u}) {
        c.put8(handle + 28, format);
        for (Word offset : {0u, 1u, 0x12345u, UINT32_MAX}) {
            c.put32(handle + 8, offset);
            auto transfer = [=](State& s, Word target, unsigned n) -> Word {
                require(n == 1 && target == file_tell && guest::Cpu(s).r(3) == stream, "Member tell");
                return offset;
            };
            auto result =
                suite.compare(s, owner::tell_member, {.reply = transfer, .mutation = true, .repeat_unobserved = true});
            require(result->r<4>(12) == (format == 4 ? 0x70008 + offset : offset - 0x70008),
                    "Format-specific position");
        }
    }
    auto changed = suite.compare(s, owner::tell_member, {.reply = [](State& s, Word, unsigned) -> Word {
                                     s.memory.write<4>(handle + 12, 1);
                                     s.memory.write<4>(handle + 36 + 264, 8);
                                     return 19;
                                 }});
    require(changed->r<4>(12) == 11, "Tell follows a changed entry");
    suite.compare(s, owner::tell_member, {.stop_at = 1});
    c.put32(handle + 12, 32);
    for (Word format : {3u, 4u}) {
        c.put8(handle + 28, format);
        suite.compare(s, owner::tell_member, {.reply = reply, .fault = true});
    }
    c.set(3, fixture - 33);
    suite.compare(s, owner::tell_member, {.fault = true});
    c.set(1, stack - 0x1000 + 4);
    suite.compare(s, owner::tell_member, {.fault = true});
    suite.report(tell_member, 30, {file_tell});
}

void seek() {
    auto state = member(seek_member);
    auto& s = *state;
    guest::Cpu c(s);
    c.set(3, 0);
    suite.compare(s, owner::seek_member);
    c.set(3, handle);
    c.put8(handle + 4, 1);
    suite.compare(s, owner::seek_member);
    c.put8(handle + 4, 0);
    c.put32(record + 4, 6);
    c.put32(handle + 16, 1);
    c.put32(handle + 20, 8);
    c.put32(cursor, 89);
    c.put32(available, 101);
    auto transfer = [](State& s, Word target, unsigned) -> Word {
        guest::Cpu live(s);
        if (target == read_member) {
            require(live.r(3) == stack - 0x18 && live.r(4) == 1 && live.r(5) == 1 && live.r(6) == handle &&
                        !live.u32(handle + 20) && !live.u32(handle + 16) && live.u32(cursor) == 89 &&
                        live.u32(available) == 101,
                    "Discard one byte with the existing input window");
            live.put8(live.r(3), live.r(30) + 1);
            return 0;
        }
        require(live.r(3) == stream, "Member seek stream");
        if (target == file_tell) return 0x7000a;
        require(target == file_seek && !live.r(5), "Absolute stream seek");
        return 0x815;
    };
    for (Word format : {3u, 4u}) {
        c.put8(handle + 28, format);
        for (Word origin : {0u, 1u, 2u, 3u, 5u, UINT32_MAX}) {
            for (Word delta : {0u, 1u, 3u, 5u, 6u, 7u, UINT32_MAX, 0xfffffffau, 0x80000000u}) {
                c.set({{4, delta}, {5, origin}});
                auto result = suite.compare(s, owner::seek_member,
                                            {.reply = transfer, .mutation = true, .repeat_unobserved = true});
                if (origin == 0 && delta == 6)
                    require(result->r<4>(12) == UINT32_MAX, "Seek rejects one past the last byte");
                if (origin == 2 && delta == UINT32_MAX)
                    require(result->r<4>(12) == (format == 4 ? 0 : 0x815) && result->memory.read<4>(handle + 8) == 5,
                            "Back one byte from the end");
            }
        }
    }

    c.set({{4, 0}, {5, 1}});
    for (unsigned at : {1u, 2u, 3u, 4u}) suite.compare(s, owner::seek_member, {.reply = transfer, .stop_at = at});
    auto moved = suite.compare(s, owner::seek_member, {.reply = [&](State& s, Word target, unsigned n) -> Word {
                                   if (target == read_member && n == 3) s.memory.write<4>(handle + 8, 4);
                                   return transfer(s, target, n);
                               }});
    require(moved->memory.read<1>(stack - 0x18) == 4, "Discard loop uses the position after each child");
    suite.compare(s, owner::seek_member, {.reply = transfer, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                              if (at == handle + 8 && !e.mutated) {
                                                  e.mutated = true;
                                                  s.memory.write<4>(handle + 12, 1);
                                                  s.memory.write<4>(handle + 36 + 264, 0xf003);
                                              }
                                          }});
    c.put8(handle + 28, 3);
    suite.compare(s, owner::seek_member, {.reply = transfer, .stop_at = 2});
    c.put32(record, 0);
    c.set(5, 4);
    auto zero = suite.compare(s, owner::seek_member, {.reply = transfer});
    require(zero->r<4>(12) == 0x815 && zero->memory.read<4>(handle + 8) == 0,
            "An unknown origin targets absolute zero");

    c.put32(handle + 12, 100);
    for (Word origin : {0u, 1u, 2u, 3u}) {
        c.set(5, origin);
        suite.compare(s, owner::seek_member, {.reply = transfer, .fault = true});
    }
    c.set(3, fixture - 64);
    suite.compare(s, owner::seek_member, {.fault = true});
    c.set(1, stack - 0x1000 + 4);
    suite.compare(s, owner::seek_member, {.fault = true});
    suite.report(seek_member, 92, {file_tell, file_seek, read_member});
}
} // namespace
void check_position() {
    seek();
    tell();
}
} // namespace cm::checks::zip
