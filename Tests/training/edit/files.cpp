#include "fixture.hpp"
#include "compat/training/edit/files.hpp"

namespace cm::checks::edit {
namespace {
namespace owner = cm::aot::training::edit;

template <bool Loading> void file() {
    constexpr auto entry = Loading ? load : save;
    constexpr auto action = Loading ? owner::FileAction::load : owner::FileAction::save;
    constexpr auto run = owner::file<action>;
    constexpr Word transfer = Loading ? 0x103d64b0 : 0x103d66a0;
    auto state = input(entry);
    guest::Cpu c(*state);
    for (int n = -128; n < 128; ++n) {
        c.put8(draft + 0x860, n);
        c.put8(draft + 0x861 + 8, 0);
        const auto service = [=](State& s, Word target, unsigned step) -> Word {
            guest::Cpu cpu(s);
            if (step == 1) {
                require(target == transfer && cpu.r(3) == draft + 0x190 + Word(n) * 152 && cpu.r(4) == path,
                        "selected schedule and path");
                cpu.put8(draft + 0x860, 8);
                return 0x4a700 + n;
            }
            require(target == 0x101476e0 && cpu.r(3) == human && cpu.r(4) == path && !cpu.r(5) && cpu.r(6) == 3 &&
                        cpu.u8(draft + 0x861 + 8) == Loading && cpu.u8(draft + 0x86b) == Loading,
                    "file history publication");
            return 0;
        };
        const std::unique_ptr<State> out =
            suite.compare(*state, run, {.reply = service, .mutation = true, .repeat_unobserved = n >= -1 && n <= 1});
        require(out->r<4>(12) == (n != 0) && out->memory.read<1>(draft + 0x86b) == (Loading && n != 0),
                "file status depends only on transfer byte");
    }
    c.put8(draft + 0x860, 1);
    for (unsigned i : {1u, 2u}) suite.compare(*state, run, {.reply = reply, .stop_at = i});
    suite.compare(*state, run, {.reply = reply, .change = [](State& s, Effects& e, Word at, unsigned) {
                                    if (at == toc - 0x7a54 && !e.mutated) {
                                        e.mutated = true;
                                        guest::Cpu(s).put32(fixture + 0x14, other);
                                    }
                                }});
    if constexpr (Loading) {
        suite.compare(*state, run, {.reply = reply, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                        if (at == draft + 0x862 && !e.mutated) {
                                            e.mutated = true;
                                            guest::Cpu(s).put32(toc - 0x7a54, end);
                                            guest::Cpu(s).put32(fixture + 0x14, other);
                                        }
                                    }});
        // A changed selection also uses signed indexing after the load.
        for (auto next : {0, 9, 10, 127, 128, 255}) {
            suite.compare(*state, run,
                          {.reply = [next](State& s, Word, unsigned n) -> Word {
                               if (n == 1) guest::Cpu(s).put8(draft + 0x860, next);
                               return 1;
                           },
                           .mutation = true});
        }
        for (Word off : {0x861u, 0x86bu}) {
            c.set(3, end - off);
            suite.compare(*state, run, {.reply = reply, .fault = true});
        }
    }
    c.set(3, end - 0x860);
    suite.compare(*state, run, {.fault = true});
    c.set(3, draft);
    c.put32(toc - 0x7a54, end);
    suite.compare(*state, run, {.reply = reply, .fault = true});
    c.set(2, 0);
    suite.compare(*state, run, {.reply = reply, .fault = true});
    suite.report(entry, Loading ? 36 : 28, {transfer, 0x101476e0});
}
} // namespace
void check_files() {
    file<true>();
    file<false>();
}
} // namespace cm::checks::edit
