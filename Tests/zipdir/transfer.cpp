#include "compat/zipdir/transfer.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {
constexpr Word reserve_names = 0x10775130, free_names = 0x10775170;
constexpr Word first = 0x10739690, next = 0x107397d0, end = 0x107156a0;
constexpr Word folder = fixture + 0xc20, names = fixture + 0x120003;
constexpr Word members = fixture + 0xcc0, reads = members + 4, writes = members + 8, closed = members + 12;
constexpr Word packed = stack - 0x4d0 + 0x38, extracted = stack - 0x170 + 0x38;

auto transfer_input(Word entry) {
    auto state = member(entry);
    guest::Cpu c(*state);
    c.set({{3, path}, {4, folder}, {5, name}, {6, 0x115}, {7, 0x104}});
    return state;
}

struct Files {
    Word count = 1, chunks = 1, last_read = 0, source = stream, archive = handle, selected = 1, list = 1,
         storage = names, first_slot = 0;
    bool spoil_stream = false;
    Word operator()(State& s, Word target, unsigned) const {
        guest::Cpu c(s);
        const auto i = c.u32(members);
        switch (target) {
        case reserve_names:
            require(c.r(3) == 256000, "Reserve 1000 filenames");
            return storage;
        case free_names:
            require(c.r(3) == names, "Release the filename table");
            if (spoil_stream) c.set(24, stream);
            return 0;
        case list_names:
            require(c.r(3) == path && c.r(4) == names, "Populate the filename table");
            return list;
        case matches:
            require(c.r(3) == name && c.r(4) == names + c.r(25) * 256, "Filter every filename");
            return c.r(25) - first_slot < count ? selected : 0;
        case first:
            require(c.r(3) == packed + 0x54 && c.r(4) == packed + 0x154 && !c.r(5), "Search for the first source");
            return count ? 0x100 : 0x80;
        case next:
            require(c.r(3) == packed + 0x154, "Find the next source");
            return i < count ? 0x100 : 1;
        case end:
            require(i == count && c.r(3) == packed + 0x154, "Finish the directory search");
            return 0;
        case make_path:
            require(!c.r(4) && c.r(5) == folder && !c.r(7), "Build a path in the requested folder");
            return c.r(3);
        case file_open:
            require((c.r(3) == packed + 0x54 && c.r(4) == strings + 0x26) ||
                        (c.r(3) == extracted + 4 && c.r(4) == strings + 0x6e),
                    "File direction");
            return source;
        case open_member:
            require(c.r(3) == path, "Open member in requested archive");
            if (c.r(5))
                require(c.r(4) == packed + 0x154 && c.r(5) == 1 && c.r(6) == 0x115 && c.r(7) == 0x104,
                        "Append discovered file");
            else
                require(c.r(4) == names + (first_slot + i) * 256 && c.r(6) == 0x15 && c.r(7) == 4,
                        "Read selected member");
            c.put32(members, i + 1);
            c.put32(reads, 0);
            return archive;
        case file_read:
        case read_member: {
            const auto cell = target == file_read ? packed : extracted;
            const auto block = c.u32(cell);
            require(c.r(3) == block + (target == file_read ? 0x40764u : 0x714a4u) && c.r(4) == 1 && c.r(5) == 200000 &&
                        c.r(6) == (target == file_read ? stream : block),
                    "Read into the complementary buffer");
            const auto n = c.u32(reads);
            c.put32(reads, n + 1);
            if (n == chunks) return last_read;
            c.put8(c.r(3), 0x70 + n);
            return n ? 13u : 200000u;
        }
        case file_write:
        case write_member: {
            const auto block = c.u32(target == file_write ? extracted : packed);
            require(c.r(3) == block + (target == file_write ? 0x714a4u : 0x40764u) && c.r(4) == 1 &&
                        c.r(5) == (c.u32(reads) == 1 ? 200000u : 13u) &&
                        c.r(6) == (target == file_write ? stream : block),
                    "Write the exact byte count returned");
            c.put32(writes, c.u32(writes) + 1);
            return 0;
        }
        case file_close:
            require(c.r(3) == stream, "Close the external stream");
            return 0;
        case close_member:
            require(c.r(3) == packed || c.r(3) == extracted, "Close through the frame cell");
            c.put32(c.r(3), 0);
            c.put32(closed, c.u32(closed) + 1);
            return 0;
        case message:
            require(c.r(8) == 0x31d || c.r(8) == 0x325, "Packing error location");
            return 0;
        default:
            return 0x118;
        }
    }
};

void later_failures(Word entry, Rewrite rewrite) {
    auto state = transfer_input(entry);
    for (Word failure : {file_open, open_member}) {
        auto later = [=](State& s, Word target, unsigned n) -> Word {
            const Word result = Files{.count = 2}(s, target, n);
            if (target == failure && s.memory.read<4>(closed)) return 0;
            return result;
        };
        const auto result =
            suite.compare(*state, rewrite, {.reply = later, .mutation = true, .repeat_unobserved = true});
        const bool skipped = entry == unpack && failure == open_member;
        const auto closes = entry == unpack && failure == file_open ? 2u : 1u;
        require(result->r<4>(12) == skipped && result->memory.read<4>(writes) == 1 &&
                    result->memory.read<4>(closed) == closes && result->memory.read<1>(running) == (entry == unpack),
                "Second member failure preserves the first transfer and cleans up the right handles");
    }
}

void packing() {
    later_failures(pack, owner::pack);
    auto state = transfer_input(pack);
    auto& s = *state;
    for (Word found : {0u, 1u, 2u, 3u})
        for (Word chunks : {0u, 1u, 2u})
            for (Word stop : {0u, 0x80000000u, UINT32_MAX}) {
                const Files source{.count = found, .chunks = chunks, .last_read = stop};
                auto result =
                    suite.compare(s, owner::pack, {.reply = source, .mutation = true, .repeat_unobserved = true});
                guest::Cpu live(*result);
                require(live.r(3) == (found != 0) && live.u32(members) == found && live.u32(writes) == chunks * found &&
                            live.u32(closed) == found && live.u8(running),
                        "Pack each source even after short writes");
            }
    for (Files source : {Files{}, Files{.source = 0}, Files{.archive = 0}}) {
        const auto before = suite.totals.at(pack).calls;
        auto result = suite.compare(s, owner::pack, {.reply = source});
        const auto calls = suite.totals.at(pack).calls - before;
        const bool success = source.source && source.archive;
        require(result->r<4>(12) == success && result->memory.read<1>(running) == success,
                "Stop on failed source or member");
        for (unsigned at = 1; at <= calls; ++at) suite.compare(s, owner::pack, {.reply = source, .stop_at = at});
    }
    suite.compare(s, owner::pack, {.reply = Files{}, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                       if (at == window && !e.mutated) {
                                           e.mutated = true;
                                           s.memory.write<4>(packed, handle + 4);
                                       }
                                   }});
    guest::Cpu c(s);
    c.put32(toc - 0x7bac, fixture - 1);
    for (Files source : {Files{.source = 0}, Files{.archive = 0}})
        suite.compare(s, owner::pack, {.reply = source, .fault = true});
    c.set(2, fixture);
    suite.compare(s, owner::pack, {.fault = true});
    c.set(1, stack - 0x1000 + 20);
    suite.compare(s, owner::pack, {.fault = true});
    suite.report(pack, 131,
                 {make_path, first, file_open, split, context, message, dialog, open_member, file_close, write_member,
                  file_read, close_member, next, end});
}

void extraction() {
    later_failures(unpack, owner::unpack);
    auto state = transfer_input(unpack);
    auto& s = *state;
    for (Files source :
         {Files{.count = 0}, Files{}, Files{.first_slot = 999}, Files{.count = 2, .chunks = 2},
          Files{.chunks = 0, .last_read = UINT32_MAX}, Files{.archive = 0}, Files{.selected = 0x100},
          Files{.selected = 0x180, .list = 20}, Files{.source = 0}, Files{.list = 0x100}, Files{.storage = 0}}) {
        auto result = suite.compare(s, owner::unpack, {.reply = source, .mutation = true, .repeat_unobserved = true});
        guest::Cpu live(*result);
        const auto opened =
            source.storage && (source.list & 255) && (source.selected & 255) && source.archive ? source.count : 0u;
        require(live.r(3) == bool(opened && source.source) && live.u32(closed) == opened &&
                    live.u32(writes) == (source.source ? opened * source.chunks : 0u),
                "Unpack selected entries or close on error");
    }
    // r24 is callee-saved. On an ordinary failure it is either still zero
    // from initialization or contains the failed open's null result. Inject
    // a corrupt release callback to exercise the defensive close as well.
    suite.compare(s, owner::unpack, {.reply = Files{.list = 0, .spoil_stream = true}, .mutation = true});
    for (unsigned at : {1u, 2u, 3u, 4u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 1010u, 1011u})
        suite.compare(s, owner::unpack, {.reply = Files{}, .stop_at = at});
    for (unsigned at : {7u, 8u}) suite.compare(s, owner::unpack, {.reply = Files{.source = 0}, .stop_at = at});
    suite.compare(s, owner::unpack, {.reply = Files{}, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                         if (at == output && !e.mutated) {
                                             e.mutated = true;
                                             s.memory.write<4>(extracted, handle + 4);
                                         }
                                     }});
    guest::Cpu c(s);
    c.set(2, fixture);
    suite.compare(s, owner::unpack, {.fault = true});
    c.set(1, stack - 0x1000 + 16);
    suite.compare(s, owner::unpack, {.fault = true});
    suite.report(unpack, 98,
                 {reserve_names, list_names, matches, open_member, make_path, file_open, file_write, read_member,
                  file_close, close_member, free_names});
}
} // namespace

void check_transfer() {
    packing();
    extraction();
}
} // namespace cm::checks::zip
