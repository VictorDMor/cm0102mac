#include "compat/zipdir/read.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {

void bounds() {
    auto state = member(read_member, 3);
    auto& s = *state;
    guest::Cpu c(s);
    c.set(6, 0);
    suite.compare(s, owner::read_member);
    c.set(6, handle);
    c.put8(handle + 4, 255);
    suite.compare(s, owner::read_member);
    c.put8(handle + 4, 0);

    c.put32(record + 4, 17);
    for (Word position : {0u, 5u, 7u, 14u, 17u, 18u, 0xfffffffdu}) {
        c.put32(handle + 8, position);
        for (Word width : {1u, 4u, 16u, 0xfffffffdu, 0x80000000u}) {
            c.set({{4, width}, {5, 3}});
            auto transfer = [width](State& s, Word target, unsigned n) -> Word {
                guest::Cpu live(s);
                require(n == 1 && target == file_read && live.r(3) == data && live.r(4) == width && live.r(6) == stream,
                        "Plain member read");
                return live.r(5) ? live.r(5) - 1 : 0;
            };
            const auto result =
                suite.compare(s, owner::read_member, {.reply = transfer, .mutation = true, .repeat_unobserved = true});
            if (position == 7 && width == 4)
                require(result->memory.read<4>(handle + 8) == 15 && result->r<4>(12) == 1,
                        "Advance two whole items even on a short read");
        }
    }
    c.set({{4, 1}, {5, 3}});
    c.put32(handle + 8, 2);
    suite.compare(s, owner::read_member, {.stop_at = 1});
    auto result =
        suite.compare(s, owner::read_member, {.reply = reply, .change = [](State& s, Effects& e, Word at, unsigned) {
                                                  if (at == handle + 8 && !e.mutated) {
                                                      e.mutated = true;
                                                      s.memory.write<4>(at, 9);
                                                  }
                                              }});
    require(result->memory.read<4>(handle + 8) == 12, "Read a live position again before advancing");
    for (Word format : {3u, 4u}) {
        c.put8(handle + 28, format);
        c.set(4, 0);
        suite.compare(s, owner::read_member, {.zero_divisor = true, .repeat_unobserved = true});
        // A signed comparison may clip a zero-width request to a positive
        // length after wraparound. The failed divide exposes the last token.
        c.put32(handle + 8, 0x7ffffff7);
        c.put32(record + 4, 0x80000000);
        c.put32(available, 16);
        for (Word first : {0x41322a29u, 0x89341234u, 0x8a77ffffu}) {
            c.put32(window, first);
            suite.compare(s, owner::read_member, {.zero_divisor = true, .repeat_unobserved = true});
        }
        c.put32(handle + 8, 2);
        c.put32(record + 4, 17);
        c.set({{4, 1}, {5, 0}});
        suite.compare(s, owner::read_member, {.reply = reply});
    }
}

void runs() {
    auto state = member(read_member);
    auto& s = *state;
    guest::Cpu c(s);
    constexpr std::uint8_t encoded[]{0x80, 3, 0x81, 0xa4, 0x84, 0x77, 1, 2, 0x82, 0x90, 0xff, 0x12, 7, 8};
    for (unsigned n = 0; n < sizeof(encoded); ++n) c.put8(window + 3 + n, encoded[n]);
    c.put32(available, 3 + sizeof(encoded));
    c.put32(cursor, 3);
    c.put8(handle + 24, 0x53);
    for (Word pending : {0u, 1u, 4u, 7u, UINT32_MAX}) {
        c.put32(handle + 20, pending);
        c.put32(handle + 16, pending == 4 ? 2 : 0);
        for (Word bytes : {1u, 2u, 3u, 4u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 65u, 137u, 138u, 140u}) {
            c.set(5, bytes);
            auto result = suite.compare(s, owner::read_member, {.mutation = true, .repeat_unobserved = true});
            if (pending == 0 && bytes == 7)
                require(result->memory.read<1>(data) == 0x80 && result->memory.read<1>(data + 2) == 0xa4 &&
                            result->memory.read<4>(data + 3) == 0x77777777 &&
                            result->memory.read<4>(handle + 16) == 4 && result->memory.read<4>(handle + 20) == 4,
                        "Retain a finished run on an exact boundary");
        }
    }
    c.put32(handle + 20, 0);
    c.set({{4, 4}, {5, 4}});
    c.put32(record + 4, 11);
    auto result = suite.compare(s, owner::read_member, {.repeat_unobserved = true});
    require(result->r<4>(12) == 1 && result->memory.read<4>(handle + 8) == 11 &&
                result->memory.read<1>(data + 5) == 0x77,
            "Consume even a partial compressed item");
    c.set({{4, 1}, {5, 6}});
    for (Word alias : {window + 4, handle + 24, handle + 8, cursor - 8, cursor - 4}) {
        c.set(3, alias);
        suite.compare(s, owner::read_member, {.repeat_unobserved = true});
    }
}

void extraction_buffer() {
    auto state = member(read_member);
    auto& s = *state;
    guest::Cpu c(s);
    c.put32(window, 0x80ff5262);
    c.put32(available, 4);
    for (Word count : {4u, 6u, 15u, 16u}) {
        for (Word destination : {output, output + 7, cursor - count}) {
            c.set({{3, destination}, {5, count}});
            auto result = suite.compare(s, owner::read_member, {.repeat_unobserved = true});
            require(result->memory.read<1>(destination) == 0x80 &&
                        result->memory.read<1>(destination + count - 1) == 0x52 &&
                        result->memory.read<4>(handle + 16) == count - 1 &&
                        result->memory.read<4>(handle + 20) == 127 && result->memory.read<4>(cursor) == 3,
                    "Extraction into the same member preserves live run state");
        }
    }
    c.set({{3, output + 0x41b}, {5, 7}});
    suite.compare(s, owner::read_member, {.fault = true, .repeat_unobserved = true});
}

void refill() {
    auto state = member(read_member);
    auto& s = *state;
    guest::Cpu c(s);
    auto transfer = [](State& s, Word target, unsigned n) -> Word {
        guest::Cpu live(s);
        require(target == file_read && live.r(3) == window && live.r(4) == 1 && live.r(5) == 200000 &&
                    live.r(6) == stream,
                "Refill a compressed window");
        if (n == 1) {
            live.put32(window, 0x01020384);
            return 4;
        }
        live.put32(window, 0x81808001);
        return 4;
    };
    for (Word count : {4u, 7u, 8u, 9u, 10u, 11u, 17u}) {
        c.set(5, count);
        suite.compare(s, owner::read_member, {.reply = transfer, .mutation = true, .repeat_unobserved = true});
    }
    // The stream and extraction buffers share an owner. Complete a run,
    // consume literals, then cross a second refill inside that same member.
    c.set(3, output);
    suite.compare(s, owner::read_member, {.reply = transfer, .repeat_unobserved = true});
    c.set(3, data);
    for (unsigned at : {1u, 2u, 3u})
        suite.compare(s, owner::read_member, {.reply = transfer, .stop_at = at, .repeat_unobserved = true});
    c.put8(window, 0x80);
    auto empty = [](State&, Word, unsigned) -> Word { return 0; };
    auto result = suite.compare(s, owner::read_member, {.reply = empty, .repeat_unobserved = true});
    require(result->memory.read<1>(data + 16) == 0x80 && result->memory.read<4>(cursor) == 1,
            "Reuse first byte on EOF");
    c.put32(available, 1);
    c.put8(window, 0x84);
    c.set(5, 4);
    suite.compare(s, owner::read_member, {.reply = empty, .repeat_unobserved = true});
    suite.compare(s, owner::read_member, {.reply = transfer, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                              if (at == handle + 20 && !e.mutated) {
                                                  e.mutated = true;
                                                  s.memory.write<1>(window, 0x77);
                                              }
                                          }});
}

void unusual_windows() {
    // The scalar code forms each effective address at guest word width.
    // In particular the handle and its buffers can straddle address zero.
    constexpr Word top = 0xfffe0003u;
    constexpr Word input_at = top + 0x40764u, cursor_at = top + 0xa21e4u;
    auto state = member(read_member);
    auto& s = *state;
    guest::Cpu c(s);
    s.memory.map(top, 0x100);
    s.memory.map(input_at, 4);
    s.memory.map(cursor_at, 12);
    c.set(6, top);
    c.put8(top + 28, 4);
    c.put32(top + 40, 8);
    c.put32(input_at, 0x41428723);
    c.put32(cursor_at + 8, 4);
    suite.compare(s, owner::read_member, {.repeat_unobserved = true});

    c.set(6, handle);
    c.put32(window, 0x88023f41);
    c.put32(available, 200001);
    suite.compare(s, owner::read_member, {.repeat_unobserved = true});

    s.memory.map(0xfffffffcu, 4);
    s.memory.map(0, 4);
    c.set(3, 0xfffffffcu);
    c.put32(available, 4);
    const auto result = suite.compare(s, owner::read_member, {.repeat_unobserved = true});
    require(result->memory.read<4>(0xfffffffcu) == 0x02020202 && result->memory.read<4>(0) == 0x02020202,
            "A destination crossing address zero still advances one byte at a time");
}

void read_faults() {
    auto state = member(read_member);
    auto& s = *state;
    guest::Cpu c(s);
    c.put32(available, 8);
    const auto fault = [&] { suite.compare(s, owner::read_member, {.fault = true, .repeat_unobserved = true}); };
    c.set(3, fixture + 0x1ffc);
    fault();
    c.put32(window, 0x86013203);
    fault();
    c.set(3, data);
    c.put32(cursor, 0x41f);
    c.put32(available, 0x420 + 1);
    c.put8(window + 0x41f, 0x81);
    fault();
    c.put8(window + 0x41f, 1);
    fault();
    c.put32(handle + 12, 200);
    fault();
    c.set(6, fixture - 128);
    fault();
    c.set(1, stack - 0x1000 + 12);
    fault();
}
} // namespace

void check_read() {
    bounds();
    runs();
    extraction_buffer();
    refill();
    unusual_windows();
    read_faults();
    suite.report(read_member, 143, {file_read});
}
} // namespace cm::checks::zip
