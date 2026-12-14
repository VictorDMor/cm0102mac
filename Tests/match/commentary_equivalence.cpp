#include "support/commentary_oracle.hpp"
#include "support/commentary_queue.hpp"
#include "support/commentary_loader.hpp"
#include "support/commentary_names.hpp"
#include "support/commentary_cleanup.hpp"
#include "support/commentary_archive.hpp"
#include "support/commentary_presentation.hpp"
#include "support/commentary_redirects.hpp"
#include "support/commentary_text_edges.hpp"
#include "compat/match/commentary_wait.hpp"
#include "compat/match/commentary_playback.hpp"

namespace cm::aot {
void commentary_step(State&, std::uint32_t at) {
    if (auto* sites = cm::checks::commentary::active_sites) sites->insert(at);
}
}

namespace {
using namespace cm::checks::commentary;
using namespace cm::checks::event_fixture;
namespace owner = cm::aot::match_event::native;

void type_lookup(State& s, SemanticDependencyDispatch*) { owner::event_type(s); }

void expansion_cases() {
    namespace text = cm::checks::commentary::expansion;
    text::checkpoints();
    text::presentation();
    text::sound();
    text::rotating_channels();
    for (auto live : {false, true}) {
        text::substitutions(live);
        text::parts(live);
        text::changing_inputs(live);
        text::redirects(live);
        text::wrapping_indices(live);
        text::literal_runs(live);
        text::text_faults(live);
        text::interruptions(live);
    }
    std::set<Word> services{0x10206210, 0x102064e0, 0x104769d0, 0x10476ec0, 0x10727890, 0x10728ac0,
                            0x10739890, 0x10746760, 0x107467a0, 0x10768810, 0x10769b60, 0x1077b720, 0x1077dbd0};
    report(text::report_entry, 950, services);
    services.insert({0x100c7a50, 0x10206470, 0x10740620, 0x10740e10, 0x10741130, 0x10741770, 0x10741a80,
                     0x10741da0, 0x10742740, 0x10742b00, 0x10742b80, 0x10746280, 0x10746a30, 0x10746e80,
                     0x1076d1e0, 0x10770d20, 0x1077dc60});
    report(text::live_entry, 1339, services);
}

void lookup_cases() {
    auto s = input(0x101ff180);
    for (Word value : {0u, 1u, 0x1f3fu, 0x1f40u, 0x1f41u, 0x21e4u, 0x21e5u, 0x8000u,
                       0x9f40u, 0xa1e4u, 0xffffu, 0xdead9f40u}) {
        for (auto kind : {0u, 1u, 127u, 128u, 255u}) {
            const auto index = (value & 0x7fff) - 8000;
            if (index < 677) s->memory.write<1>(catalog + index * 20, kind);
            s->wr<4>(16, value);
            compare(*s, type_lookup, {.mutation = true});
        }
    }
    s->wr<4>(16, 8000);
    const auto changed = compare(*s, type_lookup, {.change = [](State& state, Effects& effects, Word at, unsigned) {
        if (at == toc - 0x5298) {
            state.memory.write<1>(catalog, 0x81);
            effects.mutated = true;
        }
    }});
    require(changed->r<4>(12) == 0xffffff81u, "Lookup cached the previous catalog byte");
    s->memory.write<4>(toc - 0x5298, 0);
    s->wr<4>(16, 8000);
    compare(*s, type_lookup, {.fault = true});
    s->wr<4>(16, 7999);
    compare(*s, type_lookup);
    report(s->pc, 18, {});
}

void destruction_cases() {
    const auto discard = [](State&, Word target, unsigned) {
        require(target == 0x107735a0, "Unexpected delete");
        return 0xdeadbeefu;
    };
    auto s = input(0x101ff140);
    for (Word address : {0u, queue}) {
        s->wr<4>(12, address);
        for (auto flag : {0u, 1u, 2u, 0x7fffu, 0x8000u, 0xffffu, 0xdead0001u}) {
            s->wr<4>(16, flag);
            compare(*s, owner::destroy_queue, {.reply = discard, .mutation = true});
        }
    }
    compare(*s, owner::destroy_queue, {.reply = discard, .stop_at = 1});
    frame_faults(s->pc, owner::destroy_queue);
    report(s->pc, 15, {0x107735a0});
}

void sound_cases() {
    const auto check = [](Word now, Word start, Word duration, unsigned handle, Word busy, unsigned channel,
                          unsigned speed, unsigned interrupt = 0) {
        auto s = input(0x102036f0);
        s->wr<4>(16, packet);
        for (unsigned i = 0; i < 16; ++i) s->memory.write<1>(packet + i, 0);
        s->memory.write<1>(packet + channel, 1);
        s->memory.write<1>(queue + 0x10 + channel, handle);
        s->memory.write<4>(queue + 0x402c + 4 * channel, start);
        s->memory.write<4>(queue + 0x406c, duration);
        s->memory.write<1>(queue + 0x4070, speed);
        s->memory.write<4>(toc - 0x7bb0, other);
        const auto reply = [=](State&, Word target, unsigned) -> Word {
            switch (target) {
            case 0x10746a30: return now;
            case 0x10742b00: return busy;
            case 0x10742b80: return 0;
            default: throw std::logic_error("Unexpected sound dependency");
            }
        };
        compare(*s, owner::commentary_ready, {.reply = reply, .stop_at = interrupt, .mutation = true});
    };
    for (bool turbo : {false, true}) {
        set_match_turbo_enabled(turbo);
        for (auto speed : {0u, 20u, 125u})
            for (auto now : {0u, 9u, 10u, 30u, 31u, 110u, 111u, 0xffffffffu})
                for (auto handle : {0u, 1u, 128u, 254u, 255u})
                    for (auto busy : {0u, 1u, 256u})
                        check(now, 10, 100, handle, busy, (speed + handle) % 16, speed);
        for (unsigned i = 0; i < 16; ++i) check(0xffffffff, 0xfffffff0, 16, 32, 0, i, 20);
    }
    set_match_turbo_enabled(false);
    for (unsigned i = 1; i <= 3; ++i) check(101, 100, 0, 3, 0, 0, 20, i);
    auto s = input(0x102036f0);
    for (unsigned i = 0; i < 16; ++i) s->memory.write<1>(other + i, 0);
    s->wr<4>(16, other);
    s->memory.write<1>(other, 1);
    s->memory.write<1>(queue + 0x10, 1);
    s->memory.write<1>(queue + 0x1f, 0xfe);
    const auto service = [](State& state, Word target, unsigned) -> Word {
        if (target == 0x10746a30) return 100;
        if (target == 0x10742b00) {
            state.memory.write<1>(queue + 0x10, 7);
            return 0;
        }
        require(target == 0x10742b80 && state.r<4>(16) == 7, "Stale channel at release");
        return 0;
    };
    auto changed = compare(*s, owner::commentary_ready, {.reply = service,
        .change = [](State& state, Effects& effects, Word at, unsigned) {
            if (!effects.mutated && at == queue + 0x406c) {
                state.memory.write<1>(other + 15, 1);
                effects.mutated = true;
            }
        }});
    require(changed->r<4>(12) == 0 && changed->memory.read<1>(queue + 0x10) == 255, "Missed later channel");
    frame_faults(s->pc, owner::commentary_ready);
    report(0x102036f0, 65, {0x10746a30, 0x10742b00, 0x10742b80});
}

void playback_cases() {
    const auto run = owner::next_commentary;
    {
        auto s = playback("a");
        s->memory.write<1>(queue + 5, 0);
        s->wr<4>(16, 1);
        compare(*s, run);
        s->memory.write<1>(queue + 5, 1);
        compare(*s, run, {.fault = true});
    }
    for (auto text : {"", "a", "a|", "|b", "|||", "a|b|c", "a||c|d", "a|b|c|d|e"}) {
        for (auto marker : {0u, 1u, 2u, 3u, 4u, 127u, 128u, 254u, 255u}) {
            for (int cursor : {0, 4, 5, 11}) {
                auto s = playback(text, cursor, marker);
                if (marker & 1) s->wr<4>(16, 0);
                compare(*s, run, {.reply = text_length, .mutation = true});
            }
        }
    }
    for (int slot = 0; slot < 12; ++slot) {
        for (int stop : {0, 1, 2}) {
            auto s = playback("ab", slot);
            const auto next = (slot + 1) % 12;
            s->memory.write<2>(queue + 0x30 + slot * 20, 0);
            s->memory.write<2>(queue + 0x30 + next * 20, 0x9f40);
            s->memory.write<2>(queue + 8, stop == 1 ? next : slot);
            s->memory.write<2>(queue + 10, stop == 2 ? next : slot);
            const auto state = compare(*s, run, {.reply = text_length});
            require(state->memory.read<4>(other) == queue + 0x120 + slot * 0xb2, "Lost initial display address");
            require(state->r<4>(12) == (stop ? 0 : queue + 0x30 + 20 * next), "Incorrect empty-slot handling");
        }
    }
    auto s = playback("a|b|c");
    for (unsigned i = 1; i <= 4; ++i) compare(*s, run, {.reply = text_length, .stop_at = i});
    compare(*s, run, {.reply = text_length, .change = [](State& state, Effects& effects, Word at, unsigned) {
        if (!effects.mutated && at == message) {
            state.memory.write<2>(queue + 0x32, 1);
            effects.mutated = true;
        }
    }});
    s->memory.write<4>(weights + 0x104, 0);
    compare(*s, run, {.reply = text_length, .fault = true});
    frame_faults(s->pc, run);
    report(0x10201ef0, 185, {0x1077dbd0});
}
} // namespace

int main() try {
    construction::cases();
    loading::cases();
    history::archive_cases();
    cleanup_cases();
    lookup_cases();
    destruction_cases();
    sound_cases();
    playback_cases();
    width_cases();
    wording_cases();
    player_cases();
    construction::speeds();
    expansion_cases();
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
