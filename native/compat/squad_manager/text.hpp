#pragma once
#include "call.hpp"
#include "compat/linked_text/writer.hpp"
#include "engine/squad_manager/notice.hpp"
#include "localization_format_adapter.hpp"
#include "news_adapter.hpp"
#include "string_core_adapter.hpp"

namespace cm::aot::squad_manager {
struct Template {
    Word offset, back;
};
template <unsigned Item, unsigned Buffer, unsigned Output, unsigned Pool> struct Text {
    Call& call;
    guest::Cpu& c;
    static constexpr Word club_name = 0x221, club_form = 0x23b, competition_name = 0x4d, competition_form = 0x67;
    void field(Word n, Word back) {
        c.set({{3, c.r(Item)}, {4, n}});
        call.owned<try_modern_news>(0x102cb570, back);
    }
    void format(Word back) { call.owned<try_modern_localization_format>(0x10727890, back); }
    void emit(Word back, bool append = false) {
        const linked_text::Writer output(call, {c.r(Output)});
        if (append) output.append(c.r(Buffer), back);
        else output.assign(c.r(Buffer), back);
    }
    void link(unsigned reg, Word back, bool competition = false) {
        const Word name = c.r(reg) + (competition ? competition_name : club_name);
        linked_text::Writer(call, {c.r(Output)}).link(name, {competition ? 2000u : 2005u, c.r(reg)}, back);
    }
    void club(unsigned reg, Template text) {
        c.set(5, c.u8(c.r(reg) + club_form));
        c.set({{3, c.r(Buffer)},
               {4, c.r(Pool) + text.offset},
               {7, c.r(reg) + club_name},
               {5, Word(std::int8_t(c.r(5)))}});
        c.set(6, c.r(5));
        format(text.back);
        emit(text.back + 12);
        link(reg, text.back + 32);
    }
    void suffix(Template text, Word back, bool with_value = false) {
        c.set({{3, c.r(Buffer)}, {4, c.r(Pool) + text.offset}});
        if (with_value) c.set(5, c.r(27));
        format(text.back);
        emit(back, true);
    }
};
inline void club_text(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ae6f0, services);
    auto& c = call.cpu;
    call.save<27>();
    c.set(29, c.r(4));
    c.set(30, c.toc(slot::buffer));
    c.set(31, c.toc(slot::text));
    c.set({{28, c.r(5)}, {27, c.r(6)}});
    c.set({{3, c.r(29)}, {4, 0}});
    call.push(0x50);
    Text<29, 30, 27, 31> text{call, c};
    call.owned<try_modern_news>(0x102cb570, 0x104ae720);
    c.set(4, c.toc(database::club_table::base_slot));
    c.set({{5, c.r(3) * database::club_table::stride}, {3, c.r(29)}});
    c.set(0, c.u32(c.r(4)));
    c.set({{4, 1}, {29, c.r(0) + c.r(5)}});
    call.owned<try_modern_news>(0x102cb570, 0x104ae73c);
    const bool body = call.byte(28);
    c.set(28, Word(std::int8_t(c.r(3))));
    if (body) {
        text.club(29, {0x6e, 0x104ae764});
        if (call.byte(28)) text.suffix({0xe3, 0x104ae798}, 0x104ae7a4);
    } else
        text.club(29, {0x102, 0x104ae7c4});
    call.finish<27>(0x50, c.r(3));
}
} // namespace cm::aot::squad_manager
