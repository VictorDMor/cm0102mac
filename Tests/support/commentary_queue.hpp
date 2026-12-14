#pragma once
#include "commentary_oracle.hpp"
#include "compat/match/commentary_queue.hpp"

namespace cm::checks::commentary::construction {
using namespace event_fixture;
constexpr Word entry = 0x101fef60, fallback = weights - 0x200, audio = fixture + 0x50000;
constexpr Word channel = audio + 0x2c58;
inline auto initial(Word flag, Word selected) {
    auto s = input(entry);
    s->wr<4>(16, flag);
    s->memory.write<4>(toc - 0x529c, fallback);
    s->memory.write<4>(toc - 0x7bb0, audio);
    s->memory.write<2>(channel, selected);
    s->memory.copy_in(queue, std::vector<std::uint8_t>(0x4074, 0x79));
    s->memory.copy_in(fallback, std::vector<std::uint8_t>(0x10c, 0xbb));
    return s;
}

inline Word reply(State& s, Word target, unsigned) {
    if (target == 0x10204d70) {
        require(s.memory.read<4>(fallback + 0x104) == logging + 0x1000 &&
                s.memory.read<4>(fallback + 0x108) == logging + 0x1000 &&
                s.memory.read<1>(fallback + 5) == 0xbb, "Fallback line initialization");
        require(s.memory.read<1>(queue + 0x10) == 0x79, "Channels reset before catalog");
        return 0;
    }
    if (target == 0x10746280) return packet;
    require(target == 0x10742740 && s.r<4>(12) == audio && s.r<4>(24) == packet,
            "Unexpected queue dependency");
    s.memory.write<4>(audio, s.r<4>(16));
    return 0x12345678;
}

inline void channel_spans() {
    // Keep the two mappings on separate pages so each contiguous range
    // can be certified independently, including a short timestamp range.
    constexpr Word base = fixture + 0xabfd4;
    for (unsigned handles : {31u, 32u}) for (unsigned starts : {60u, 64u}) {
        auto ordered = initial(1, 7);
        auto& m = ordered->memory;
        m.map(base + 0x10, handles);
        m.map(base + 0x402c, starts);
        m.copy_in(base + 0x402c, std::vector<std::uint8_t>(starts, 0xab));
        auto direct = clone(*ordered);
        Effects log;
        log.state = ordered.get();
        ordered->memory.date_observer = &log;
        const auto clear = [](State& s) -> std::string {
            guest::Cpu c(s);
            try { match_event::native::detail::reset_channels(c, base); }
            catch (const std::runtime_error& e) { return e.what(); }
            return {};
        };
        const auto expected = clear(*ordered);
        ordered->memory.date_observer = nullptr;
        require(expected.empty() == (handles == 32 && starts == 64) &&
                (expected.empty() || expected.starts_with("Unmapped data access at ")) && clear(*direct) == expected,
                "Incorrect channel boundary");
        Image(*ordered).compare(*direct, "Channel stores including partial faults");
    }
}

inline void cases() {
    using match_event::native::construct_queue;
    channel_spans();
    for (auto flag : {0u, 1u, 128u, 255u, 256u, UINT32_MAX})
        for (auto slot : {0u, 7u, 15u, 0xffffu, 0x8000u, 0x7fffu}) {
            auto s = initial(flag, slot);
            const auto r = compare(*s, construct_queue, {.reply = reply, .mutation = true});
            require(r->r<4>(12) == queue && r->memory.read<1>(queue + 0x4070) == 125 &&
                    r->memory.read<4>(audio) == (std::uint8_t(flag) ? queue + 32 + std::int16_t(slot) : 0),
                    "Default speed or signed sample slot");
            for (unsigned i = 0; i != 16; ++i)
                require(r->memory.read<1>(queue + 16 + i) == 255 && r->memory.read<1>(queue + 32 + i) == 255 &&
                        r->memory.read<4>(queue + 0x402c + 4 * i) == 0, "Incomplete channel reset");
        }
    auto s = initial(1, 2);
    for (unsigned stop = 1; stop <= 3; ++stop)
        compare(*s, construct_queue, {.reply = reply, .stop_at = stop});
    const auto replace_slot = [](State& state, Effects& effects, Word at, unsigned) {
        if (at == fallback + 0x108) {
            effects.mutated = true;
            state.memory.write<2>(channel, 8);
        }
    };
    auto r = compare(*s, construct_queue, {.reply = reply, .change = replace_slot});
    require(r->memory.read<4>(audio) == queue + 40, "Channel changed by catalog service");
    s->memory.write<4>(toc - 0x7bb0, 0);
    compare(*s, construct_queue, {.reply = reply, .fault = true});
    s->memory.write<4>(toc - 0x529c, fixture + 0x90000 - 0x108);
    compare(*s, construct_queue, {.fault = true});
    for (auto size : {0u, 8u, 0x4028u, 0x4070u}) {
        s->wr<4>(12, fixture + 0x90000 - size);
        compare(*s, construct_queue, {.fault = true});
    }
    frame_faults(entry, construct_queue);
}

// Process-local presentation settings. Run last, with no preference file.
inline void speeds() {
    for (auto speed : {0, 20, 55, 90, 125, 150}) {
        initialize_native_match_speed(speed);
        auto s = initial(0, 0);
        auto r = compare(*s, match_event::native::construct_queue, {.reply = reply});
        require(r->memory.read<1>(queue + 0x4070) == unsigned(speed), "Queue ignored presentation preference");
    }
    report(entry, 118, {0x10204d70, 0x10746280, 0x10742740});
}
} // namespace cm::checks::commentary::construction
