#pragma once
#include "player_frame.hpp"
#include "positions.hpp"
#include "rng_core.hpp"
#include <algorithm>

namespace cm::aot::virtual_staff {
struct TemplateSearch : PlayerFrame {
    using Position = rules::Position;
    static constexpr std::array<Word, 8> cases{0x104318a8, 0x104318cc, 0x10431934, 0x10431900,
                                               0x10431968, 0x1043199c, 0x104319d0, 0x10431a04};

    static_assert(rng_core_entries.front() == 0x1077b770);
    static_assert(std::ranges::all_of(fields, [](Word offset) { return offset < Attributes::bytes; }));
    static bool single_rating(Position role) { return role == Position::keeper || role == Position::attacker; }

    // The CRT state is the only store during a normal search. Certify
    // every load and exclude aliases with the two indirect lookups.
    // Otherwise retain the live table, each BL and any partial fault.
    bool try_search() {
        auto& s = c.s;
        const Word role = c.r(20), count = c.r(23);
        if (role >= cases.size() || !count || count > rules::maximum_templates || !call.can_draw_locally() ||
            s.executed > s.budget || s.budget - s.executed < 2 * rules::maximum_attempts)
            return false;
        const auto seed_at = c.r(2) - 0x34c4;
        auto* const seed = GuestRegisterFrame::unobserved_scratch(s.memory, seed_at, 4);
        if (!seed) return false;
        const auto read_only = [&](Word at, Word bytes) -> const std::uint8_t* {
            if (std::uint64_t(at) + bytes > seed_at && std::uint64_t(seed_at) + 4 > at) return nullptr;
            return GuestRegisterFrame::readable_span(s.memory, at, bytes);
        };
        const auto* jump = read_only(c.r(2) - 0x4ab8, 4);
        const auto* base = read_only(c.r(24), 4);
        if (!jump || !base) return false;
        const auto* target = read_only(Word(read_be<4>(jump)) + 4 * role, 4);
        if (!target || read_be<4>(target) != cases[role]) return false;
        const auto players = Word(read_be<4>(base));
        const auto* data = read_only(players, count * Attributes::bytes);
        if (!data) return false;
        const auto position = Position(role);
        Word state = Word(read_be<4>(seed));
        const auto result = rules::select_template(
            position, count,
            [&] {
                state = rng::next_state(state);
                write_be<4>(seed, state);
                return rng::sample(state);
            },
            [&](unsigned i, rules::Rating field) {
                return std::int8_t(data[i * Attributes::bytes + fields[std::size_t(field)]]);
            });
        // A matched case ends on the flag test. A complete miss ends on
        // the retry comparison. Each draw used two budget checkpoints.
        s.rng_calls[0] += result.attempts;
        s.charge(2 * result.attempts);
        c.link(0x10431868);
        s.pc = c.lr();
        const bool single = single_rating(position);
        c.set({{18, result.attempts},
               {19, result.matched},
               {0, result.index},
               {3, result.matched},
               {4, single ? players : players + Attributes::bytes * result.index},
               {5, rng::sample(state) * count}});
        s.wr<4>(guest::reg::ctr, cases[role]);
        s.wr<1>(guest::reg::xer_ca, 0);
        if (result.matched)
            c.compare(0, 1, 0);
        else
            c.compare(0, result.attempts, rules::maximum_attempts);
        return true;
    }
    bool suitable(Position position) {
        const bool single = single_rating(position);
        c.set(3, c.r(0) * Attributes::bytes);
        c.set(4, c.u32(c.r(24)));
        if (!single) c.set(4, c.r(4) + c.r(3));
        return rules::template_fits(position, [&](rules::Rating field) {
            const auto offset = fields[std::size_t(field)];
            if (single) c.set(3, c.r(3) + offset);
            const auto value = c.i8(c.r(4) + (single ? c.r(3) : offset));
            c.set(3, Word(value));
            c.compare(0, value, field == rules::Rating::keeper ? 20 : rules::natural);
            return value;
        });
    }
    // The last draw becomes the template after 1000 misses, including
    // an invalid position that never consults the table.
    bool choose(Word stop) {
        c.set({{20, Word(std::int8_t(c.r(27)))}, {18, 0}, {19, 0}});
        if (try_search()) return true;
        for (;;) {
            c.s.step(0x10431864);
            draw(0x10431868);
            const auto sample = scale(c.r(23));
            c.set(5, sample.low);
            c.compare_logical(0, c.r(20), cases.size() - 1);
            c.set({{18, c.r(18) + 1}, {4, sample.high}, {3, sample.upper}, {0, sample.value}});
            auto role = c.r(20);
            if (role < cases.size()) {
                c.set(4, c.toc(-0x4ab8));
                c.set(3, 4 * role);
                const auto target = c.u32(c.r(4) + c.r(3));
                c.set(4, target);
                c.s.wr<4>(guest::reg::ctr, target);
                // Persist the requested role across retries, but follow
                // the live table entry (including a redirected case).
                if (cases[role] != target) [[unlikely]] {
                    const auto item = std::ranges::find(cases, target);
                    if (item == cases.end()) {
                        call.resume(target, stop);
                        return false;
                    }
                    role = Word(item - cases.begin());
                }
                if (suitable(Position(role))) c.set(19, 1);
            }
            c.set(3, c.r(19));
            call.record(c.r(3));
            if (c.r(3)) return true;
            c.compare(0, std::int32_t(c.r(18)), rules::maximum_attempts);
            if (c.r(18) >= rules::maximum_attempts) return true;
        }
    }
    void copy() {
        c.set(0, c.r(0) * Attributes::bytes);
        c.set(3, c.u32(c.r(24)));
        c.set(4, c.r(3) + c.r(0));
        const Word source = c.r(4);
        if (const auto* copied = Attributes{player()}.copy_from(c, {source})) {
            c.set(0, copied[Attributes::payload - 1]);
            c.set(3, team());
            return;
        }
        c.set(0, c.u32(source));
        c.put32(player(), c.r(0));
        for (Word i = 4; i < 14; i += 2) {
            c.set(0, Word(c.i16(source + i)));
            c.put16(player() + i, c.r(0));
        }
        for (Word i = 14; i < Attributes::bytes - 2; ++i) {
            c.set(0, c.u8(source + i));
            if (i == 0x39) c.set(3, team());
            c.put8(player() + i, c.r(0));
        }
    }
};
} // namespace cm::aot::virtual_staff
