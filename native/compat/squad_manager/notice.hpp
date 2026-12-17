#pragma once
#include "call.hpp"
#include "engine/squad_manager/notice.hpp"
#include "news_adapter.hpp"

namespace cm::aot::squad_manager {
struct Notice {
    Call& call;
    guest::Cpu& c;
    static constexpr Word item = 0x38;
    void create(Word kind, Word back) {
        c.set({{3, c.sp() + item}, {4, kind}, {5, 0}});
        call.owned<try_modern_news>(0x102bdf90, back);
    }
    void field(Word index, Word value, Word back) {
        c.set({{3, c.sp() + item}, {4, index}, {5, value}});
        call.owned<try_modern_news>(0x102cb4b0, back);
    }
    void send(Word team, Word back) {
        c.set(3, c.toc(slot::news));
        c.set({{5, team}, {4, c.sp() + item}});
        c.set(3, c.u32(c.r(3)));
        call.owned<try_modern_news>(0x102cc140, back);
    }
};
inline void club_message(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ae680, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set({{31, c.r(4)}, {4, 24}});
    call.save_link();
    c.set(5, 0);
    call.allocate_frame(0x130);
    c.set(3, c.sp() + Notice::item);
    call.owned<try_modern_news>(0x102bdf90, 0x104ae6a4);
    Notice notice{call, c};
    notice.field(0, c.u32(c.r(31)), 0x104ae6b4);
    notice.field(1, 0, 0x104ae6c4);
    notice.send(c.r(31), 0x104ae6d8);
    call.restore<31>(0x130);
}
struct SquadNotice : Notice {
    static constexpr Word roster = 0x11c;
    bool counts() {
        c.set(5, c.u32(c.r(3)));
        c.compare_logical(0, c.r(5), 0);
        if (!c.r(5)) return false;
        c.set(0, c.u32(c.r(5)));
        c.compare(0, std::int32_t(c.r(0)), std::int32_t(c.r(4)));
        if (std::int32_t(c.r(0)) >= std::int32_t(c.r(4))) return false;
        c.set(5, c.u8(c.r(5) + Person::registration));
        if (!call.byte(5)) return false;
        c.set(5, Word(std::int8_t(c.r(5))));
        c.set(0, c.r(5) & rules::excluded);
        call.record(c.r(0));
        if (!c.r(0)) {
            c.set(0, c.r(5) & rules::unavailable);
            call.record(c.r(0));
        }
        return rules::counts_for_notice(c.r(5));
    }
    void count() {
        c.set(4, c.sp() + roster);
        call.owned<try_modern_database>(0x100d06f0, 0x104ae838);
        c.set(4, c.u32(c.r(26)));
        c.set({{3, c.sp() + roster}, {6, 0}});
        for (;;) {
            c.set(0, Word(std::int8_t(c.r(6))));
            c.compare(0, std::int32_t(c.r(0)), rules::maximum_number);
            if (std::int32_t(c.r(0)) >= rules::maximum_number) return;
            c.s.step(0x104ae84c);
            if (counts()) c.set(31, c.r(31) + 1);
            c.set({{3, c.r(3) + 4}, {6, c.r(6) + 1}});
        }
    }
    bool needed() {
        const auto total = std::int8_t(c.r(31));
        const auto phase = rules::Phase(std::int8_t(c.r(29)));
        c.set(0, Word(total));
        c.compare(0, total, rules::full_squad);
        c.set(0, Word(std::int8_t(phase)));
        c.compare(0, std::int8_t(phase), 3);
        if (!rules::needs_notice(phase, total)) return false;
        if (phase == rules::Phase::revision) {
            c.set({{3, Word(total + rules::replacements)}, {0, rules::full_squad}});
            c.compare(0, std::int32_t(c.r(3)), rules::full_squad);
            c.set(0, Word(rules::notice_limit(phase, total)));
            c.set(30, Word(std::int8_t(c.r(0))));
        }
        return true;
    }
    void publish() {
        c.set(3, c.toc(slot::third));
        c.set(0, c.u32(c.r(3)));
        c.compare(0, std::int32_t(c.r(28)), std::int32_t(c.r(0)));
        if (c.r(28) == c.r(0)) {
            c.set(3, c.toc(slot::second));
            c.set(28, c.u32(c.r(3)));
        }
        create(25, 0x104ae908);
        field(0, c.u32(c.r(27)), 0x104ae918);
        field(1, c.r(28), 0x104ae928);
        field(2, Word(std::int8_t(c.r(29))), 0x104ae938);
        field(3, 0, 0x104ae948);
        field(4, Word(std::int8_t(c.r(30))), 0x104ae958);
        field(5, Word(std::int8_t(c.r(31))), 0x104ae968);
        field(6, 0, 0x104ae978);
        send(c.r(27), 0x104ae98c);
    }
};
inline void squad_message(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x104ae800, services);
    auto& c = call.cpu;
    call.save<26>();
    c.set({{27, c.r(4)}, {28, c.r(5)}});
    c.set(26, c.toc(slot::people));
    c.set({{29, c.r(6)}, {3, c.r(27)}, {31, 0}, {30, rules::full_squad}, {5, 0}});
    call.push(0x200);
    SquadNotice notice{{call, c}};
    notice.count();
    if (notice.needed()) notice.publish();
    call.finish<26>(0x200, c.r(3));
}
} // namespace cm::aot::squad_manager
