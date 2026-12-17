#pragma once
#include "call.hpp"
#include "engine/squad_manager/season.hpp"
#include "comp_util_adapter.hpp"
#include "news_adapter.hpp"
#include "allocator_adapter.hpp"
#include "import_descriptor_adapter.hpp"

namespace cm::aot::squad_manager {
struct Calendar {
    Call& call;
    guest::Cpu& c;
    void reset_year() { c.put16(c.r(3), c.r(29)); }
    bool more() {
        c.set(0, c.u32(c.r(30)));
        c.compare(0, std::int32_t(c.r(28)), std::int32_t(c.r(0)));
        return std::int32_t(c.r(28)) < std::int32_t(c.r(0));
    }
    bool present() {
        c.s.step(0x104ace70);
        c.set(3, c.u32(c.r(31)));
        c.set(27, c.u32(c.r(3) + c.r(29)));
        c.compare_logical(0, c.r(27), 0);
        return c.r(27) != 0;
    }
    bool active() {
        c.set(3, c.u32(c.r(27) + 4));
        c.set(3, c.u32(c.r(3)));
        call.owned<try_modern_comp_util>(0x104646d0, 0x104ace8c);
        return call.byte(3);
    }
    bool uses_numbers() { return call.numbers({c.r(27)}); }
    void begin() {
        c.set({{3, c.r(26)}, {4, c.r(27)}, {5, 1}, {6, 0}});
        call.manager(0x104acee0, 0x104aceb4);
    }
    void advance() { c.set({{29, c.r(29) + 4}, {28, c.r(28) + 1}}); }
};
inline void prepare_competitions(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ace40, services);
    auto& c = call.cpu;
    call.save<26>();
    c.set(29, 0);
    c.set(30, c.toc(slot::league_count));
    c.set(31, c.toc(slot::leagues));
    c.set({{26, c.r(3)}, {28, 0}});
    call.push(0x50);
    Calendar calendar{call, c};
    rules::prepare_competitions(calendar);
    call.finish<26>(0x50, c.r(3));
}

struct ClubList {
    Call& call;
    guest::Cpu& c;
    // Both competition methods return a signed short count and an
    // independently owned list. The descriptor bridge saves the TOC.
    void fetch(Word back) {
        c.set(12, c.u32(c.r(12) + 0x60));
        auto& s = c.s;
        constexpr Word bridge = import_descriptor::generic_entry;
        call.member<try_modern_import_descriptor>(bridge, back, s.import_descriptor_original_body == bridge,
                                                  s.import_descriptor_observer);
        c.set(2, c.u32(c.sp() + 0x14));
    }
    bool release_list(Word offset, Word back) {
        c.set(3, c.u32(c.sp() + offset));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return false;
        auto& s = c.s;
        call.service<0x10775170, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
        return true;
    }
    bool news(Word back) {
        call.owned<try_modern_news>(0x102cdbf0, back);
        return call.byte(3);
    }
};

struct LeagueClubs : ClubList {
    static constexpr Word related_flag = 0x38, clubs = 0x3c, staff = 0x40;
    void list_teams() {
        c.set({{3, c.r(4)}, {4, c.sp() + clubs}});
        c.set(12, c.u32(c.r(3)));
        c.set(5, 0);
        fetch(0x104acf30);
        c.set({{21, Word(std::int16_t(c.r(3)))}, {26, 0}, {28, 0}});
    }
    bool more() {
        c.set(0, Word(std::int16_t(c.r(26))));
        c.compare(0, std::int32_t(c.r(0)), std::int32_t(c.r(21)));
        return std::int32_t(c.r(0)) < std::int32_t(c.r(21));
    }
    bool skip_related() {
        c.s.step(0x104acf44);
        c.set(3, c.u32(c.sp() + clubs));
        c.set({{4, c.sp() + related_flag}, {5, 1}});
        c.set(3, c.u32(c.r(3) + c.r(28)));
        call.owned<try_modern_database>(0x100ce320, 0x104acf58);
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return false;
        c.set(0, c.u8(c.sp() + related_flag));
        return !call.byte(0);
    }
    void collect() {
        c.set(3, c.u32(c.sp() + clubs));
        c.set({{4, c.sp() + staff}, {5, 0}});
        c.set(3, c.u32(c.r(3) + c.r(28)));
        call.owned<try_modern_database>(0x100d06f0, 0x104acf80);
    }
    bool accepts_news() {
        c.set(4, c.u32(c.sp() + clubs));
        c.set(3, c.u32(c.r(31)));
        c.set(4, c.u32(c.r(4) + c.r(28)));
        return news(0x104acf90);
    }
    bool automatic() { return call.byte(25); }
    bool seed_requested() { return call.byte(24); }
    void read_number(Word back) {
        c.set(0, c.u32(c.sp() + clubs));
        c.set({{3, c.r(23)}, {4, c.r(20)}});
        c.set(5, c.u32(c.r(28) + c.r(0)));
        call.manager(0x104add10, back);
    }
    void confirm() {
        c.set(20, c.u32(c.r(22)));
        c.compare_logical(0, c.r(20), 0);
        if (!c.r(20)) return;
        read_number(0x104acfd4);
        call.byte(3);
        if (std::int32_t(c.r(0)) >= 0) return;
        // Check the sign first. A second independent lookup supplies
        // the value, even if the contract changed during the first.
        read_number(0x104acff0);
        c.set(6, 0u - c.r(3));
        c.set(0, c.u32(c.sp() + clubs));
        c.set(3, c.r(23));
        c.set(5, c.u32(c.r(28) + c.r(0)));
        c.set({{4, c.r(20)}, {6, Word(std::int8_t(c.r(6)))}});
        call.manager(0x104ade40, 0x104ad00c);
    }
    void apply_profile() {
        c.set(4, c.u32(c.r(22)));
        c.compare_logical(0, c.r(4), 0);
        if (!c.r(4)) return;
        c.set(3, c.u32(c.r(4)));
        c.set(0, c.u32(c.r(30)));
        c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
        if (std::int32_t(c.r(3)) >= std::int32_t(c.r(0))) return;
        c.set(3, c.u32(c.r(4) + Person::player));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(3, c.u8(c.r(3) + Person::number));
        call.byte(3);
        if (std::int32_t(c.r(0)) >= 0) c.compare(0, std::int32_t(c.r(0)), rules::maximum_number);
        c.set(5, rules::profile_number(std::int8_t(c.r(0))));
        c.set(0, c.u32(c.sp() + clubs));
        c.set({{6, Word(std::int8_t(c.r(5)))}, {3, c.r(23)}});
        c.set(5, c.u32(c.r(28) + c.r(0)));
        call.manager(0x104ade40, 0x104ad0bc);
    }
    template <bool Profiles> void visit_staff() {
        constexpr unsigned index = Profiles ? 27 : 29, offset = Profiles ? 29 : 27;
        c.set({{22, c.sp() + staff}, {29, 0}, {27, 0}});
        for (;;) {
            c.set(0, Word(std::int8_t(c.r(index))));
            c.compare(0, std::int32_t(c.r(0)), rules::maximum_number);
            if (std::int32_t(c.r(0)) >= rules::maximum_number) return;
            c.s.step(Profiles ? 0x104ad054 : 0x104acfb4);
            if constexpr (Profiles)
                apply_profile();
            else
                confirm();
            c.set({{offset, c.r(offset) + 4}, {22, c.r(22) + 4}, {index, c.r(index) + 1}});
        }
    }
    void apply_profiles() { visit_staff<true>(); }
    void confirm_provisional() { visit_staff<false>(); }
    void request_numbers() {
        c.set(4, c.u32(c.sp() + clubs));
        c.set(3, c.r(23));
        c.set(4, c.u32(c.r(4) + c.r(28)));
        call.manager(0x104ae680, 0x104ad034);
    }
    void assign_numbers() {
        c.set(4, c.u32(c.sp() + clubs));
        c.set({{3, c.r(23)}, {5, 1}});
        c.set(4, c.u32(c.r(4) + c.r(28)));
        call.manager(0x104ad120, 0x104ad0e8);
    }
    void prepare() {
        list_teams();
        while (more()) {
            rules::prepare_club(*this);
            c.set({{28, c.r(28) + 4}, {26, c.r(26) + 1}});
        }
        release_list(clubs, 0x104ad10c);
    }
};
inline void prepare_league(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104acee0, services);
    auto& c = call.cpu;
    call.save<20>();
    c.set(7, c.toc(slot::date));
    c.set(23, c.r(3));
    c.set(30, c.toc(slot::people));
    c.set(24, c.r(5));
    c.set(31, c.toc(slot::news));
    c.set(25, c.r(6));
    call.push(0x140);
    c.set(0, c.u16(c.r(7) + 2));
    c.compare_logical(0, c.r(0), 1998);
    if (rules::seed_from_profile(c.r(0))) c.set(24, 1);
    LeagueClubs batch{{call, c}};
    batch.prepare();
    call.finish<20>(0x140, c.r(3));
}
} // namespace cm::aot::squad_manager
