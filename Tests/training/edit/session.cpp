#include "fixture.hpp"
#include "compat/training/edit/session.hpp"

namespace cm::checks::edit {
namespace {
namespace owner = cm::aot::training::edit;

template <bool Whole> void destruction() {
    constexpr auto entry = Whole ? discard : element;
    constexpr auto run = owner::destroy<Whole>;
    auto state = input(entry);
    guest::Cpu c(*state);
    for (Word ptr : {0u, draft, 0x80000001u})
        for (Word flag : {0u, 1u, 0x7fffu, 0x8000u, 0xffffu, 0x7a120000u, 0xffff0001u}) {
            c.set({{3, ptr}, {4, flag}});
            const auto release = [=](State& s, Word target, unsigned n) -> Word {
                guest::Cpu cpu(s);
                require(ptr != 0, "null destruction");
                if (Whole && n == 1)
                    require(target == 0x10773420 && cpu.r(3) == ptr + 0x190 && cpu.r(4) == 0x108b930c &&
                                cpu.r(5) == 152 && cpu.r(6) == 11,
                            "draft array destruction");
                else
                    require(target == 0x107735a0 && cpu.r(3) == ptr && std::int16_t(flag) > 0, "deleting destructor");
                return n;
            };
            auto out = suite.compare(*state, run, {.reply = release, .mutation = true, .repeat_unobserved = true});
            require(out->template r<4>(12) == ptr, "destructor result");
        }
    c.set({{3, draft}, {4, 1}});
    for (unsigned i = 1; i <= 1 + unsigned(Whole); ++i) suite.compare(*state, run, {.reply = reply, .stop_at = i});
    if constexpr (Whole) {
        c.set(2, 0);
        suite.compare(*state, run, {.fault = true});
    }
    for (auto sp : {fixture, fixture + 12, end - 8}) {
        c.set({{1, sp}, {2, toc}, {4, 0xffff}});
        suite.compare(*state, run, {.fault = true, .repeat_unobserved = true});
    }
    if constexpr (Whole)
        suite.report(entry, 24, {0x10773420, 0x107735a0});
    else
        suite.report(entry, 15, {0x107735a0});
}

void selection() {
    auto state = input(select_plan);
    guest::Cpu c(*state);
    for (int n = -128; n < 128; ++n) {
        c.set(4, Word(0x47a00 + n));
        auto out = suite.compare(*state, owner::select,
                                 {.reply = reply, .mutation = true, .repeat_unobserved = n >= -1 && n <= 10});
        const bool valid = n >= 0 && n < 10;
        require(out->r<4>(12) == valid && out->memory.read<1>(running) == valid &&
                    out->memory.read<1>(draft + 0x860) == unsigned(valid ? n : 3),
                "select or stop");
    }
    for (unsigned i = 1; i <= 4; ++i) suite.compare(*state, owner::select, {.reply = reply, .stop_at = i});
    suite.compare(*state, owner::select, {.reply = reply, .change = [](State& s, Effects& e, Word at, unsigned) {
                                              if (at == toc - 0x7ba8 && !e.mutated) {
                                                  e.mutated = true;
                                                  guest::Cpu(s).put32(toc - 0x7bac, running + 1);
                                              }
                                          }});
    c.put32(toc - 0x7bac, end);
    suite.compare(*state, owner::select, {.reply = reply, .fault = true});
    c.set({{3, end - 0x860}, {4, 9}});
    suite.compare(*state, owner::select, {.fault = true});
    c.set(2, 0);
    suite.compare(*state, owner::select, {.fault = true});
    suite.report(select_plan, 43, {0x10739890, 0x10768810, 0x1077b720, 0x10769b60});
}
} // namespace

void check_session() {
    destruction<false>();
    selection();
    destruction<true>();
}
} // namespace cm::checks::edit
