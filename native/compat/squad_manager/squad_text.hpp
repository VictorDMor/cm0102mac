#pragma once
#include "text.hpp"

namespace cm::aot::squad_manager {
struct SquadText : Text<27, 28, 29, 26> {
    void read_club(Word back, unsigned reg, Word next) {
        field(0, back);
        c.set(5, c.r(3) * database::club_table::stride);
        c.set(0, c.u32(c.r(24)));
        c.set({{3, c.r(27)}, {4, next}, {reg, c.r(0) + c.r(5)}});
        call.owned<try_modern_news>(0x102cb570, back + 24);
    }
    void heading() {
        read_club(0x104aee80, 22, 2);
        c.set(0, Word(std::int8_t(c.r(3))));
        c.compare(0, std::int32_t(c.r(0)), 1);
        if (c.r(0) == 1) return club(22, {0x94a, 0x104aeec0});
        c.compare(0, std::int32_t(c.r(0)), 2);
        if (c.r(0) == 2) return club(22, {0x995, 0x104aef08});
        c.compare(0, std::int32_t(c.r(0)), 3);
        if (c.r(0) == 3) club(22, {0x9da, 0x104aef50});
    }
    void read_fields() {
        read_club(0x104ae9d8, 30, 1);
        c.set(4, c.toc(slot::competitions));
        c.set({{5, c.r(3) * 0x6c}, {3, c.r(27)}});
        c.set(0, c.u32(c.r(4)));
        c.set({{4, 2}, {31, c.r(0) + c.r(5)}});
        call.owned<try_modern_news>(0x102cb570, 0x104aea0c);
        c.set(23, Word(std::int8_t(c.r(3))));
        field(3, 0x104aea1c);
        c.set(24, Word(std::int8_t(c.r(3))));
        field(4, 0x104aea2c);
        c.set(22, Word(std::int8_t(c.r(3))));
        field(5, 0x104aea3c);
        c.set(25, Word(std::int8_t(c.r(3))));
        field(6, 0x104aea4c);
        c.compare(0, std::int32_t(c.r(23)), 1);
        c.set(27, Word(std::int8_t(c.r(3))));
    }
    // Templates with a count pass the competition name on the stack.
    // Singular forms and revisions put the name in the last argument.
    void named(Template text, bool count = false, bool opening = false) {
        c.set(7, c.u8(c.r(31) + competition_form));
        if (count)
            c.set(0, c.r(31) + competition_name);
        else
            c.set(3, c.r(28));
        c.set(5, c.u8(c.r(30) + club_form));
        c.set({{3, c.r(28)}, {7, Word(std::int8_t(c.r(7)))}, {5, Word(std::int8_t(c.r(5)))}});
        if (opening)
            c.set(10, c.r(22));
        else
            c.set(4, c.r(26) + text.offset);
        if (count)
            c.put32(c.sp() + 0x38, c.r(0));
        else
            c.set(10, c.r(31) + competition_name);
        c.set({{6, c.r(5)}, {8, c.r(7)}, {9, c.r(30) + club_name}});
        if (opening) c.set(4, c.r(26) + text.offset);
        format(text.back);
    }
    bool publish(Word back) {
        emit(back);
        link(30, back + 20);
        link(31, back + 40, true);
        return call.byte(24);
    }
    void opening() {
        named({0x140, 0x104aea8c}, true, true);
        if (!publish(0x104aea98)) return;
        call.byte(27);
        if (std::int32_t(c.r(0)) >= 0) suffix({0x207, 0x104aeae0}, 0x104aeaec, true);
    }
    void additions() {
        c.set(3, c.toc(slot::first));
        c.set(4, c.u32(c.r(31)));
        c.set(0, c.u32(c.r(3)));
        c.compare(0, std::int32_t(c.r(4)), std::int32_t(c.r(0)));
        const bool special = c.r(4) == c.r(0);
        c.set(10, c.r(22) - c.r(25));
        c.compare(0, std::int32_t(c.r(10)), 1);
        switch (rules::additions(std::int8_t(c.r(22)), std::int8_t(c.r(25)))) {
        case rules::Additions::one:
            named(special ? Template{0x238, 0x104aeb44} : Template{0x425, 0x104aebf0});
            break;
        case rules::Additions::continuing:
            call.byte(25);
            named(special ? Template{0x2d2, 0x104aeb80} : Template{0x4c0, 0x104aec2c}, true);
            break;
        case rules::Additions::initial:
            call.byte(25);
            named(special ? Template{0x37e, 0x104aebb4} : Template{0x56d, 0x104aec9c}, true);
            break;
        }
        if (publish(0x104aeca8)) detail();
    }
    void detail() {
        constexpr Word back = 0x104aed60;
        call.byte(27);
        const auto kind = rules::detail(std::int8_t(c.r(27)), std::int8_t(c.r(25)));
        if (kind == rules::Detail::zero) return suffix({0x615, 0x104aecec}, back);
        c.compare(0, std::int32_t(c.r(27)), 1);
        if (kind == rules::Detail::one) return suffix({0x63b, 0x104aed04}, back);
        call.byte(25);
        call.byte(27);
        if (kind == rules::Detail::continuing) return suffix({0x662, 0x104aed28}, back, true);
        if (kind == rules::Detail::initial) return suffix({0x697, 0x104aed44}, back, true);
        c.set({{3, c.r(28)}, {4, c.r(26) + 0x6c7}});
        auto& s = c.s;
        call.service<0x1077dbf0, try_modern_string_core, string_core_entries>(
            0x104aed54, s.string_original, s.string_entry_original, s.string_original_resume, s.string_observer);
        emit(back, true);
    }
    void revision() {
        c.set({{3, rules::full_squad - c.r(25)}, {0, rules::replacements}});
        c.s.wr<1>(guest::reg::xer_ca, c.r(25) <= rules::full_squad);
        c.compare(0, std::int32_t(c.r(3)), rules::replacements);
        if (std::int32_t(c.r(3)) < rules::replacements) c.set(0, c.r(3));
        call.byte(0);
        if (c.r(0)) c.compare(0, std::int32_t(c.r(0)), 1);
        switch (rules::vacancies(std::int8_t(c.r(25)))) {
        case rules::Vacancies::none:
            named({0x6c8, 0x104aedb4});
            break;
        case rules::Vacancies::one:
            named({0x79f, 0x104aedec});
            break;
        case rules::Vacancies::several:
            named({0x856, 0x104aee1c});
            break;
        }
        if (publish(0x104aee28)) suffix({0x90e, 0x104aee64}, 0x104aee70);
    }
    void body() {
        read_fields();
        if (c.r(23) == 1) return opening();
        c.compare(0, std::int32_t(c.r(23)), 2);
        if (c.r(23) == 2) return additions();
        c.compare(0, std::int32_t(c.r(23)), 3);
        if (c.r(23) == 3) revision();
    }
};
inline void squad_text(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ae9a0, services);
    auto& c = call.cpu;
    call.save<22>();
    c.set(28, c.toc(slot::buffer));
    c.set(27, c.r(4));
    c.set(24, c.toc(database::club_table::base_slot));
    c.set(29, c.r(6));
    c.set(26, c.toc(slot::text));
    call.push(0x70, 5);
    SquadText text{{call, c}};
    if (c.cr(0) & 2)
        text.heading();
    else
        text.body();
    call.finish<22>(0x70, c.r(3));
}
} // namespace cm::aot::squad_manager
