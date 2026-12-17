#include "fixture.hpp"
#include "compat/squad_manager/numbers.hpp"

namespace cm::checks::squads {
namespace {
constexpr Word enabled = 0x104ae570, get = 0x104add10, set = 0x104ade40;
constexpr Word table = fixture + 0x2400, first = fixture + 0x2500, next = fixture + 0x2580, other = fixture + 0x2680;
constexpr Word active = 0x10082f20, alternate = 0x10083110, role = 0x100c7a20, parent = 0x100ce320;
constexpr Word primary = fixture + 0x1801, secondary = fixture + 0x1903, clubs = fixture + 0x3600;
constexpr Word employment = cells + 0x50;

auto team() {
    auto s = input(enabled);
    guest::Cpu c(*s);
    c.set({{4, club}, {5, other}});
    c.put32(toc - 0x7b5c, cells);
    c.put32(cells, table);
    c.put32(club + 0x30, league);
    c.put32(league, 0x80000003);
    c.put32(table + 12, first);
    c.put8(first + 0x4c, 2);
    c.put32(other, 5);
    c.put32(table + 20, next);
    c.put8(next + 0x4c, 2);
    return s;
}
Word warning(State& s, Word t, unsigned) {
    return alert(s, t, 0x4b0);
}
// Exercise the dispatch used in play without the isolated runner's Date
// observer. Only the stack observer below can invalidate the saved words.
void saved_registers() {
    struct StackWatch : MemoryObserver {
        State& state;
        bool touched = false;
        StackWatch(State& state, Word at) : state(state) { restrict_write_notifications(at, at + 1); }
        void mapped(Word, std::uint64_t) override {}
        void cleared(Word, std::uint64_t) override {}
        void written(Word at, const std::uint8_t*, std::size_t) override {
            require(at == stack - 0x70 && !touched, "Unexpected frame notification");
            touched = true;
            guest::Cpu c(state);
            c.put32(stack - 4, 0x11223344);
            c.put32(stack - 8, 0x55667788);
        }
    };
    for (Word at : {stack - 0x70, stack - 0x71, stack + 12}) {
        auto seed = team();
        auto reference = clone(*seed), modern = clone(*seed);
        auto run = [&](State& s, bool original) {
            StackWatch watch(s, at);
            Scope<MemoryObserver> observing(s.memory.observer, &watch);
            squad_manager_diagnostics(s).original = original;
            run_owner_until(s, return_sentinel);
            require(watch.touched == (at == stack - 0x70), "Stack observation interval");
            guest::Cpu c(s);
            if (watch.touched) require(c.r(31) == 0x11223344 && c.r(30) == 0x55667788, "Reload saved words");
        };
        run(*reference, true);
        run(*modern, false);
        Image(*reference).compare(*modern, "Number query stack interval");
    }
    auto reference = team(), modern = clone(*reference);
    const auto reads = [](State& s, bool original) {
        std::vector<std::pair<Word, unsigned>> trace;
        Scope<decltype(trace)> watched(s.memory.read_trace, &trace);
        squad_manager_diagnostics(s).original = original;
        run_owner_until(s, return_sentinel);
        return trace;
    };
    const auto log = reads(*reference, true);
    require(log.size() >= 3 && log.back().first == stack - 8 && reads(*modern, false) == log, "Observe frame restores");
    Image(*reference).compare(*modern, "Number query read trace");
}
void competitions() {
    for (Word primary_flags : {0u, 1u, 2u, 4u, 0xfdu, 0xffu})
        for (Word other_flags : {0u, 2u, 0x80u, 0xffu})
            for (bool extra : {false, true}) {
                auto s = team();
                guest::Cpu c(*s);
                c.put8(first + 0x4c, primary_flags);
                c.put8(next + 0x4c, other_flags);
                if (!extra) c.set(5, 0);
                auto out = suite.compare(*s, owner::uses_numbers, {.mutation = true, .repeat_unobserved = true});
                const bool expect = (primary_flags & 2) && (!extra || (other_flags & 2));
                require(guest::Cpu(*out).r(3) == expect, "Competition shirt numbering");
            }
    for (Word at : {club + 0x30, table + 12, table + 20}) {
        auto s = team();
        guest::Cpu(*s).put32(at, 0);
        auto out = suite.compare(*s, owner::uses_numbers, {.fault = at == table + 20, .repeat_unobserved = true});
        if (at != table + 20) require(!guest::Cpu(*out).r(3), "Missing league");
    }
    for (Word at : {club + 0x30, toc - 0x7b5c, cells, table + 12, table + 20}) {
        auto s = team();
        guest::Cpu(*s).put32(at, invalid);
        suite.compare(*s, owner::uses_numbers, {.fault = true, .repeat_unobserved = true});
    }
    auto s = team();
    suite.compare(*s, owner::uses_numbers, {.change = [](State& s, Effects& e, Word at, unsigned) {
        if (!e.mutated && at == first + 0x4c) {
            e.mutated = true;
            guest::Cpu c(s);
            c.put32(cells, invalid);
            c.put32(table + 20, first);
        }
    }});
    guest::Cpu(*s).set(4, 0);
    auto out = suite.compare(*s, owner::uses_numbers, {.reply = warning, .repeat_unobserved = true});
    require(!guest::Cpu(*out).r(3) && !guest::Cpu(*out).u8(running), "Missing club warning");
    for (unsigned n = 1; n <= 4; ++n) suite.compare(*s, owner::uses_numbers, {.reply = warning, .stop_at = n});
    suite.report(enabled, 68, {split, language, format, dialog});
}
enum class Deal { absent, direct, linked, foreign };
constexpr Word index_of(Deal d) {
    return d == Deal::direct ? 8 : d == Deal::linked ? 3 : 7;
}

auto player_input(Word entry, Deal current, Deal other_deal, Word number = 17) {
    auto s = input(entry);
    guest::Cpu c(*s);
    c.set({{4, person}, {5, club}, {6, 0xff432b00 | (number & 255)}});
    c.put32(toc - 0x7be4, cells);
    c.put32(toc - 0x7be8, cells + 4);
    c.put32(toc - 0x7b7c, cells + 8);
    c.put32(cells, 17);
    c.put32(cells + 4, clubs);
    c.put32(cells + 8, employment);
    c.put32(club, 8);
    c.put32(person, 16);
    c.put32(person + 0x14, player);
    c.put8(player + 14, 0xe9);
    c.put8(person + 0x62, 0x8f);
    c.put32(primary + 4, index_of(current));
    c.put32(secondary + 4, index_of(other_deal));
    c.put8(primary + 0x40, 0xb8);
    c.put8(secondary + 0x40, 47);
    return s;
}
struct Deals {
    Deal current, backup;
    Word valid = 0x467701;
    bool update = false;
    Word operator()(State& s, Word t, unsigned) const {
        guest::Cpu c(s);
        if (t == active || t == alternate) {
            require(c.r(3) == employment && c.r(4) == person, "Contract lookup parameters");
            if (t == active) return current == Deal::absent ? 0 : primary;
            return backup == Deal::absent ? 0 : secondary;
        }
        if (t == role) {
            require(c.r(3) == 0x8f, "Staff role byte");
            return valid;
        }
        if (t == parent) {
            require(c.r(3) == club && !c.r(4) && c.r(5) == 1, "Resolve parent club");
            if (update) c.put32(primary + 4, 3);
            return clubs + 3 * 0x248;
        }
        return alert(s, t, 0x332);
    }
};
void deals() {
    constexpr auto modes = std::array{Deal::absent, Deal::direct, Deal::linked, Deal::foreign};
    const auto matches = [](Deal d) { return d == Deal::direct || d == Deal::linked; };
    for (auto a : modes)
        for (auto b : modes) {
            for (Word flag : {0xabcd0000u, 0x80u, 0xffffffffu}) {
                const Deals reply{a, b, flag};
                auto s = player_input(get, a, b);
                auto out =
                    suite.compare(*s, owner::get_number, {.reply = reply, .mutation = true, .repeat_unobserved = true});
                const Word expected = matches(a) && (flag & 255) ? 0xb8 : matches(b) ? 47 : 0;
                require(guest::Cpu(*out).r(3) == expected, "Resolved squad number");
            }
            auto s = player_input(set, a, b, 0xce);
            auto out = suite.compare(*s, owner::set_number,
                                     {.reply = Deals{a, b, 0}, .mutation = true, .repeat_unobserved = true});
            guest::Cpu c(*out);
            require(c.u8(primary + 0x40) == (matches(a) ? 0xce : 0xb8) &&
                        c.u8(secondary + 0x40) == (!matches(a) && matches(b) ? 0xce : 47),
                    "Updated the wrong squad number");
        }
    for (auto entry : {get, set}) {
        const auto fn = entry == get ? owner::get_number : owner::set_number;
        const Deals trial{Deal::foreign, Deal::foreign};
        auto s = player_input(entry, trial.current, trial.backup);
        for (unsigned n = 1; n <= (entry == get ? 5u : 4u); ++n) suite.compare(*s, fn, {.reply = trial, .stop_at = n});
        for (unsigned reg : {4u, 5u}) {
            auto none = clone(*s);
            guest::Cpu(*none).set(reg, 0);
            suite.compare(*none, fn, {.mutation = true, .repeat_unobserved = true});
        }
        auto change = trial;
        change.update = true;
        auto out = suite.compare(*s, fn, {.reply = change, .mutation = true});
        guest::Cpu c(*out);
        require(entry == get ? c.r(3) == 0xb8 : c.u8(primary + 0x40) == 17, "Stale club index");
        for (Word bad : {toc - 0x7b7c, toc - 0x7be8}) {
            auto damaged = clone(*s);
            guest::Cpu(*damaged).put32(bad, invalid);
            suite.compare(*damaged, fn, {.reply = trial, .fault = true, .repeat_unobserved = true});
        }
    }
}
void limits() {
    for (Word id : {17u, 18u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        auto s = player_input(get, Deal::direct, Deal::absent);
        guest::Cpu(*s).put32(person, id);
        auto out = suite.compare(*s, owner::get_number, {.reply = Deals{Deal::direct, Deal::absent}, .mutation = true});
        require(guest::Cpu(*out).r(3) == (std::int32_t(id) >= 17 ? 0xe9u : 0xb8u), "Temporary player threshold");
    }
    auto s = player_input(get, Deal::direct, Deal::absent);
    suite.compare(*s, owner::get_number,
                  {.reply = [](State& s, Word t, unsigned) -> Word {
                       require((t == active || t == alternate) && !guest::Cpu(s).r(4),
                               "Stale person on observer return");
                       return 0;
                   },
                   .on_write =
                       [](State& s, Effects& e, Word at, unsigned) {
                           if (!e.mutated && at == stack - 0x50) {
                               e.mutated = true;
                               guest::Cpu(s).set(27, 0);
                           }
                       }});
    for (int n : {-128, -51, -50, -1, 0, 49, 50, 51, 127}) {
        const Deals reply{Deal::direct, Deal::absent};
        auto initial = player_input(set, reply.current, reply.backup, Word(n));
        auto result =
            suite.compare(*initial, owner::set_number, {.reply = reply, .mutation = true, .repeat_unobserved = true});
        const bool valid = n >= -50 && n <= 50;
        guest::Cpu c(*result);
        require(c.u8(running) == valid && c.u8(primary + 0x40) == (valid ? std::uint8_t(n) : 0xb8),
                "Signed shirt limit");
        if (n == 51)
            for (unsigned i = 1; i <= 4; ++i)
                suite.compare(*initial, owner::set_number, {.reply = reply, .stop_at = i});
    }
    auto edit = player_input(set, Deal::direct, Deal::absent);
    auto revised = suite.compare(
        *edit, owner::set_number,
        {.reply = Deals{Deal::direct, Deal::absent}, .change = [](State& s, Effects& e, Word at, unsigned) {
             if (!e.mutated && at == primary + 4) {
                 e.mutated = true;
                 guest::Cpu(s).set(31, Word(-37));
             }
         }});
    require(guest::Cpu(*revised).i8(primary + 0x40) == -37, "Updated number during contract lookup");
    suite.report(get, 75, {active, alternate, role, parent});
    suite.report(set, 87, {active, alternate, parent, split, language, format, dialog});
}
} // namespace
void check_numbers() {
    saved_registers();
    competitions();
    deals();
    limits();
}
} // namespace cm::checks::squads
