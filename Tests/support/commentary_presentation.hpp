#pragma once
#include "commentary_text_cases.hpp"

namespace cm::checks::commentary::expansion {

inline void presentation() {
    const auto clip = [](std::string_view message, int width, unsigned brief = 0) {
        auto s = prepare(true, message);
        s->wr<4>(32, width);
        s->wr<4>(36, brief);
        s->memory.write<1>(catalog + 3, 1);
        auto actual = check(*s);
        return contents(actual->memory, buffer);
    };
    require(clip("City hold on", 112) == "City hold on", "Exact width was clipped");
    require(clip("City hold on", 56) == "City...", "Missing word boundary");
    require(clip("City hold on", 55) == "..." && clip("City", 0) == "...", "Narrow caption");
    require(clip("City hold on", 56, 1) == "Ci" && clip("City", -1, 128).empty(), "Brief caption");
    for (auto width : {-1, 16, 17, 24, 25, 32, 39, 40, 41, 47, 48, 63, 80, 90, 111, 113, 65535})
        clip(" a b   c d e", width);
    auto s = prepare(true, "City hold on");
    s->wr<4>(32, 56);
    const auto output = check(*s, {}, [](State& state, Effects& log, Word at, unsigned size) {
        if (at == line_buffer + 4 && size == 1 && state.r<4>(12) == line_buffer - 1 && !log.mutated) {
            log.mutated = true;
            state.memory.write<1>(at, 'x');
        }
    });
    require(contents(output->memory, buffer) == "Cityx...", "Missed changed word boundary " + contents(output->memory, buffer));
}

inline void sound() {
    for (const bool playing : {false, true}) {
        auto s = prepare(true, "Test");
        s->memory.write<1>(queue + 0x23, 5);
        auto actual = check(*s, {.playing = playing});
        require(actual->memory.read<1>(queue + 0x23) == (playing ? 5 : 8), "Wrong channel release");
    }
    for (const auto mode : {0, 1, 2, 3, 128, 255}) for (const auto local : {0, 1, 128}) {
        auto s = prepare(true, "<P1>");
        auto& m = s->memory;
        m.write<1>(catalog + 5, mode);
        m.write<1>(catalog + 6, local);
        m.write<1>(weights + 4, 'a');
        auto actual = check(*s);
        const auto handle = local ? queue + 0x13 : toc - 0x3904;
        require(actual->memory.read<4>(toc - 0x3908) == handle && actual->memory.read<1>(handle) == 8,
                "Sample handle");
    }
    for (const auto speed : {0, 20, 55, 90, 100, 101, 125, 150, 255}) {
        for (const auto pace : {-32768, -711, -1, 0, 711, 32767}) {
            auto s = prepare(true, "quiet");
            auto& m = s->memory;
            m.write<1>(catalog + 1, 1);
            m.write<1>(weights + 4, 's');
            m.write<2>(weights + 2, pace);
            m.write<1>(queue + 0x4070, speed);
            m.write<1>(packet + 16, 128);
            const auto actual = check(*s);
            const int cadence = native_match_speed_enabled() && !speed ? 20 : speed;
            require(actual->memory.read<4>(queue + 0x4038) == 0xfffffeda, "Missing sound timestamp");
            require(actual->memory.read<4>(queue + 0x406c) == Word(std::int16_t(cadence * pace / 100)),
                    "Wrong presentation time");
            require(bool(actual->memory.read<4>(toc - 0x3908)) == (speed >= 101), "Wrong sample speed gate");
        }
    }
    for (unsigned code : {0u, 7999u, 8000u, 8676u, 8677u, 0x8000u | 8677u}) {
        auto s = prepare(true, "empty");
        s->memory.write<2>(packet, code);
        s->memory.write<1>(catalog + 1, 1);
        s->memory.write<4>(catalog + 8, 0);
        auto actual = check(*s);
        require(actual->memory.read<4>(queue + 0x406c) == (code == 8676 ? 888u : 0u), "Empty event pace");
    }
    auto s = prepare(true, "sound");
    s->memory.write<1>(catalog + 6, 1);
    s->memory.write<1>(weights + 4, 's');
    const auto wrap = [](State& state, Effects& log, Word at, unsigned size) {
        if (at == toc - 0x3908 && size == 4) {
            state.wr<4>(23 * 4, log.mutated ? queue : Word(-0x13));
            log.mutated = true;
        }
    };
    auto actual = compare(*s, expander(true), {.reply = ReplyText{}, .on_write = wrap});
    require(!actual->memory.read<4>(toc - 0x3908), "Null local handle was used");
}

} // namespace cm::checks::commentary::expansion
