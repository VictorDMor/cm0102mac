// MATCH_ENG.CPP, tactics block A: the actor queue and its ordering, and the per-player sweeps.
#include "match_eng_tactics_a.hpp"
#include "match_eng_adapter.hpp"
#include "native_fp.hpp"
#include <bit>

namespace cm::aot::match_eng {
using namespace guest;
using namespace tactics_a;

namespace {
constexpr std::uint32_t queue_count_at = 0x792e;   // byte
constexpr std::uint32_t queue_at = 0x79f8;         // up to 40 player words
constexpr std::uint32_t pinned_at = 0x7c68;        // word: a player that always comes first

// Pool offsets (doubles at TOC -0x52c4).
constexpr std::uint32_t signed_bias = 0x60;

constexpr std::uint32_t actor_comparator = 0x101d91b0;

void sort_actor_queue(Cpu& c, std::uint32_t match, unsigned count, std::uint32_t descriptor) {
    c.set({{3, match + queue_at}, {4, count}, {5, 4}, {6, descriptor}});
    call(c, 0x10768300, 0x101d9184);
}

// The queue's slot for the player: the count is a byte, the slot index sign-extended.
void enqueue(Cpu& c, std::uint32_t match, std::uint32_t player) {
    const auto count = c.u8(match + queue_count_at);
    c.put8(match + queue_count_at, count + 1u);
    c.put32(match + (u(s8(count)) << 2) + queue_at, player);
}

// The sweep of 0x101d93b0, 0x101d9460 and 0x101d9510: the 20 players of each side in turn.
// `visit` makes the call; `live_only` skips players off the pitch (position below 0).
template <class Visit>
void sweep_players(Cpu& c, std::uint32_t match, bool live_only, Visit visit) {
    auto previous_first = held<29>(c);
    auto previous_second = held<28>(c);
    const auto sweep = [&](std::uint32_t first, auto& previous, unsigned list) {
        Kept<31> player(c, first);
        Kept<30> index(c, 0);
        while (compare(c, s8(index), 0x14) < 0) {
            if (!live_only || compare(c, s8(position(c, player))) >= 0) visit(std::uint32_t(player), list);
            index = index + 1;
            previous = player;
            player = player + player_size;
        }
    };
    sweep(match + players_at, previous_first, 0);
    sweep(match + players_at + side_size, previous_second, 1);
}
}

// 0x101d9080
void build_actor_queue(Cpu& c, std::uint32_t match) {
    Frame frame(c, 0x101d9080, 0x50, {.first_gpr = 28});
    keep(c, {{31, match}});
    c.put8(match + queue_count_at, 0);
    Kept<29> index(c, 0);
    auto side = held<28>(c);
    auto player = held<30>(c);
    while (compare(c, s8(index), 0x14) < 0) {
        // Both sides' player of this index join, in a random order.
        draw(c, 2, 0x101d90b8);
        side = u(s8(c.r(3)));
        player = match + u(std::int32_t(side) * 0x2350) + u(s8(index) * std::int32_t(player_size)) + players_at;
        if (compare(c, s8(position(c, player))) >= 0) enqueue(c, match, player);
        player = match + u(std::int32_t(s8(side) == 0) * 0x2350) + u(s8(index) * std::int32_t(player_size)) + players_at;
        if (compare(c, s8(position(c, player))) >= 0) enqueue(c, match, player);
        index = index + 1;
    }
    // The comparator reads the match through the game's global.
    c.put32(c.r(2) - 0x3910, match);
    const auto count = u(s8(c.u8(match + queue_count_at)));
    sort_actor_queue(c, match, count, c.toc(-0x6420));
}

// 0x101d91b0, the queue's comparator (QSORT4X 0x10768300 calls it through the descriptor), native-first
// (2026-12-05): native locals and native_fp arithmetic, the same operations in the same order and precision. It
// calls only leaves and changes no saved register. The frame keeps the original's LR word and back chain. No
// reader reads its prologue saves, argument words or the conversion and truncation words (stack_contract.py on
// its five captures; on ref-week, leaving them out keeps the stack audit and both state digests), so they are not
// written. QSORT4X reads r3.
std::int32_t compare_actors(Cpu& c, std::uint32_t first, std::uint32_t second) {
    Frame frame(c, actor_comparator, 0x90, {});
    const auto doubles = c.toc(-0x52c4);
    const auto a = c.u32(first), b = c.u32(second);
    // The match through the game's global (build_actor_queue sets it): its holder first, when play is live,
    // then the pinned player.
    const auto current = c.toc(-0x3910);
    if (c.i8(current + play_state) != 0) {
        const auto holder = c.u32(current + pending_player);
        if (a == holder) return std::int32_t(result(c, u(-1)));
        if (b == holder) return std::int32_t(result(c, 1));
    }
    const auto pinned = c.u32(current + pinned_at);
    if (pinned == a) return std::int32_t(result(c, u(-1)));
    if (pinned == b) return std::int32_t(result(c, 1));

    // Each player's value: (ratings sum) * fitness * (pool + form / pool), truncated (fctiwz's low word).
    native_fp::Arithmetic fp(c);
    // The compiler's int-to-double idiom: the words 0x43300000 and value ^ 0x80000000 as a double.
    const auto biased = [](std::int32_t integer) {
        return std::bit_cast<double>(UINT64_C(0x4330000000000000) | (std::uint32_t(integer) ^ 0x80000000u));
    };
    const auto value = [&](std::uint32_t player) {
        const auto ratings = s8(c.u8(player + 0x108)) + s8(c.u8(player + 0x107));
        const auto bias = c.f64(doubles + signed_bias);
        const auto sum = fp.fsubs(biased(ratings), bias);
        const auto product = fp.fmuls(c.f32(player + 0x50), sum);  // the fitness leaf 0x101d93a0
        const auto offset = c.f64(doubles + 0x90);
        const auto form_value = fp.fsub(biased(c.i16(player + 0x3c)), bias);
        const auto form = fp.frsp(fp.fadd(offset, fp.fdiv(form_value, c.f64(doubles + 0xf0))));
        return std::uint32_t(fp.fctiwz(0, fp.fmuls(form, product)));
    };
    const auto value_a = value(a);
    const auto value_b = value(b);
    return std::int32_t(result(c, value_b - value_a));
}

// 0x101d93b0
void update_players_a(Cpu& c, std::uint32_t match) {
    Frame frame(c, 0x101d93b0, 0x50, {.first_gpr = 27});
    keep(c, {{27, match}});
    sweep_players(c, match, true, [&](std::uint32_t player, unsigned list) {
        c.set(3, player);
        call(c, 0x10237b50, list ? 0x101d942c : 0x101d93ec);
    });
}

// 0x101d9460
void update_players_b(Cpu& c, std::uint32_t match) {
    Frame frame(c, 0x101d9460, 0x50, {.first_gpr = 27});
    keep(c, {{27, match}});
    sweep_players(c, match, true, [&](std::uint32_t player, unsigned list) {
        c.set(3, player);
        call(c, 0x102393c0, list ? 0x101d94dc : 0x101d949c);
    });
}

// 0x101d9510
void update_all_players(Cpu& c, std::uint32_t match, std::uint32_t argument) {
    Frame frame(c, 0x101d9510, 0x50, {.first_gpr = 26});
    keep(c, {{26, match}, {27, argument}});
    sweep_players(c, match, false, [&](std::uint32_t player, unsigned list) {
        c.set({{3, player}, {4, argument}});
        call(c, 0x10239790, list ? 0x101d9570 : 0x101d9540);
    });
}
}
