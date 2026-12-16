#include "compat/zipdir/write.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {

void blocks() {
    auto state = member(write_member, 3);
    auto& s = *state;
    guest::Cpu c(s);
    c.set(6, 0);
    suite.compare(s, owner::write_member);
    c.set(6, handle);
    for (Word mode : {0u, 2u, 255u}) {
        c.put8(handle + 4, mode);
        suite.compare(s, owner::write_member);
    }
    c.put8(handle + 4, 1);
    c.put32(record + 4, 0xfffffff9);
    for (Word width : {0u, 1u, 42u, 0x80000001u, UINT32_MAX}) {
        for (Word count : {0u, 1u, 4u, 1000u, UINT32_MAX}) {
            c.set({{4, width}, {5, count}});
            auto partial = [=](State& s, Word target, unsigned n) -> Word {
                guest::Cpu live(s);
                require(n == 1 && target == file_write && live.r(3) == data && live.r(4) == width &&
                            live.r(5) == count && live.r(6) == stream,
                        "Plain member write");
                return count / 2;
            };
            auto result =
                suite.compare(s, owner::write_member, {.reply = partial, .mutation = true, .repeat_unobserved = true});
            require(result->r<4>(12) == count / 2 && result->memory.read<4>(handle + 8) == 5 + width * count &&
                        result->memory.read<4>(record + 4) == 0xfffffff9 + width * count,
                    "Advance before the write");
        }
    }
    suite.compare(s, owner::write_member, {.stop_at = 1});
    suite.compare(s, owner::write_member, {.reply = reply, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                               if (at == record + 4 && !e.mutated) {
                                                   e.mutated = true;
                                                   s.memory.write<4>(handle + 8, 0x100);
                                               }
                                           }});
}

void runs() {
    auto state = member(write_member);
    guest::Cpu c(*state);
    constexpr std::uint8_t bytes[]{0x80, 0x81, 0x03, 0x03, 0x03, 0xff, 0xff, 0x80};
    for (unsigned n = 0; n < sizeof(bytes); ++n) c.put8(data + n, bytes[n]);
    auto result = suite.compare(*state, owner::write_member, {.repeat_unobserved = true});
    guest::Cpu end(*result);
    require(end.u32(buffered) == 7 && end.u32(output) == 0x80818183 && end.u16(output + 4) == 0x0382 &&
                end.u8(output + 6) == 0xff && end.u8(handle + 24) == 0x80 && end.u32(handle + 20) == 1,
            "Escape high singletons and keep the final byte pending");
    for (Word count : {0u, 1u, 2u, 3u, 60u, 127u, 128u, 129u, 254u, 255u, 256u, 0x80000000u, UINT32_MAX}) {
        c.set({{3, data + 16}, {5, count}});
        suite.compare(*state, owner::write_member, {.mutation = true, .repeat_unobserved = true});
    }
    c.set(5, 8);
    for (Word alias : {handle + 20, output, output + 1, buffered - 8}) {
        c.set(3, alias);
        suite.compare(*state, owner::write_member, {.repeat_unobserved = true});
    }
}

void boundaries() {
    auto state = member(write_member);
    auto& s = *state;
    guest::Cpu c(s);
    c.set(5, 1);
    auto flush = [](State& s, Word target, unsigned n) -> Word {
        guest::Cpu live(s);
        require(n == 1 && target == file_write && live.r(3) == output && live.r(4) == 1 && live.r(5) >= 200000 &&
                    live.r(6) == stream,
                "Flush a full compressed window");
        live.put8(handle + 24, 0x75);
        live.put8(data, 0x43);
        return 0;
    };
    struct Pending {
        Word count, value, next;
    };
    for (const auto [count, value, next] : {Pending{127, 97, 97},
                                            {126, 97, 97},
                                            {1, 0x80, 0x42},
                                            {1, 0x81, 0x42},
                                            {2, 0x30, 0x41},
                                            {128, 0x41, 0x41},
                                            {UINT32_MAX, 0x21, 0x22},
                                            {UINT32_MAX, 0x22, 0x22},
                                            {0x7fffffff, 0x22, 0x22}}) {
        c.put8(data, next);
        c.put8(handle + 24, value);
        c.put32(handle + 20, count);
        for (Word size : {0u, 199998u, 199999u, 200000u, 200001u, 0x7fffffffu}) {
            c.put32(buffered, size);
            auto result =
                suite.compare(s, owner::write_member, {.reply = flush, .mutation = true, .repeat_unobserved = true});
            if (size == 199999 && count == 127)
                require(result->memory.read<1>(output + 199999) == 0xff && result->memory.read<1>(output) == 0x75 &&
                            result->memory.read<1>(handle + 24) == 0x43 && result->memory.read<4>(buffered) == 1,
                        "Reload both the pending value and the next byte across a flush");
            if ((size == 199999 || size == 200000) && result->memory.read<1>(handle + 24) == 0x43)
                suite.compare(s, owner::write_member, {.stop_at = 1, .repeat_unobserved = true});
        }
    }
    c.put32(buffered, 0);
    c.put32(handle + 20, 2);
    c.put8(data, 0x82);
    suite.compare(s, owner::write_member, {.on_write = [](State& s, Effects& e, Word at, unsigned) {
                      if (at == output && !e.mutated) {
                          e.mutated = true;
                          s.memory.write<1>(handle + 24, 0x88);
                      }
                  }});
}

void write_faults() {
    auto state = member(write_member);
    auto& s = *state;
    guest::Cpu c(s);
    const auto fault = [&] { suite.compare(s, owner::write_member, {.fault = true, .repeat_unobserved = true}); };
    c.set(3, fixture + 0x1ffd);
    fault();
    c.set(3, data);
    c.put32(handle + 20, 2);
    c.put8(handle + 24, 0x81);
    for (Word end : {0x41fu, 0x420u, 0x421u, 0x80000000u}) {
        c.put32(buffered, end);
        fault();
    }
    c.put32(handle + 12, 600);
    fault();
    c.set(6, fixture - 0x23);
    fault();
    c.set(1, stack - 0x1000 + 4);
    fault();
}
} // namespace

void check_write() {
    blocks();
    runs();
    boundaries();
    write_faults();
    suite.report(write_member, 199, {file_write});
}
} // namespace cm::checks::zip
