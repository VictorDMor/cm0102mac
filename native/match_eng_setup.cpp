// MATCH_ENG.CPP, match setup: constructor, destructor and the small helpers.
#include "match_eng_setup.hpp"
#include "compat/match/draw.hpp"

namespace cm::aot::match_eng {
using namespace guest;

std::uint32_t construct_match(Cpu& c, std::uint32_t match) {
    Frame frame(c, 0x101d16a0, 0x40, {});
    c.put32(frame.at(0x58), match);
    // Array constructions: (address, element constructor, destructor, size, count).
    const auto construct = [&](std::uint32_t at, std::int32_t constructor_slot, std::int32_t destructor_slot,
                               std::uint32_t size, std::uint32_t count, std::uint32_t back) {
        c.set({{3, at}, {4, c.toc(constructor_slot)}, {5, c.toc(destructor_slot)}, {6, size}, {7, count}});
        c.call(0x10773320, back);
    };
    construct(match + players_at, -0x6404, -0x6408, 0x1c4, 0x28, 0x101d16cc);
    construct(match + side_stats_at, -0x640c, -0x6410, 0xd8, 2, 0x101d16e8);
    construct(match + team_tactics, -0x6414, -0x6418, team_tactics_size, 2, 0x101d1704);
    construct(match + 0x10000 - 0x51d4, -0x6414, -0x6418, team_tactics_size, 2, 0x101d1724);
    c.set(3, match + 0x10000 - 0x1fd0);
    c.call(0x1021b010, 0x101d1734);
    c.put32(match + 0x3114, 0);  // the message object slot
    return result(c, match);
}

std::uint32_t side_player(Cpu& c, std::uint32_t match, std::uint32_t side) {
    Frame frame(c, 0x101d3b60, 0x50, {.first_gpr = 29});
    keep(c, {{30, match}, {31, side}});
    c.set({{3, match}, {4, side}});
    match_eng::call(c, 0x101d3bf0, 0x101d3b8c);
    keep(c, {{29, c.r(3)}});
    c.set({{3, match}, {4, side}});
    match_eng::call(c, 0x101d3c50, 0x101d3b9c);
    const auto team = c.r(3);
    c.set({{3, c.u32(c.toc(-0x7a6c))}, {4, team}, {5, c.r(29)}, {6, 0}});
    c.call(0x103b0a00, 0x101d3bb4);
    // The slot the roster lookup found, in the side's block of players.
    const auto slot = u(s8(c.r(3)) * std::int32_t(player_size));
    const auto block = u(s8(side) * std::int32_t(side_size));
    return result(c, block + slot + players_at + match);
}

namespace {
namespace draws = engine::random;

template<bool setup = false>
std::uint32_t sample(Cpu& c, const MatchDrawPool& pool, std::int32_t limit) {
    return pool.take<setup>(c, limit, [&] { c.call(0x1077b770, 0x101d3ce4); });
}

std::int32_t random_below_scaled(Cpu& c, std::int32_t limit) {
    Frame frame(c, 0x101d3c90, 0x70, {.first_gpr = 27});
    Fpu fp(c);
    const MatchDrawPool pool(c);
    keep(c, {{30, u(limit)}, {28, pool.salt}, {29, pool.cursor}});
    const auto sum = sample(c, pool, limit);
    c.set(4, sum);
    c.set(31, u(draws::residue(sum)));

    // Preserve the original's two conversion slots and the double-precision
    // division before the multiply. The table is loaded afresh each time.
    const auto widen = [&](std::int32_t at, std::uint32_t value) {
        const auto bias = c.f64(c.toc(-0x52c4) + 0x60);
        c.set_f(1, bias);
        c.put32(frame.at(at + 4), value ^ 0x80000000);
        c.put32(frame.at(at), 0x43300000);
        return fp.fsub(c.f64(frame.at(at)), bias);
    };
    const auto bound = widen(0x48, u(limit));
    const double scale = fp.fdiv(bound, c.f64(c.toc(-0x52c4) + 0x70));
    c.set_f(2, scale);
    const double fraction = fp.fmul(scale, widen(0x40, c.r(31)));
    c.put64(frame.at(0x38), fp.fctiwz(0, fraction));
    c.set(31, c.u32(frame.at(0x3c)));

    const auto coarse = draws::correction_limit(limit);
    enter(c, 0x101d3dc8, {u(coarse)});
    const auto inner = random_below(c, coarse);
    const auto value = draws::corrected(limit, c.r(31), inner);
    return std::int32_t(result(c, u(value)));
}

// 0x101d3c90. Even a zero bound creates the linkage and back chain and
// reads both pool addresses. It consumes no sample.
template<bool publish>
std::int32_t bounded_draw(Cpu& c, std::int32_t limit) {
    Frame frame(c, 0x101d3c90, 0x70, {.first_gpr = publish ? 27u : 32u});
    const MatchDrawPool pool(c);
    if constexpr (publish) c.compare(0, limit, 0);
    if (!limit) return std::int32_t(result(c, 0));
    const auto sum = sample<publish>(c, pool, limit);
    if constexpr (publish) c.compare(0, limit, 0);
    return std::int32_t(result(c, u(draws::bounded(sum, limit))));
}
}  // namespace

std::int32_t setup_draw(Cpu& c, std::int16_t limit) {
    return bounded_draw<true>(c, limit);
}

std::int32_t random_below(Cpu& c, std::int32_t limit) {
    if (draws::scaled(limit)) [[unlikely]] return random_below_scaled(c, limit);
    // Period statistics expose the same saved register area as match setup.
    // In particular the debugger compares r29 at caller SP - 0x0c after the whistle.
    if (c.lr() - 0x101f2928u <= 0x101f2f68u - 0x101f2928u) [[unlikely]]
        return bounded_draw<true>(c, limit);
    return bounded_draw<false>(c, limit);
}

std::uint32_t destroy_match(Cpu& c, std::uint32_t match, std::uint32_t free_memory) {
    Frame frame(c, 0x101d3e50, 0x40, {.first_gpr = 31});
    keep(c, {{31, match}});
    c.put16(frame.at(0x5e), free_memory);
    if (compare_logical(c, match) == 0) return result(c, match);
    if (compare(c, s8(c.u8(match + 0x7913))) != 0 && compare_logical(c, c.u32(match + message_target)) != 0) {
        c.set({{3, c.u32(match + message_target)}, {4, 1}});
        c.call_in_place(0x101ff140, 0x101d3e98);
        c.put32(match + message_target, 0);
        c.put8(match + 0x7913, 0);
    }
    if (compare_logical(c, c.u32(match + 0x3114)) != 0) {
        c.set({{3, c.u32(match + 0x3114)}, {4, 1}});
        c.call(0x10738c20, 0x101d3ec0);
        c.put32(match + 0x3114, 0);
    }
    c.set({{3, match + 0x10000 - 0x1fd0}, {4, u(-1)}});
    c.call(0x1021b820, 0x101d3ed8);
    // Array destructions: (address, destructor, size, count).
    const auto destroy = [&](std::uint32_t at, std::int32_t slot, std::uint32_t size, std::uint32_t count, std::uint32_t back) {
        c.set({{3, at}, {4, c.toc(slot)}, {5, size}, {6, count}});
        c.call(0x10773420, back);
    };
    destroy(match + 0x10000 - 0x51d4, -0x6418, team_tactics_size, 2, 0x101d3ef0);
    destroy(match + team_tactics, -0x6418, team_tactics_size, 2, 0x101d3f04);
    destroy(match + side_stats_at, -0x6410, 0xd8, 2, 0x101d3f18);
    destroy(match + players_at, -0x6408, 0x1c4, 0x28, 0x101d3f2c);
    if (compare(c, c.i16(frame.at(0x5e))) > 0) {
        c.set(3, match);
        c.call(0x107735a0, 0x101d3f40);
    }
    return result(c, match);
}
}
