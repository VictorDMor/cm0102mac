#include "compat/zipdir/open.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {
enum class Existing { unavailable, create, update };
struct Source {
    Existing file = Existing::update;
    Word format = 4, count = 3, match = 2, allocated = handle;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        switch (target) {
        case allocate:
            require(c.r(3) == 0xa21f0, "Member allocation size");
            return allocated;
        case file_open:
            require(c.r(3) == path &&
                        (c.r(4) == strings + 0x26 || c.r(4) == strings + 0x1e || c.r(4) == strings + 0x22),
                    "Archive path and mode");
            return file == Existing::update || (file == Existing::create && c.r(4) == strings + 0x22) ? stream : 0;
        case read_directory:
            require(c.r(3) == handle + 28 && c.r(4) == stream, "Open an existing directory");
            c.put8(handle + 28, format);
            c.put8(handle + 29, 0x77);
            c.put32(handle + 32, count);
            return 0;
        case write_directory:
            require(c.r(3) == handle + 28 && c.r(4) == stream && !c.u32(handle + 32) && c.u8(handle + 29) == 0x16,
                    "Create an empty directory");
            return 0;
        case equal:
            require(c.r(3) == handle + 44 + c.r(24) * 264 && c.r(4) == name, "Search names in order");
            return c.r(24) == match ? 0 : UINT32_MAX;
        case copy_name:
            require(c.r(3) == handle + 44 + c.u32(handle + 12) * 264 && c.r(4) == name, "Initialize the selected name");
            c.put8(c.r(3), 0xa8);
            return c.r(3);
        case file_seek:
            require(c.r(3) == stream && (!c.r(5) || (c.r(5) == 2 && !c.r(4))), "Seek to selected member or end");
            return UINT32_MAX;
        case file_tell:
            return 0x123476;
        case message:
            if (c.r(3) == assertion)
                require(c.r(8) == 0x52, "Allocation assertion line");
            else
                require(c.r(3) == errors && c.r(5) == name && (c.r(4) == strings + 0x29 || c.r(4) == strings + 0x44),
                        "Missing or duplicate member message");
            return 0;
        case release:
            require(c.r(3) == allocated, "Release the handle");
            return 3;
        default:
            return 0x11;
        }
    }
};

auto request(Word mode) {
    auto state = member(open_member);
    guest::Cpu c(*state);
    c.set({{3, path}, {4, name}, {5, mode}, {6, 0x1116}, {7, 0x104}});
    c.put32(handle + 16, 19);
    c.put32(handle + 20, 21);
    c.put32(buffered, 73);
    c.put32(available, 71);
    c.put32(cursor, 67);
    return state;
}

void refused() {
    auto state = request(0);
    auto& s = *state;
    guest::Cpu c(s);
    c.set(6, 0x114);
    suite.compare(s, owner::open_member);
    c.set(6, 22);
    Source failure{.allocated = 0};
    auto denied = suite.compare(s, owner::open_member, {.reply = failure, .mutation = true, .repeat_unobserved = true});
    require(!denied->r<4>(12) && !denied->memory.read<1>(running), "Stop after allocation failure");
    for (unsigned n = 1; n <= 5; ++n) suite.compare(s, owner::open_member, {.reply = failure, .stop_at = n});
    c.put32(toc - 0x7bac, fixture - 1);
    suite.compare(s, owner::open_member, {.reply = failure, .fault = true});
}

void requests() {
    for (Word mode : {0u, 1u, 2u, 0xffu, 0x100u, 0x101u}) {
        auto state = request(mode);
        for (auto existing : {Existing::unavailable, Existing::update, Existing::create}) {
            for (Word version : {0u, 1u, 2u, 3u, 4u, 5u, 0xffu}) {
                guest::Cpu c(*state);
                c.set(7, 0x8000 + version);
                for (Word match : {0u, 2u, 4u}) {
                    Source transfer{existing, version, 3, match};
                    auto result = suite.compare(*state, owner::open_member,
                                                {.reply = transfer, .mutation = true, .repeat_unobserved = true});
                    const bool create = existing == Existing::create && (mode & 255) == 1;
                    const bool open = existing == Existing::update || create;
                    const bool present = !create && match < 3;
                    const bool success = open && (version == 3 || version == 4) && (present == ((mode & 255) == 0));
                    guest::Cpu live(*result);
                    require(live.r(3) == (success ? handle : 0u), "Mode, format and name determine success");
                    require(!live.u32(buffered) && !live.u32(available) && !live.u32(cursor), "Reset both windows");
                    if (!success) continue;
                    require(!live.u32(handle + 8) && !live.u32(handle + 16) && !live.u32(handle + 20),
                            "Reset position and compression state");
                    const auto index = present ? match : create ? 0u : 3u;
                    require(live.u32(handle + 12) == index, "Selected directory index");
                    if (!present) {
                        const auto row = handle + 36 + index * 264;
                        require(live.u32(row) == 0x123476 && !live.u32(row + 4) && live.u8(row + 8) == 0xa8 &&
                                    live.u32(handle + 32) == index + 1,
                                "Append metadata");
                    }
                }
            }
        }
    }
    for (Word mode : {0u, 1u}) {
        auto state = request(mode);
        auto& s = *state;
        for (auto transfer : {Source{.file = Existing::unavailable}, Source{.format = 2}, Source{.match = 2},
                              Source{.match = 9}, Source{.file = Existing::create}}) {
            const auto before = suite.totals.at(open_member).calls;
            suite.compare(s, owner::open_member, {.reply = transfer});
            const auto calls = suite.totals.at(open_member).calls - before;
            for (unsigned at = 2; at <= calls; ++at)
                suite.compare(s, owner::open_member, {.reply = transfer, .stop_at = at, .repeat_unobserved = true});
        }
    }
}

void capacity() {
    auto state = request(1);
    auto& s = *state;
    s.memory.map(handle + 36 + 998 * 264, 528);
    for (Word n : {998u, 999u, 1000u}) {
        Source source{.count = n, .match = UINT32_MAX};
        auto result = suite.compare(s, owner::open_member, {.reply = source});
        require(result->r<4>(12) == (n == 998 ? handle : 0), "Leave the last physical slot unused");
    }
    Source source{.match = UINT32_MAX};
    auto changed =
        suite.compare(s, owner::open_member, {.reply = source, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                                  if (at == handle + 36 + 3 * 264 && !e.mutated) {
                                                      e.mutated = true;
                                                      s.memory.write<4>(handle + 12, 2);
                                                  }
                                              }});
    require(!changed->memory.read<4>(record + 4), "Reload index before clearing the length");
    auto live =
        suite.compare(s, owner::open_member, {.reply = source, .change = [](State& s, Effects& e, Word at, unsigned) {
                                                  if (at == handle + 32 && !e.mutated) {
                                                      e.mutated = true;
                                                      s.memory.write<4>(handle + 32, 1);
                                                  }
                                              }});
    require(live->memory.read<4>(handle + 12) == 1, "Reread count while searching names");
    source.count = 99;
    suite.compare(s, owner::open_member, {.reply = source, .fault = true});
    source.allocated = fixture - 64;
    suite.compare(s, owner::open_member, {.reply = source, .fault = true});
    guest::Cpu c(s);
    c.set(2, fixture);
    suite.compare(s, owner::open_member, {.fault = true});
    c.set(1, stack - 0x1000 + 20);
    suite.compare(s, owner::open_member, {.fault = true});
}
} // namespace

void check_open() {
    refused();
    requests();
    capacity();
    suite.report(open_member, 210,
                 {allocate, split, context, message, dialog, file_open, release, read_directory, write_directory,
                  file_close, equal, copy_name, file_seek, file_tell});
}
} // namespace cm::checks::zip
