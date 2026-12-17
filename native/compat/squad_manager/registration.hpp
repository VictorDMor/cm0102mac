#pragma once
#include "leagues.hpp"

namespace cm::aot::squad_manager {
struct Registration : ClubList {
    static constexpr Word clubs = 0x38;
    void open() {
        c.set(4, c.toc(slot::date));
        c.set(7, 0);
        c.set(3, c.toc(slot::staff));
        c.set(0, c.u16(c.r(4) + 2));
        c.put16(c.r(22), c.r(0));
        c.set(3, c.u32(c.r(3)));
        for (;;) {
            c.set(0, c.u32(c.r(6)));
            c.compare(0, std::int32_t(c.r(7)), std::int32_t(c.r(0)));
            if (std::int32_t(c.r(7)) >= std::int32_t(c.r(0))) return;
            c.s.step(0x104ae008);
            c.set(0, c.u8(c.r(3) + Person::registration));
            if (call.byte(0)) c.put8(c.r(3) + Person::registration, c.r(5));
            c.set({{7, c.r(7) + 1}, {3, c.r(3) + Person::bytes}});
        }
    }
    bool competition() {
        // The three indices stay live across the league method and
        // registration callbacks. An out-of-range negative byte leaves
        // the preceding competition in place.
        c.set(0, Word(std::int8_t(c.r(25))));
        const auto index = std::int32_t(c.r(0));
        c.compare(0, index, 1);
        if (index == 1)
            c.set(24, c.u32(c.r(28)));
        else if (index < 1) {
            c.compare(0, index, 0);
            if (index >= 0) c.set(24, c.u32(c.r(29)));
        } else {
            c.compare(0, index, rules::registered_competitions);
            if (index < rules::registered_competitions) c.set(24, c.u32(c.r(27)));
        }
        c.set(3, c.u32(c.r(31)));
        c.set(0, 4 * c.r(24));
        c.set(3, c.u32(c.r(3) + c.r(0)));
        c.compare_logical(0, c.r(3), 0);
        return c.r(3) != 0;
    }
    void list_teams() {
        c.set(12, c.u32(c.r(3)));
        c.set({{5, c.r(23)}, {4, c.sp() + clubs}});
        fetch(0x104ae098);
        c.set({{19, 0}, {21, Word(std::int16_t(c.r(3)))}, {20, 0}});
    }
    bool more() {
        c.compare(0, std::int32_t(c.r(19)), std::int32_t(c.r(21)));
        return std::int32_t(c.r(19)) < std::int32_t(c.r(21));
    }
    bool participating() {
        c.s.step(0x104ae0b0);
        c.set(3, c.u32(c.sp() + clubs));
        c.set(18, c.u32(c.r(3) + c.r(20)));
        c.compare_logical(0, c.r(18), 0);
        if (!c.r(18)) return false;
        c.set(0, c.u32(c.r(18) + Club::competition));
        c.compare(0, std::int32_t(c.r(0)), std::int32_t(c.r(24)));
        return c.r(0) == c.r(24);
    }
    bool accepts_news() {
        c.set(3, c.u32(c.r(30)));
        c.set(4, c.r(18));
        return news(0x104ae0d8);
    }
    void request_squad() {
        c.set({{3, c.r(22)}, {4, c.r(18)}, {5, c.r(24)}, {6, c.r(23)}});
        call.manager(0x104ae800, 0x104ae0f4);
    }
    void pick_squad() {
        c.set(3, c.u32(c.r(26)));
        c.set({{4, c.r(18)}, {5, c.r(23)}, {6, 0}});
        call.manager(0x104ae160, 0x104ae10c);
    }
    void advance() { c.set({{20, c.r(20) + 4}, {19, c.r(19) + 1}}); }
    void release() {
        if (release_list(clubs, 0x104ae12c)) {
            c.set(0, 0);
            c.put32(c.sp() + clubs, c.r(0));
        }
    }
    void prepare() {
        if (rules::new_registration(std::int8_t(c.r(0)))) open();
        c.set(25, 0);
        for (;;) {
            c.set(0, Word(std::int8_t(c.r(25))));
            c.compare(0, std::int32_t(c.r(0)), rules::registered_competitions);
            if (std::int32_t(c.r(0)) >= rules::registered_competitions) return;
            c.s.step(0x104ae034);
            if (competition()) rules::register_teams(*this);
            c.set(25, c.r(25) + 1);
        }
    }
};
inline void prepare_squads(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104adfa0, services);
    auto& c = call.cpu;
    call.save<18>();
    c.set({{23, c.r(4)}, {5, 0}});
    c.set(26, c.toc(slot::manager));
    c.set(22, c.r(3));
    c.set(27, c.toc(slot::third));
    c.set(28, c.toc(slot::second));
    c.set(29, c.toc(slot::first));
    c.set(6, c.toc(slot::people));
    c.set(30, c.toc(slot::news));
    c.set(31, c.toc(slot::leagues));
    call.save_link();
    c.set(0, Word(std::int8_t(c.r(23))));
    c.compare(0, std::int32_t(c.r(0)), 1);
    call.allocate_frame(0x80);
    c.put32(c.sp() + Registration::clubs, c.r(5));
    Registration batch{{call, c}};
    batch.prepare();
    call.finish<18>(0x80, c.r(3));
}
} // namespace cm::aot::squad_manager
