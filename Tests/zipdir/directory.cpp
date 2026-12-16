#include "compat/zipdir/directory.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {

void read_cases() {
    auto state = input(read_directory);
    guest::Cpu c(*state);
    for (Word version : {0u, 1u, 2u, 3u, 4u, 20u, 255u}) {
        for (Word returned : {0u, 1u, 250u, 1000u, UINT32_MAX}) {
            const bool legacy = version == 1 || version == 2;
            auto transfer = [=](State& s, Word target, unsigned count) -> Word {
                guest::Cpu live(s);
                require(target == file_read && live.r(6) == stream, "Directory stream");
                if (count == 1) {
                    require(live.r(3) == directory && live.r(4) == 8 && live.r(5) == 1, "Directory signature");
                    live.put8(directory, version);
                    return 1;
                }
                require(count == 2 && live.r(3) == directory + 8 && live.r(4) == 264 &&
                            live.r(5) == (legacy ? 250 : 1000),
                        "Directory table layout");
                live.put8(directory + 8, 0xd8);
                return returned;
            };
            const auto result = suite.compare(*state, owner::read_directory,
                                              {.reply = transfer, .mutation = true, .repeat_unobserved = true});
            require(result->r<4>(12) == (returned != 0) && result->memory.read<1>(directory + 8) == 0xd8 &&
                        result->memory.read<1>(directory) == (legacy ? version + 2 : version),
                    "A short directory read preserves changes");
        }
    }
    auto failure = [](State&, Word, unsigned) -> Word { return 0; };
    auto empty = suite.compare(*state, owner::read_directory, {.reply = failure});
    require(!empty->r<4>(12), "Missing directory signature");
    for (unsigned i : {1u, 2u}) suite.compare(*state, owner::read_directory, {.reply = reply, .stop_at = i});
    c.put8(directory, 1);
    const auto changed = suite.compare(*state, owner::read_directory,
                                       {.reply = reply, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                            if (at == directory && !e.mutated) {
                                                e.mutated = true;
                                                s.memory.write<1>(at, 2);
                                            }
                                        }});
    require(changed->memory.read<1>(directory) == 4, "Reload the version after upgrading a legacy table");
    c.set(3, fixture - 1);
    suite.compare(*state, owner::read_directory, {.reply = reply, .fault = true});
    c.set(1, stack - 0x1000 + 8);
    suite.compare(*state, owner::read_directory, {.fault = true});
    suite.report(read_directory, 49, {file_read});
}

void write_cases() {
    auto state = input(write_directory);
    for (Word returned : {0u, 1u, 0x80001111u, UINT32_MAX}) {
        auto transfer = [returned](State& s, Word target, unsigned count) -> Word {
            guest::Cpu live(s);
            require(count == 1 && target == file_write && live.r(3) == directory && live.r(4) == 264008 &&
                        live.r(5) == 1 && live.r(6) == stream,
                    "One complete directory per write");
            return returned;
        };
        auto result = suite.compare(*state, owner::write_directory,
                                    {.reply = transfer, .mutation = true, .repeat_unobserved = true});
        require(result->r<4>(12) == returned, "Directory write returns the stream result");
    }
    suite.compare(*state, owner::write_directory, {.stop_at = 1});
    suite.compare(*state, owner::write_directory,
                  {.reply = reply, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                       if (at == stack - 0x40 && !e.mutated) {
                           e.mutated = true;
                           s.memory.write<4>(at, 0);
                       }
                   }});
    guest::Cpu c(*state);
    c.set(1, stack + 0x800 - 8);
    suite.compare(*state, owner::write_directory, {.fault = true});
    c.set(1, stack - 0x1000 + 8);
    suite.compare(*state, owner::write_directory, {.fault = true});
    suite.report(write_directory, 12, {file_write});
}
} // namespace

void check_directory() {
    read_cases();
    write_cases();
}
} // namespace cm::checks::zip
