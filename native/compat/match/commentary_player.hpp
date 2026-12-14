#pragma once
#include "event_call.hpp"
#include "engine/match/mentions.hpp"

namespace cm::aot::match_event::native::detail {

class PlayerNames {
    EventCall& call;
    guest::Cpu& c;
    const std::uint32_t source, side_offset, player_offset, player, candidates, scratch;
    std::uint32_t member = 0;

    void render(std::uint32_t mode, std::uint32_t back) {
        c.set(6, c.r(22));
        c.set(7, std::uint32_t(std::int16_t(c.r(23))));
        c.set(8, mode);
        c.set(3, mode == 1 ? player_offset : std::uint32_t(std::int8_t(c.r(26))));
        c.set(0, source + side_offset);
        c.set(mode == 1 ? 9 : 27, player);
        render_indices(back);
    }
    void render_indices(std::uint32_t back) {
        c.set(3, c.u32(player + 0x19c));
        c.set(4, c.u32(player + 0x1a0));
        c.set(5, c.u32(player + 0x1a4));
        c.set(9, c.u32(player + 0x194));
        call.external(0x100cb590, back);
    }

    bool same_index(unsigned index) {
        c.set(3, c.u32(member + 0x28 + 4 * index));
        c.set(4, c.u32(player + 0x19c + 4 * index));
        c.set(0, c.u32(c.r(3) + 0x20));
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
        return c.r(4) == c.r(0);
    }

public:
    explicit PlayerNames(EventCall& call)
        : call(call), c(call.cpu), source(c.r(21)),
          side_offset(std::uint32_t(std::int8_t(c.r(25)) * 0x664)),
          player_offset(std::uint32_t(std::int8_t(c.r(26)) * 0x4c)),
          player(source + side_offset + player_offset), candidates(c.sp() + 0x100), scratch(c.sp() + 0x38) {}

    bool choose_short() {
        // This caller loads the pool base only on refill. The salt cell
        // is held across the call and read again after advancing.
        c.set(3, c.toc(-0x7b88));
        c.set(4, c.u32(c.r(20)));
        c.set(0, c.u32(c.r(3)));
        const auto next = c.r(4) + 2;
        c.set(3, next);
        c.compare_logical(0, next, c.r(0));
        c.put32(c.r(20), next);
        if (next > c.r(0)) {
            c.set(0, c.toc(-0x7b8c));
            c.put32(c.r(20), c.r(0));
            call.external(0x1077b770, 0x10206274);
            c.set(0, c.r(3) & 0xffff);
            c.put32(c.r(27), c.r(0));
        }
        c.set(5, c.u32(c.r(20)));
        c.set(3, 0x66660000);
        c.set(4, c.u32(c.r(27)));
        c.set(0, 0x66666667);
        const auto sum = c.u16(c.r(5)) + c.r(4);
        c.set(4, sum);
        const auto high = call.high(0x66666667, sum);
        call.carry(high, 1);
        c.set(3, high >> 31);
        const auto remainder = std::int32_t(sum) % 5;
        c.set(0, std::uint32_t(remainder));
        call.record(c.r(0));
        return !remainder;
    }

    void short_name() { render(1, 0x102062e8); }
    void usual_name() {
        c.set(28, side_offset);
        c.set(29, player_offset);
        render(5, 0x10206324);
    }
    void list(unsigned side) {
        c.set(25, side);
        c.set(0, side);
        c.compare(0, side, 1);
        call.record(side);
        c.set(3, c.u32(c.r(31)));
        c.set(0, c.u32(source + side * 4) * 0x248);
        c.set(4, candidates);
        c.set(5, 1);
        c.set(3, c.r(3) + c.r(0));
        call.external(0x100d06f0, 0x10206358);
    }

    bool has_member(unsigned index) {
        const auto at = candidates + 4 * index;
        c.set(20, at);
        c.set(26, index);
        c.set(30, index * 4);
        c.set(0, index);
        c.compare(0, index, 100);
        member = c.u32(at);
        c.set(5, member);
        c.compare_logical(0, member, 0);
        return member != 0;
    }

    void end_list(unsigned side) {
        c.set(20, candidates + 400);
        c.set(26, 100);
        c.set(30, 400);
        c.set(25, side + 1);
        c.set(0, side + 1);
        c.compare(0, side + 1, 1);
    }

    bool same_identity() {
        c.set(6, side_offset + player_offset);
        c.set(0, c.u32(member));
        c.set(6, player);
        c.set(9, c.u32(player + 0x194));
        c.compare(0, std::int32_t(c.r(9)), std::int32_t(c.r(0)));
        return c.r(9) == c.r(0) && same_index(0) && same_index(1) && same_index(2);
    }

    bool same_text() {
        c.set(3, c.u32(member + 0x28));
        c.set(6, scratch);
        c.set(4, c.u32(member + 0x2c));
        c.set(7, 200);
        c.set(5, c.u32(member + 0x30));
        c.set(8, 5);
        for (unsigned reg = 3; reg <= 5; ++reg) c.set(reg, c.u32(c.r(reg) + 0x20));
        call.external(0x100cb590, 0x102063f0);
        c.set(3, c.r(22));
        c.set(4, scratch);
        c.set(5, 1);
        c.set(6, 0);
        call.external(0x107465f0, 0x10206404);
        c.compare(0, std::int32_t(c.r(3)), 0);
        return c.r(3) == 0;
    }

    void disambiguate() {
        c.set(6, c.r(22));
        c.set(7, std::uint32_t(std::int16_t(c.r(23))));
        c.set(8, c.r(24) & 0xff);
        render_indices(0x1020642c);
    }
};
} // namespace cm::aot::match_event::native::detail

namespace cm::aot::match_event::native {
inline void describe_player(State& state, SemanticDependencyDispatch* dependencies) {
    detail::EventCall call(state, 0x10206210, dependencies);
    auto& c = call.cpu;
    call.save<20>();
    c.set(31, c.toc(-0x7be8));
    c.set(21, c.r(3));
    c.set(27, c.toc(-0x7b90));
    c.set(26, c.r(4));
    c.set(20, c.toc(-0x7b84));
    c.set(25, c.r(5));
    c.set(22, c.r(6));
    c.set(23, c.r(7));
    c.set(24, c.r(10));
    call.push(0x2c0, 8);
    detail::PlayerNames names(call);
    engine::match::commentary::describe_player(names, c.r(0) != 0);
    call.finish<20>(0x2c0, c.r(3));
}
} // namespace cm::aot::match_event::native
