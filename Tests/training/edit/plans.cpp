#include "fixture.hpp"
#include "compat/training/edit/club.hpp"

namespace cm::checks::edit {
namespace {
namespace owner = cm::aot::training::edit;
constexpr Word copy = 0x10771110, lookup = 0x103d42b0;
constexpr Word session_cell = stack + 0x18;
constexpr Word fields[]{0, 0x15, 0x16, 0x18, 0x1c, 0x1d, 0x20, 0x24, 0x28, 0x2c, 0x94, 0x95};

Word move_bytes(State& s) {
    guest::Cpu c(s);
    const auto length = c.r(5);
    require(length == 5 || length == 12 || length == 101, "unexpected byte field");
    if (c.r(3))
        for (Word n = 0; n < length; ++n) c.put8(c.r(3) + n, c.u8(c.r(4) + n));
    return c.r(3);
}
Word club_service(State& s, Word target, unsigned n) {
    guest::Cpu c(s);
    if (target == copy) return move_bytes(s);
    if (target == lookup) {
        require(c.r(5) < 10, "extra schedule copied");
        return plans + 152 * c.r(5);
    }
    if (target == 0x10773320)
        require(c.r(3) == draft + 0x190 && c.r(4) == 0x108b9324 && c.r(5) == 0x108b930c && c.r(6) == 152 &&
                    c.r(7) == 11,
                "schedule array shape");
    if (target == 0x103d2690) require(c.r(4) && c.r(5) <= 255, "assignment arguments");
    return 0x17300 + n;
}

void verify_copy(const State& initial, const State& result, Word from, Word to) {
    auto expected = initial.memory.copy_out(from, 152);
    for (auto offset : {0x1e, 0x1f, 0x92, 0x93, 0x96, 0x97}) expected[offset] = initial.memory.read<1>(to + offset);
    require(result.memory.copy_out(to, 152) == expected, "schedule value or padding");
}
void replace_plan() {
    auto state = input(replace);
    guest::Cpu c(*state);
    c.set(4, plans);
    for (int n = -1; n <= 10; ++n) {
        c.put8(draft + 0x860, n);
        const auto out =
            suite.compare(*state, owner::replace, {.reply = club_service, .mutation = true, .repeat_unobserved = true});
        verify_copy(*state, *out, plans, draft + 0x190 + 152 * n);
        require(out->r<4>(12) == draft + n && out->memory.read<1>(draft + 0x861 + n) == 1 &&
                    out->memory.read<1>(draft + 0x86b) == 1,
                "replacement publication");
    }
    c.put8(draft + 0x860, 2);
    for (unsigned n = 1; n <= 3; ++n) suite.compare(*state, owner::replace, {.reply = club_service, .stop_at = n});
    for (int delta : {-15, -1, 0, 1, 7, 21}) {
        c.set(4, draft + 0x190 + 2 * 152 + delta);
        suite.compare(*state, owner::replace, {.reply = club_service, .mutation = true});
    }
    c.set(4, plans);
    for (unsigned n = 1; n <= 3; ++n) {
        c.put8(draft + 0x861 + 7, 0);
        const auto out = suite.compare(*state, owner::replace,
                                       {.reply =
                                            [n](State& s, Word, unsigned step) {
                                                if (step == n) guest::Cpu(s).put8(draft + 0x860, 7);
                                                return move_bytes(s);
                                            },
                                        .mutation = true});
        require(out->r<4>(12) == draft + 7 && out->memory.read<1>(draft + 0x861 + 7) == 1, "changed selection");
    }
    suite.compare(*state, owner::replace,
                  {.reply = club_service, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                       if (!e.mutated && at == draft + 0x190 + 2 * 152 + 0x94) {
                           e.mutated = true;
                           guest::Cpu(s).put8(plans + 0x95, 0x84);
                       }
                   }});
    for (auto offset : fields) {
        c.set({{3, draft}, {4, end - offset}});
        suite.compare(*state, owner::replace, {.reply = reply, .fault = true});
        const auto partial = end - offset - 0x190 - 12 * 152;
        c.set({{3, partial}, {4, plans}});
        c.put8(partial + 0x860, 12);
        suite.compare(*state, owner::replace, {.reply = reply, .fault = true});
    }
    for (Word size : {0x860u, 0x861u, 0x86bu}) {
        c.set(3, end - size);
        suite.compare(*state, owner::replace, {.reply = reply, .fault = true});
    }
    suite.report(replace, 62, {copy});
}

template <bool Opening> void partial_plans(State& state) {
    constexpr auto run = Opening ? owner::open : owner::apply;
    for (Word offset : fields) {
        auto partial = [offset](State&, Word target, unsigned) -> Word { return target == lookup ? end - offset : 0; };
        suite.compare(state, run, {.reply = partial, .fault = true});
    }
}

void opening() {
    auto state = input(create);
    guest::Cpu c(*state);
    c.set(4, club);
    c.put32(other + 0x86c, club);
    auto out = suite.compare(*state, owner::open, {.reply = club_service, .mutation = true, .repeat_unobserved = true});
    for (unsigned i = 0; i < 10; ++i) {
        verify_copy(*state, *out, plans + i * 152, draft + 0x190 + i * 152);
        require(!out->memory.read<1>(draft + 0x861 + i), "uncleared draft flag");
    }
    const auto spare = draft + 0x190 + 10 * 152;
    require(out->memory.copy_out(spare, 152) == state->memory.copy_out(spare, 152) &&
                !out->memory.read<1>(draft + 0x860) && !out->memory.read<1>(draft + 0x86b) && out->r<4>(12) == draft,
            "draft initialization");
    for (unsigned n = 1; n <= 44; ++n) suite.compare(*state, owner::open, {.reply = club_service, .stop_at = n});
    for (auto offset : fields) {
        auto changed = suite.compare(
            *state, owner::open, {.reply = club_service, .on_write = [offset](State& s, Effects& e, Word at, unsigned) {
                                      if (!e.mutated && at == draft + 0x190 + offset) {
                                          e.mutated = true;
                                          guest::Cpu(s).put32(session_cell, other);
                                      }
                                  }});
        require(changed->r<4>(12) == other, "stale constructor destination");
    }
    suite.compare(*state, owner::open, {.reply = club_service, .change = [](State& s, Effects& e, Word at, unsigned) {
                                            if (!e.mutated && at == plans + 0x1c) {
                                                e.mutated = true;
                                                guest::Cpu(s).put32(fixture + 0x10, other);
                                                guest::Cpu(s).put32(club + 0x90, 0x834);
                                            }
                                        }});
    partial_plans<true>(*state);
    c.set(3, end - 0x86c);
    suite.compare(*state, owner::open, {.reply = reply, .fault = true});
    c.set(3, draft);
    for (auto address : {end, end - 0x90}) {
        c.set(4, address);
        suite.compare(*state, owner::open, {.reply = reply, .fault = true});
    }
    c.set(2, 0);
    suite.compare(*state, owner::open, {.fault = true});
    suite.report(create, 126, {0x10773320, 0x10738c00, 0x103d3ce0, lookup, copy, 0x103d3eb0});
}

void applying() {
    auto state = input(apply);
    guest::Cpu c(*state);
    for (unsigned i = 0; i < 10; ++i) c.put8(draft + 0x861 + i, 0);
    for (auto stride : {0u, 2u, 1u}) {
        for (unsigned i = 0; i < 50; ++i) c.put32(draft + i * 8, stride && i % stride == 0 ? 0x80000001 + i : 0);
        const auto out =
            suite.compare(*state, owner::apply, {.reply = club_service, .mutation = true, .repeat_unobserved = true});
        for (unsigned i = 0; i < 10; ++i) verify_copy(*state, *out, draft + 0x190 + i * 152, plans + i * 152);
        require(out->r<4>(12) == 1, "apply result");
    }
    for (unsigned n = 1; n <= 91; ++n) suite.compare(*state, owner::apply, {.reply = club_service, .stop_at = n});
    suite.compare(*state, owner::apply, {.reply = club_service, .change = [](State& s, Effects& e, Word at, unsigned) {
                                             if (!e.mutated && at == draft + 4) {
                                                 e.mutated = true;
                                                 guest::Cpu(s).put32(draft + 8, 0);
                                                 guest::Cpu(s).put32(draft + 0x86c, other);
                                                 guest::Cpu(s).put32(fixture + 0x10, other);
                                             }
                                         }});
    partial_plans<false>(*state);
    c.set(3, end - 0x86c);
    suite.compare(*state, owner::apply, {.fault = true});
    c.set(3, draft);
    c.put32(draft + 0x86c, end - 0x90);
    suite.compare(*state, owner::apply, {.fault = true});
    c.set(2, 0);
    suite.compare(*state, owner::apply, {.fault = true});
    suite.report(apply, 83, {lookup, copy, 0x103d2690, 0x103d27a0});
}
} // namespace

void check_plans() {
    replace_plan();
    opening();
    applying();
}
} // namespace cm::checks::edit
