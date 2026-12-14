#pragma once
#include "commentary_input.hpp"
#include "compat/match/commentary_mentions.hpp"
#include "compat/match/commentary_player.hpp"

namespace cm::checks::commentary {
using namespace event_fixture;
namespace native = cm::aot::match_event::native;

inline void width_cases() {
    const auto measure = [](State& state, Word target, unsigned) -> Word {
        require(target == 0x1076d1e0, "Unexpected measurement service");
        const auto start = Word(state.r<4>(16));
        Word result = 0;
        while (state.memory.read<1>(start + result)) ++result;
        return result + 0xabcd7fff;
    };
    for (unsigned n : {0, 1, 2, 17, 127, 128, 198, 199, 200, 201, 255, 300}) {
        for (auto end : {0, int('|')}) {
            auto s = input(0x10206470);
            s->wr<4>(16, packet);
            s->wr<4>(20, 0x12345678);
            for (unsigned i = 0; i < n; ++i) s->memory.write<1>(packet + i, i & 1 ? 'x' : 0xfe);
            s->memory.write<1>(packet + n, end);
            s->memory.write<1>(packet + n + 1, 'a');
            const auto actual = compare(*s, native::first_part_width, {.reply = measure, .mutation = true});
            require(actual->r<4>(12) == Word(std::int16_t(n + 0x7fff)), "Wrong signed width");
        }
    }
    auto s = input(0x10206470);
    s->wr<4>(16, packet);
    compare(*s, native::first_part_width, {.reply = measure, .stop_at = 1});
    s->wr<4>(16, 0);
    compare(*s, native::first_part_width, {.fault = true});
    s->wr<4>(16, packet);
    const auto live = compare(*s, native::first_part_width, {.reply = measure,
        .change = [](State& state, Effects& effects, Word at, unsigned) {
            if (at == packet) {
                state.memory.write<1>(packet + 1, '|');
                effects.mutated = true;
            }
        }});
    require(live->r<4>(12) == 0xffff8000u, "Missed live separator");
    frame_faults(s->pc, native::first_part_width);
    report(s->pc, 27, {0x1076d1e0});
}

inline void wording_cases() {
    auto s = input(0x102064e0);
    s->memory.write<4>(toc - 0x52c0, other);
    s->memory.write<4>(toc - 0x7ab4, fixture + 0x100);
    s->memory.write<4>(fixture + 0x100, weights);
    s->memory.write<4>(queue + 0x40, 5);
    for (auto language : {0u, 4u, 0xabba0004u, 0x80u}) {
        const auto service = [language](State& state, Word target, unsigned) -> Word {
            if (target == 0x10727880) return language;
            if (target == 0x100cbf60) {
                state.memory.write<4>(Word(state.r<4>(16)), state.r<4>(24));
                return 1;
            }
            require(target == 0x10727890, "Unexpected format");
            state.memory.write<4>(Word(state.r<4>(12)), state.r<4>(16));
            return 17;
        };
        for (auto mode : {0u,1u,2u,3u,0xffu,0x80u,0x12340000u}) {
            for (auto first : {0u, 1u, 0x100u, 0xffu}) {
                s->wr<4>(16, mode);
                s->wr<4>(20, first);
                compare(*s, native::named_reference, {.reply = service, .mutation = true});
            }
        }
        s->wr<4>(16, 0);
        for (unsigned i = 1; i <= 3; ++i) compare(*s, native::named_reference, {.reply = service, .stop_at = i});
        compare(*s, native::named_reference, {.reply = service,
            .change = [](State& state, Effects& effects, Word at, unsigned) {
                if (at == toc - 0x7ab4) {
                    state.memory.write<4>(queue + 0x40, 9);
                    effects.mutated = true;
                }
            }});
        s->wr<4>(12, 0);
        compare(*s, native::named_reference, {.reply = service, .fault = true});
        s->wr<4>(12, queue);
    }
    frame_faults(s->pc, native::named_reference);
    report(s->pc, 64, {0x100cbf60, 0x10727880, 0x10727890});
}

inline void player_cases() {
    for (auto slot : {-1, 0, 1, 99, 100, 199}) {
        for (int field = -1; field < 4; ++field) {
            for (auto result : {0u, 1u, 0xffffffffu}) {
                const Names answers{slot, field, result};
                auto s = answers.prepare(1, 1);
                auto actual = compare(*s, native::describe_player, {.reply = answers, .mutation = true});
                const bool duplicate = slot >= 0 && field >= 0 && result == 0;
                require(actual->memory.read<4>(buffers) == (duplicate ? 2u : 5u), "Namesake decision");
            }
        }
    }
    for (auto sample : {0u, 1u, 4u, 5u, 6u, 0xffffu, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        for (auto side : {0u, 1u, 255u, 0xff000001u}) {
            for (bool refill : {false, true}) {
                const Names answers{0, 1, 0, sample};
                auto s = answers.prepare(255, side);
                s->wr<4>(32, 1);
                s->memory.write<4>(salt, sample);
                if (refill) s->memory.write<4>(pool_end, pool);
                auto actual = compare(*s, native::describe_player, {.reply = answers, .mutation = true});
                const auto draw = std::int32_t(refill ? sample & 0xffff : sample);
                require(actual->memory.read<4>(buffers) == (draw % 5 ? 2u : 1u), "Short name draw");
            }
        }
    }
    const Names answers{199, 0, 0, 1};
    auto s = answers.prepare(5, 1);
    s->wr<4>(32, 1);
    s->memory.write<4>(pool_end, pool);
    for (unsigned i = 1; i <= 7; ++i) compare(*s, native::describe_player, {.reply = answers, .stop_at = i});
    auto varied = answers.prepare(5, 1);
    varied->wr<4>(32, 1);
    const auto live = compare(*varied, native::describe_player, {.reply = answers,
        .change = [](State& state, Effects& effects, Word at, unsigned) {
            if (at == pool_end) {
                state.memory.write<4>(salt, 1);
                effects.mutated = true;
            }
        }});
    require(live->memory.read<4>(buffers) == 2, "Missed salt change");
    s->memory.write<4>(staff + 0x28, 0);
    compare(*s, native::describe_player, {.reply = answers, .fault = true});
    frame_faults(s->pc, native::describe_player);
    report(s->pc, 151, {0x100cb590, 0x100d06f0, 0x107465f0, 0x1077b770});
}
} // namespace cm::checks::commentary
