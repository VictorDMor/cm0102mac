#include "fixture.hpp"
#include "cases.hpp"
#include "startup.hpp"
#include "support/required_file.hpp"
#include "compat/training/lifecycle.hpp"
#include "tape.hpp"
#include "compat/training/archive.hpp"

namespace cm::checks::training {
void check_lifecycle() {
    const auto create = owner::construct, destroy = owner::destroy;
    for (unsigned length : {0u, 1u, 2u, 14u, 15u})
        for (Word source : {0u, out})
            for (Word loaded : {0u, 0x100u, 1u, 0xfeffu})
                for (unsigned retries : {0u, 1u, 2u}) {
                    auto s = startup(length, source);
                    auto result = compare(*s, create, {.reply = Startup{retries, length, loaded}, .mutation = true});
                    guest::Cpu c(*result);
                    require(c.r(3) == task && !c.u32(task + 0x632c) && !c.u32(task + 0x6330) && !c.u32(task + 0x6334) &&
                                c.u16(task + 0x67b8) == (source && (loaded & 255) ? 0x5678 : 0),
                            "load or defaults");
                }
    auto s = startup(5, out);
    // The schedules can resume in a different frame. Restore the
    // original one before the manager finishes loading.
    auto moved = compare(*s, create, {.reply = [](State& st, Word target, unsigned n) {
        guest::Cpu c(st);
        if (target == read_manager) {
            require(c.r(3) == task + 0x8000 && c.r(4) == out, "Lost redirected manager");
            c.set(1, stack - 0x350);
            return Word{1};
        }
        auto value = Startup{0, 5, 1}(st, target, n);
        if (target == make_schedules) redirect_manager(st, task + 0x8000);
        return value;
    }});
    require(guest::Cpu(*moved).r(3) == task && guest::Cpu(*moved).u32(task + 0x632c) == 0xffffffff,
            "Lost manager frame");
    // The stream comparison precedes publication of the empty arrays.
    compare(*s, create, {.reply = Startup{0, 5, 1}, .on_write = [](State& st, Effects& e, Word at, unsigned) {
                             if (!e.mutated && at == task + 0x6330) {
                                 e.mutated = true;
                                 guest::Cpu(st).set_cr(0, 2);
                             }
                         }});
    check_handled_lookup(lookup_name, popup, Startup{1, 5, 1},
                         [&](const Reply& reply) { compare(*s, create, {.reply = reply}); });
    compare(*s, create, {.reply = [](State& st, Word target, unsigned n) {
        if (target == lookup_name) guest::Cpu(st).set(27, 0);
        return Startup{0, 5, 1}(st, target, n);
    }});
    for (unsigned i = 1; i <= 10; ++i) compare(*s, create, {.reply = Startup{1, 5, 0}, .stop_at = i});
    compare(*s, create, {.reply = Startup{0, 5, 1}, .repeat_unobserved = true});
    compare(*s, create, {.reply = Startup{0, 16, 1}, .change = [](State& st, Effects& e, Word at, unsigned) {
                             if (at == stack - 0x350 + 0x49 && !e.mutated) {
                                 e.mutated = true;
                                 guest::Cpu(st).put8(at, 0);
                             }
                         }});
    guest::Cpu c(*s);
    c.put32(toc - 0x4c74, fixture + 0x1fff4);
    compare(*s, create, {.reply = Startup{0, 5, 0}, .fault = true});
    c.put32(toc - 0x4c70, 0);
    compare(*s, create, {.reply = Startup{0, 5, 0}, .fault = true});
    c.set(1, stack + 0xff0);
    compare(*s, create, {.fault = true});
    {
        // The save-load trace consumes five old bytes and a terminator at
        // sp+0x59. The first lookup writes its result over part of that tail.
        // A retry must read those bytes again, past the length-prefixed name.
        auto stale = startup(16, out);
        const std::vector<std::uint8_t> tail{0x91, 0x2d, 0x5f, 0x85, 0x23, 0, 0, 0};
        stale->memory.copy_in(stack - 0x350 + 0x59, tail);
        const auto lookup = [tail](State& st, Word target, unsigned n) {
            if (target == lookup_name) {
                guest::Cpu c(st);
                auto expected = tail;
                if (n == 6) {
                    expected[3] = expected[4] = 0x77;
                    expected[5] = expected[6] = 0x88;
                }
                const Word length = n == 2 ? 5 : 7;
                const auto name = c.r(5);
                require((n == 2 || n == 6) && c.u8(name) == 32 && c.r(12) == c.sp() + 0x59 + length &&
                            c.r(11) == name + 33 + length * 2,
                        "changed training lookup scan or name length");
                for (Word i = 0; i < length; ++i)
                    require(c.u8(name + 33 + i * 2) == expected[i] && c.u8(name + 34 + i * 2) == 35 + i * 2,
                            "lost training lookup stack bytes");
            }
            return Startup{1, 16, 1}(st, target, n);
        };
        compare(*stale, create, {.reply = lookup, .mutation = true, .repeat_unobserved = true});
    }
    {
        auto unterminated = startup(16, 0);
        isolated::check_unterminated_lookup(*unterminated, [&](State& state) {
            return compare(state, create, {.reply = Startup{0, 16, 0}, .fault = true});
        });
    }
    report(create_manager, 106,
           {make_schedules, lookup_name, localize, popup, read_manager, allocation, coach_init, defaults_entry});
    const auto response = [](State& st, Word t, unsigned n) {
        guest::Cpu d(st);
        if (t == delete_schedules)
            require(d.r(3) == task && d.r(4) == destructor && d.r(5) == 152 && d.r(6) == 167, "schedule destruction");
        if (t == delete_manager) require(d.r(3) == task, "manager deletion");
        if (t == deallocate) d.put8(d.r(3), 0xcc);
        return reply(st, t, n);
    };
    for (Word rows : {0u, table})
        for (Word pointers : {0u, assignments})
            for (int flag : {-32768, -1, 0, 1, 2, 32767}) {
                auto state = input(destroy_manager);
                guest::Cpu d(*state);
                d.set(4, 0xbeef0000 | std::uint16_t(flag));
                d.put32(toc - 0x6220, destructor);
                d.put32(task + 0x6328, pointers);
                d.put32(task + 0x632c, rows);
                auto result = compare(*state, destroy, {.reply = response, .mutation = true});
                require(result->r<4>(12) == task && !result->memory.read<4>(task + 0x6328) &&
                            !result->memory.read<4>(task + 0x632c),
                        "released manager storage");
                if (flag == 1 && rows && pointers) {
                    for (unsigned i = 1; i <= 4; ++i) compare(*state, destroy, {.reply = response, .stop_at = i});
                    compare(*state, destroy,
                            {.reply = response, .change = [](State& st, Effects& e, Word at, unsigned) {
                                 if (at == task + 0x632c && !e.mutated) {
                                     e.mutated = true;
                                     guest::Cpu(st).put32(at, 0);
                                 }
                             }});
                }
            }
    auto empty = input(destroy_manager);
    compare(*empty, destroy, {.reply = response, .on_write = mark_empty});
    empty->wr<4>(12, 0);
    compare(*empty, destroy);
    empty->wr<4>(12, 0x34506000);
    compare(*empty, destroy, {.fault = true});
    report(destroy_manager, 36, {deallocate, delete_schedules, delete_manager});
}

void check_partial_transfers(const State& source, bool reading, Rewrite run) {
    struct Section {
        Word at, length;
        unsigned read_at, write_at;
    };
    Word offset = 0;
    for (const auto& block : std::array<Section, 6>{{{assignments, 9 * 8, 3, 2},
                                                     {task + 0x67b8, 2, 4, 3},
                                                     {task, 167 * 152, 5, 4},
                                                     {task + 0x6334, 4, 6, 5},
                                                     {table, 12 * 8, 8, 6},
                                                     {task + 0x6338, 96 * 12, 9, 7}}}) {
        const unsigned n = reading ? block.read_at : block.write_at;
        const auto from = reading ? tape + offset : block.at, to = reading ? block.at : tape + offset;
        for (Word sent : std::set<Word>{0u, 1u, block.length / 2, block.length - 1}) {
            auto expected = source.memory.copy_out(to, block.length);
            const auto bytes = source.memory.copy_out(from, sent);
            std::copy(bytes.begin(), bytes.end(), expected.begin());
            const ArchiveScript script{.loading = reading, .fail_at = n, .trim = block.length - sent};
            const auto result = compare(source, run,
                                        {.reply =
                                             [&](State& st, Word target, unsigned i) {
                                                 if (i > n)
                                                     require(target == 0x10739890 || target == 0x10768810 ||
                                                                 target == 0x1077b720 || target == 0x10769b60,
                                                             "continued after short transfer");
                                                 return script(st, target, i);
                                             },
                                         .mutation = true});
            require(!result->r<4>(12) && result->memory.read<4>(length_cell) == offset + sent &&
                        !result->memory.read<1>(closed) && !result->memory.read<1>(running) &&
                        result->memory.copy_out(to, block.length) == expected,
                    "short training transfer boundary");
        }
        if (block.at == assignments || block.at == table)
            for (bool matching : {false, true}) {
                const auto result =
                    compare(source, run,
                            {.reply = ArchiveScript{.loading = reading, .change_at = n, .match_change = matching},
                             .mutation = true});
                require(result->r<4>(12) == matching && result->memory.read<1>(closed) == matching &&
                            result->memory.read<1>(running) == matching,
                        "live row count did not govern continuation");
            }
        offset += block.length;
    }
}

void check_archive() {
    const auto read = owner::transfer<true>, write = owner::transfer<false>;
    for (Word players : {0u, 1u, 4u, 11u, 64u})
        for (Word rows : {0u, 1u, 2u, 10u, 67u})
            for (Word seed : {0u, 0x20261216u}) {
                auto initial = archive_case(write_manager, players, rows, seed);
                auto written = compare(*initial, write, {.reply = ArchiveScript{false}, .mutation = true});
                auto load = archive_case(read_manager, players, rows, seed + 3);
                Word cursor = 0;
                const auto block = [&](Word at, Word bytes) {
                    if (bytes) {
                        const auto expected = initial->memory.copy_out(at, bytes);
                        require(expected == written->memory.copy_out(tape + cursor, bytes),
                                "serialized training block");
                        load->memory.copy_in(tape + cursor, expected);
                        cursor += bytes;
                    }
                };
                block(assignments, 8 * players);
                block(task + 0x67b8, 2);
                block(task, 167 * 152);
                block(task + 0x6334, 4);
                block(table, 8 * rows);
                block(task + 0x6338, 96 * 12);
                auto loaded = compare(*load, read, {.reply = ArchiveScript{true}, .mutation = true});
                for (const auto* state : {written.get(), loaded.get()}) {
                    require(state->r<4>(12) == 1 && state->memory.read<4>(length_cell) == cursor &&
                                state->memory.read<1>(closed) == 1 && state->memory.read<1>(running) == 1,
                            "training section completion");
                }
                require(loaded->memory.read<4>(task + 0x6330) == rows && loaded->memory.read<4>(task + 0x6334) == rows,
                        "capacity restored as usage");
                const auto same = [&](Word at, Word bytes) {
                    if (bytes)
                        require(initial->memory.copy_out(at, bytes) == loaded->memory.copy_out(at, bytes),
                                "training round trip");
                };
                same(task, 0x6328);
                same(assignments, 8 * players);
                same(table, 8 * rows);
                same(task + 0x6338, 0x482);
            }
    for (bool reading : {true, false}) {
        const Word entry = reading ? read_manager : write_manager;
        const auto run = reading ? read : write;
        auto s = archive_case(entry, 9, 12, 11);
        const unsigned last = reading ? 10 : 8;
        for (unsigned i = 1; i <= last; ++i) {
            compare(*s, run, {.reply = ArchiveScript{reading}, .stop_at = i});
            if (i == last) break;
            for (bool excess : {false, true}) {
                const ArchiveScript script{reading, i, excess};
                auto failed = compare(*s, run, {.reply = script, .mutation = true});
                require(!failed->r<4>(12) && !failed->memory.read<1>(running) && !failed->memory.read<1>(closed),
                        "unexpected successful archive or close on failure");
                if (i == 3)
                    for (unsigned j = 1; j <= 4; ++j) compare(*s, run, {.reply = script, .stop_at = i + j});
            }
        }
        check_partial_transfers(*s, reading, run);
        compare(*s, run, {.reply = ArchiveScript{reading}, .repeat_unobserved = true});
        compare(*s, run, {.reply = ArchiveScript{reading}, .change = [](State& st, Effects& e, Word at, unsigned) {
                              if (at == task + 0x6334 && !e.mutated) {
                                  e.mutated = true;
                                  guest::Cpu(st).put32(at, 11);
                              }
                          }});
        guest::Cpu c(*s);
        c.set(4, 0);
        compare(*s, run, {.reply = ArchiveScript{reading}});
        c.set(4, stream);
        c.set(3, 0x71710000);
        compare(*s, run, {.reply = ArchiveScript{reading}, .fault = true});
        c.set(3, task);
        c.put32(toc - 0x74d4, 0);
        compare(*s, run, {.reply = ArchiveScript{reading}, .fault = true});
        std::set<Word> deps{open_section, close_section, reading ? read_rows : write_rows, 0x10739890, 0x10768810,
                            0x1077b720,   0x10769b60};
        if (reading) {
            deps.insert(alloc);
            for (Word cap : {0xffffffffu, 0x20000000u, 0x80000001u}) {
                auto wrap = archive_case(entry, 1, cap, 2);
                compare(*wrap, run, {.reply = ArchiveScript{true, 7}, .mutation = true});
            }
            // A wrapped allocation can succeed. Stop before any attempt
            // to copy the (unwrapped) record count into the tiny allocation.
            for (bool positions : {false, true}) {
                constexpr Word huge = 0x20000001;
                auto test = archive_case(entry, positions ? 1 : huge, positions ? huge : 0, 2);
                const auto interrupted =
                    compare(*test, run, {.reply = ArchiveScript{true}, .stop_at = positions ? 8u : 3u});
                require(interrupted->r<4>(12) == (positions ? table : assignments) && interrupted->r<4>(16) == 8 &&
                            interrupted->r<4>(20) == huge &&
                            interrupted->memory.read<4>(allocations) == (positions ? 2u : 1u),
                        "wrapped allocation changed transfer arguments");
            }
            auto wrap = archive_case(entry, 0x20000001u, 0, 2);
            compare(*wrap, run, {.reply = ArchiveScript{true, 2}, .mutation = true});
        } else {
            auto w = archive_case(entry, 4, 3, 3);
            guest::Cpu z(*w);
            z.put32(task + 0x632c, 0);
            compare(*w, run, {.reply = ArchiveScript{false}, .mutation = true});
            z.put32(task + 0x632c, table);
            z.put32(task + 0x6334, 0);
            compare(*w, run, {.reply = ArchiveScript{false}, .mutation = true});
        }
        report(entry, reading ? 308 : 249, deps);
    }
}
} // namespace cm::checks::training
