#pragma once
#include "call.hpp"
namespace cm::aot::key_nation {
inline void season_year(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10192610, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.toc(slot::date));
    call.spill(30);
    call.spill(29);
    c.set(29, c.r(3));
    call.record(c.r(29));
    call.push(0x50);
    c.set(30, c.u16(c.r(31) + 2));
    if (!(c.cr(0) & 2) && !call.outside(0x1019263c)) {
        c.set(3, c.r(29));
        call.manager(0x10191fd0, 0x1019264c);
        c.set(3, Word(std::int8_t(c.r(3))));
        c.set(0, c.toc(slot::table));
        c.set(3, c.r(3) * Calendar::bytes);
        c.set(4, c.r(0) + c.r(3));
        c.set(3, c.u8(c.r(4) + Calendar::split_year));
        const bool split_year = call.byte(3);
        if (!split_year) {
            c.set(0, c.u16(c.r(4) + Calendar::changeover));
            c.compare_logical(0, c.r(0), rules::early_cutoff);
        }
        if (rules::follows_previous_season(split_year, c.r(0))) {
            c.set(3, Word(c.i16(c.r(31))));
            // A date may have been replaced since the early-season test.
            c.set(0, c.u16(c.r(4) + Calendar::changeover));
            c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
            if (c.cr(0) & 8) c.set(30, c.r(30) - 1);
        }
    }
    call.restore<29>(0x50, c.r(30));
}

struct SeasonLabel {
    Call& call;
    guest::Cpu& c;
    bool club() {
        if (!call.nonnull(27)) return false;
        c.set(3, c.r(27));
        if (call.outside(0x101923f0)) return false;
        c.set(3, c.r(27));
        call.manager(0x10191fd0, 0x10192400);
        c.set(3, Word(std::int8_t(c.r(3))));
        c.set(0, c.toc(slot::table));
        c.set(3, c.r(3) * Calendar::bytes);
        c.set(4, c.r(0) + c.r(3));
        c.set(0, c.u8(c.r(4) + Calendar::split_year));
        return call.byte(0);
    }
    bool competition() {
        if (!call.nonnull(4)) return false;
        c.set(3, c.r(4));
        call.manager(0x10192130, 0x1019254c);
        if (!call.byte(3)) return false;
        c.compare(0, std::int32_t(c.r(0)), 1);
        if (c.cr(0) & 2) return false;
        c.set(0, c.r(0) * Calendar::bytes);
        c.set(3, c.toc(slot::table));
        c.set(4, c.r(3) + c.r(0));
        c.set(0, c.u8(c.r(4) + Calendar::split_year));
        return call.byte(0);
    }
    template <bool ClubLabel> void write() {
        constexpr unsigned year = ClubLabel ? 26 : 27, buffer = ClubLabel ? 30 : 31, text = ClubLabel ? 31 : 30;
        const bool split = ClubLabel ? club() : competition();
        c.set(0, c.r(year) & 0xffff);
        call.record(c.r(0));
        if (!c.r(0)) {
            if (split) {
                c.set(3, Word(c.i16(c.r(28))));
                c.set(0, c.u16(c.r(4) + Calendar::changeover));
                c.set(year, c.u16(c.r(28) + 2));
                c.compare(0, std::int32_t(c.r(3)), std::int32_t(c.r(0)));
                if (c.cr(0) & 8) c.set(year, c.r(year) - 1);
            } else
                c.set(year, c.u16(c.r(28) + 2));
        }
        c.set({{3, c.r(buffer)}, {4, c.r(text) + (split ? 0x22u : 0x28u)}, {5, c.r(year) & 0xffff}});
        if (split) {
            const auto ending = rules::ending(std::uint16_t(c.r(5)));
            c.set({{7, ending.year}, {0, ending.year - ending.digit}, {6, ending.digit}});
            // The quotient for years 1..65536 is never negative.
            c.s.wr<1>(guest::reg::xer_ca, 0);
        }
        auto& s = c.s;
        const Word back = ClubLabel ? (split ? 0x10192470 : 0x10192494) : (split ? 0x101925c8 : 0x101925ec);
        call.service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original, s.formatted_output_original_resume,
            s.formatted_output_observer);
    }
    template <bool ClubLabel> void run() {
        constexpr unsigned year = ClubLabel ? 26 : 27, buffer = ClubLabel ? 30 : 31, text = ClubLabel ? 31 : 30;
        call.save<year>();
        c.set(buffer, c.r(5));
        call.record(c.r(buffer));
        c.set(28, c.toc(slot::date));
        c.set(29, c.toc(slot::message));
        c.set(year, c.r(3));
        c.set(text, c.toc(slot::text));
        if constexpr (ClubLabel) c.set(27, c.r(4));
        call.push(0x80);
        bool ok = !(c.cr(0) & 2);
        if (ok) {
            c.compare(0, std::int32_t(c.r(6)), 10);
            ok = !(c.cr(0) & 8);
        }
        if (ok) {
            write<ClubLabel>();
            c.set(3, 1);
        } else {
            constexpr auto site = ClubLabel ? compat::AlertSite{0x300, 0x40, 0x38, 0x1019239c}
                                            : compat::AlertSite{0x345, 0x40, 0x38, 0x101924f8};
            call.alert(c.r(text), c.r(29), site);
            call.fail();
        }
        call.finish<year>(0x80, c.r(3));
    }
};
inline void club_label(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10192350, services);
    SeasonLabel{call, call.cpu}.run<true>();
}
inline void competition_label(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x101924b0, services);
    SeasonLabel{call, call.cpu}.run<false>();
}
} // namespace cm::aot::key_nation
