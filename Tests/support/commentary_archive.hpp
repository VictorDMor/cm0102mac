#pragma once

#include "commentary_files.hpp"
#include "compat/match/commentary_archive.hpp"

namespace cm::checks::commentary::history {
using match_event::native::write_history;
using match_event::native::read_history;

inline auto check(Word entry, const Files& files, unsigned stop = 0) {
    auto initial = files.prepare(entry);
    return compare(*initial, entry == writer ? write_history : read_history,
                   {.reply = files, .stop_at = stop, .mutation = true});
}
inline void rollover_cases() {
    constexpr Header full{serial, 2500}, invalid{serial, 0, 2};
    for (auto category : {0u, 1u, 0x80u, 0x100u, 0xdeadffffu}) {
        for (auto count : {0u, 1u, 2499u, 2500u, 2501u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
            Files files{.a = Header{serial, count}, .b = Header{serial + 1}, .category = category};
            auto result = check(writer, files);
            auto& m = result->memory;
            const bool use_first = std::int32_t(count) < 2500;
            const auto slot = use_first ? first : second;
            require(result->r<4>(12) == 1 && m.read<4>(info) == 12 && m.read<4>(info + 4) == 3 &&
                    m.read<4>(info + 8) == serial + !use_first && m.read<1>(info + 12) == std::uint8_t(category) &&
                    m.read<4>(slot + data + 8) == (use_first ? Word(count + 1) : 7u) &&
                    m.read<4>(first + closed) == 1 && m.read<4>(second + closed) == !use_first &&
                    m.copy_out(slot + data + 12, 60) == m.copy_out(packets, 60), "History capacity or metadata");
        }
    }
    for (auto x : {0u, 1u, 0xffffffffu, 0x7fffffffu, 0x80000000u})
        for (auto y : {0u, 1u, 0xffffffffu, 0x7fffffffu, 0x80000000u}) {
            Files files{.a = Header{x, 2500}, .b = Header{y, 2501}};
            auto result = check(writer, files);
            auto& m = result->memory;
            const bool take_first = x == UINT32_MAX || (y != UINT32_MAX && std::int32_t(x) <= std::int32_t(y));
            const auto slot = take_first ? first : second;
            require(m.read<4>(slot + created) == 1 && m.read<4>(slot) == 72 &&
                    m.read<4>(slot + data) == 1 && m.read<4>(slot + data + 4) == 0x80000000 &&
                    m.read<4>(slot + data + 8) == 1 && m.read<4>(info + 8) == 0x80000000 &&
                    m.read<4>(manager + 0x118) == 0x80000000 && m.read<4>(slot + closed) == 2,
                    "History serial rollover");
        }
    for (Files files : {Files{.a = {}, .b = {}}, Files{.a = {}, .b = full}, Files{.a = full, .b = {}},
                        Files{.a = {}, .b = Header{}}, Files{.a = full, .b = full, .header_error = true},
                        Files{.a = {}, .b = {}, .header_error = true}, Files{.a = {}, .b = {}, .seek_error = true},
                        Files{.a = full, .b = full, .close_error = true}, Files{.bad_tell = true},
                        Files{.a = Header{serial, 1, 1, 7}}, Files{.a = Header{serial, 1, 1, 11}},
                        Files{.a = full, .b = Header{serial, 0, 1, 0}}})
        check(writer, files);
    for (Files files : {Files{.a = invalid}, Files{.a = full, .b = invalid},
                        Files{.a = full, .b = full, .create_error = true}}) {
        auto result = check(writer, files);
        require(!result->r<4>(12) && !result->memory.read<1>(failure) &&
                !result->memory.read<4>(first + opened) && !result->memory.read<4>(second + opened),
                "Writer did not close on invalid header");
    }
    for (auto stop : {1u, 3u, 4u, 6u, 7u, 8u, 11u, 13u, 14u, 15u, 16u, 17u, 19u, 21u, 22u, 23u, 24u, 25u})
        check(writer, {.a = full, .b = full}, stop);
    for (unsigned stop = 7; stop <= 11; ++stop) check(writer, {.a = invalid}, stop);
}

inline void packet_cases() {
    for (Word count : {0u, 1u, 3u, 0x7fffu, 0x8000u, 0xffffu})
        for (Word limit : {0u, 1u, 19u, 20u, 39u, 40u, 60u}) {
            auto result = check(writer, {.requested = count, .limit = limit});
            auto& m = result->memory;
            const auto stored = std::uint32_t(std::int16_t(count));
            const auto bytes = std::min<std::uint64_t>(std::uint64_t(stored) * 20, limit);
            require(m.read<4>(info + 4) == stored && m.read<4>(first) == 12 + bytes &&
                    m.read<4>(first + data + 8) == 7 && result->r<4>(12) == (bytes >= 20),
                    "History short packet write or failed count update");
        }
    for (Word bytes : {0u, 1u, 2u, 3u, 4u, 7u, 8u, 11u, 12u, 31u, 32u, 51u, 52u, 72u}) {
        for (Word category : {0u, 1u, 255u}) {
            Files files{.a = Header{serial, 6, 1, bytes}, .category = category};
            auto result = check(reader, files);
            auto& m = result->memory;
            require(result->r<4>(12) == (bytes >= 32), "Unexpected short history read");
            if (bytes >= 8) {
                require(m.read<2>(quantity) == 3 && m.read<4>(first + closed) == 1 &&
                        m.copy_out(packets, bytes > 12 ? bytes - 12 : 0) ==
                        m.copy_out(first + data + 12, bytes > 12 ? bytes - 12 : 0), "Short read lost count or bytes");
            }
        }
    }
    for (auto value : {0u, 1u, 0x80000000u, UINT32_MAX}) {
        for (auto entry : {writer, reader}) {
            auto result = check(entry, {.a = Header{serial, 6, 1, 72}, .result = value});
            require(result->r<4>(12) == (value != 0), "Nonzero item result");
        }
        auto changed = check(reader, {.a = Header{serial, 6, 1, 72}, .requested = value, .new_count = value + 3});
        require(changed->memory.read<2>(quantity) == std::uint16_t(value + 3), "Reader cached metadata");
    }
}
inline void lookup_cases() {
    constexpr Header good{serial, 1, 1, 72}, invalid{serial, 0, 0}, mismatch{serial + 1};
    for (Files files : {Files{.a = {}, .b = good}, Files{.a = {}, .b = {}}, Files{.a = mismatch, .b = good},
                        Files{.a = mismatch, .b = mismatch}, Files{.a = mismatch, .b = {}},
                        Files{.a = good, .seek_error = true}, Files{.a = good, .close_error = true},
                        Files{.a = good, .offset = UINT32_MAX}, Files{.a = good, .header_error = true}})
        check(reader, files);
    for (Files files : {Files{.a = invalid}, Files{.a = mismatch, .b = invalid}}) {
        auto result = check(reader, files);
        require(!result->r<4>(12) && !result->memory.read<1>(failure) &&
                result->memory.read<4>((files.b ? second : first) + opened) == 1,
                "Invalid history reads leave the failing handle open");
    }
    for (unsigned stop = 1; stop <= 12; ++stop) check(reader, {.a = mismatch, .b = good}, stop);
    for (unsigned stop = 5; stop <= 8; ++stop) check(reader, {.a = invalid}, stop);
}

inline void live_records() {
    // Read back both the first and the appended payload from the image
    // produced by the comparison, with a short second record.
    Files files{.a = {}, .b = {}};
    auto state = check(writer, files);
    auto& m = state->memory;
    const auto original = m.copy_out(packets, 60);
    m.copy_in(info + 0x20, m.copy_out(info, 16));
    m.write<1>(packets, 0xf4);
    state->pc = writer;
    state->wr<4>(12, queue);
    state->wr<4>(16, info);
    state->wr<4>(20, files.category);
    state->wr<4>(4128, return_sentinel);
    files.limit = 31;
    auto second_write = compare(*state, write_history, {.reply = files});
    require(second_write->memory.read<4>(first) == 103 && second_write->memory.read<4>(info) == 72 &&
            second_write->memory.read<4>(first + data + 8) == 2, "Short append changed the offset or count");
    files.limit = UINT32_MAX;
    for (auto which : {info, info + 0x20}) {
        auto& s = *second_write;
        s.memory.clear(packets, 60);
        s.pc = reader;
        s.wr<4>(12, queue);
        s.wr<4>(16, which);
        s.wr<4>(4128, return_sentinel);
        auto read = compare(s, read_history, {.reply = files});
        auto expected = original;
        if (which == info) {
            expected[0] = 0xf4;
            std::fill(expected.begin() + 31, expected.end(), 0);
        }
        require(read->r<4>(12) == 1 && read->memory.copy_out(packets, 60) == expected &&
                read->memory.read<2>(quantity) == 3, "History packet round trip");
    }
    auto writer_state = Files{}.prepare(writer);
    auto write = compare(*writer_state, write_history, {.reply = Files{},
        .change = [](State& s, Effects& effects, Word at, unsigned) {
            // The serial is read between the two quantity loads.
            if (!effects.mutated && at == stack - 0xf0 + 0x40) {
                s.memory.write<2>(quantity, 1);
                effects.mutated = true;
            }
        }});
    require(write->memory.read<4>(info + 4) == 3 && write->memory.read<4>(first) == 32,
            "Writer reused the descriptor count");
    Files ready{.a = Header{serial, 1, 1, 72}};
    auto reader_state = ready.prepare(reader);
    auto read = compare(*reader_state, read_history, {.reply = ready,
        .change = [](State& s, Effects& effects, Word at, unsigned) {
            if (!effects.mutated && at == first + data + 12) {
                s.memory.write<4>(info + 4, 0x80007ffe);
                effects.mutated = true;
            }
        }});
    require(read->memory.read<2>(quantity) == 0x7ffe, "History count was not reloaded after reading");
    for (auto entry : {writer, reader}) {
        auto s = ready.prepare(entry);
        auto rewrite = entry == writer ? write_history : read_history;
        s->wr<4>(12, 0xfffe0000);
        compare(*s, rewrite, {.reply = ready, .fault = true});
    }
    auto broken = files.prepare(writer);
    broken->memory.write<4>(manager, 0xffff0000);
    compare(*broken, write_history, {.reply = files, .fault = true});
    auto partial = ready.prepare(writer);
    partial->wr<4>(16, fixture + 0x90000 - 12);
    auto failed = compare(*partial, write_history, {.reply = ready, .fault = true});
    require(failed->memory.read<4>(fixture + 0x90000 - 12) == 72, "Lost metadata prefix on category fault");
}

inline void archive_cases() {
    rollover_cases();
    packet_cases();
    lookup_cases();
    live_records();
    for (auto entry : {writer, reader}) {
        auto rewrite = entry == writer ? write_history : read_history;
        auto s = Files{}.prepare(entry);
        s->wr<4>(16, 0);
        compare(*s, rewrite);
        s->wr<4>(16, 0xffff0000);
        compare(*s, rewrite, {.reply = Files{}, .fault = true});
        frame_faults(entry, rewrite);
    }
    report(writer, 260, {0x10746280, 0x10739de0, 0x10777f10, 0x10775fe0, 0x10739890, 0x10768810,
                         0x1077b720, 0x10769b60, 0x107766f0, 0x10776360, 0x10777cc0});
    report(reader, 148, {0x10746280, 0x10739de0, 0x10777f10, 0x10775fe0, 0x10739890, 0x10768810,
                         0x1077b720, 0x10769b60, 0x107766f0});
}
} // namespace cm::checks::commentary::history
