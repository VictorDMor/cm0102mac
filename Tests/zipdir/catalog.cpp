#include "compat/zipdir/catalog.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {
inline constexpr Word table = fixture + 0x13003, list = fixture + 0x71013;
auto query(Word entry) {
    auto state = input(entry);
    guest::Cpu c(*state);
    c.set({{3, path}, {4, entry == list_names ? list : name}});
    state->memory.map(table, 0x800);
    // Synthetic nine-byte placeholder. The binding copies the game's
    // marker from its pool, including the terminating zero.
    for (Word i = 0; i < 10; ++i) c.put8(strings + 0x64 + i, "{unused!}"[i]);
    for (Word i = 0; i < 6; ++i) c.put32(table + 12 + i * 264, 0xfffffffcu + i);
    return state;
}

struct Response {
    Word address = table, opened = stream, version = 4, count = 4, type = 22;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case allocate:
            require(c.r(3) == 264008 && n == 1, "Allocate directory");
            return address;
        case file_open:
            require(c.r(3) == path && c.r(4) == strings + 0x26, "Open archive for query");
            return opened;
        case read_directory:
            require(c.r(3) == table && c.r(4) == stream, "Read directory into temporary storage");
            c.put8(table, version);
            c.put8(table + 1, type);
            c.put32(table + 4, count);
            return 0;
        case file_close:
            require(c.r(3) == stream, "Close stream before validation");
            return 0;
        case release:
            require(c.r(3) == address, "Release directory storage");
            return 0;
        case matches: {
            require(c.r(3) == name && c.r(4) == table + 16 + (n - 5) * 264, "Match the current filename");
            constexpr Word results[]{1, 0x100, 0x180, 0, 0xff, 1};
            return results[(n - 5) % 6];
        }
        case copy_name: {
            const auto i = n - 5;
            const auto source = c.r(4);
            require(i < 1000 && c.r(3) == list + i * 256 &&
                        (source == table + 16 + i * 264 || source == strings + 0x64),
                    "Copy each directory name to a fixed-width slot");
            if (source == strings + 0x64) {
                for (Word j = 0; j < 10; ++j) c.put8(c.r(3) + j, c.u8(source + j));
            } else
                c.put8(c.r(3), 1 + i % 253);
            return c.r(3);
        }
        default:
            return 0x7576;
        }
    }
};

void failures(Word entry, Rewrite rewrite) {
    auto state = query(entry);
    auto& s = *state;
    for (auto source : {Response{.address = 0}, Response{.opened = 0}, Response{.version = 0}, Response{.version = 2},
                        Response{.version = 20}, Response{.version = 255}}) {
        auto result = suite.compare(s, rewrite, {.reply = source, .mutation = true, .repeat_unobserved = true});
        const bool alloc_failed = !source.address;
        require(result->r<4>(12) == ((entry == archive_kind || (entry == list_names && alloc_failed)) ? 20 : 0) &&
                    result->memory.read<1>(running) == !alloc_failed,
                "Query-specific failure value");
    }
    for (unsigned at = 1; at <= 5; ++at) suite.compare(s, rewrite, {.reply = Response{.address = 0}, .stop_at = at});
    for (unsigned at = 2; at <= 5; ++at) suite.compare(s, rewrite, {.reply = Response{.version = 1}, .stop_at = at});
    suite.compare(
        s, rewrite,
        {.reply = [](State&, Word target, unsigned) -> Word { return target == allocate ? fixture - 100 : 1; },
         .fault = true});
    guest::Cpu c(s);
    c.set(2, fixture);
    suite.compare(s, rewrite, {.fault = true});
    c.set(1, stack - 0x1000 + 8);
    suite.compare(s, rewrite, {.fault = true});
}

void kind() {
    auto state = query(archive_kind);
    auto& s = *state;
    failures(archive_kind, owner::archive_kind);
    for (Word version : {3u, 4u})
        for (Word type : {0u, 1u, 20u, 22u, 127u, 128u, 255u}) {
            auto result = suite.compare(
                s, owner::archive_kind,
                {.reply = Response{.version = version, .type = type}, .mutation = true, .repeat_unobserved = true});
            require(result->r<4>(12) == type, "Return even the high bit of a valid entry kind");
        }
    auto changed = suite.compare(s, owner::archive_kind, {.reply = [](State& s, Word target, unsigned n) -> Word {
                                     if (target == file_close) s.memory.write<1>(table + 1, 0x2b);
                                     if (target == release) s.memory.write<1>(table + 1, 0x1f);
                                     return Response{}(s, target, n);
                                 }});
    require(changed->r<4>(12) == 0x2b, "Read kind after close and before release");
    suite.report(archive_kind, 73,
                 {allocate, split, context, message, dialog, file_open, release, read_directory, file_close});
}

void names() {
    failures(list_names, owner::list_names);
    auto state = query(list_names);
    auto& s = *state;
    s.memory.map(list, 256000);
    for (Word count : {0u, 3u, 1000u, 1001u, UINT32_MAX}) {
        auto result = suite.compare(s, owner::list_names,
                                    {.reply = Response{.version = count == 0 ? 3u : 4u, .count = count},
                                     .mutation = true,
                                     .repeat_unobserved = true});
        require(result->r<4>(12) == 1, "List returns success");
        for (Word i = 0; i < 1000; ++i) {
            if (std::int32_t(i) < std::int32_t(count))
                require(result->memory.read<1>(list + i * 256) == 1 + i % 253, "Copy each used name");
            else
                require(result->memory.copy_out(list + i * 256, 10) == s.memory.copy_out(strings + 0x64, 10),
                        "Unused slots receive the reserved marker");
        }
    }
    for (unsigned at : {5u, 19u, 1004u, 1005u})
        suite.compare(s, owner::list_names, {.reply = Response{}, .stop_at = at});
    auto changed = suite.compare(s, owner::list_names,
                                 {.reply = Response{}, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                      if (at == list && !e.mutated) {
                                          e.mutated = true;
                                          s.memory.write<4>(table + 4, 1);
                                      }
                                  }});
    require(changed->memory.read<1>(list + 256) == '{', "Recheck count after a copy");
    suite.report(
        list_names, 87,
        {allocate, split, context, message, dialog, file_open, release, read_directory, file_close, copy_name});
}

void total() {
    failures(total_size, owner::total_size);
    auto state = query(total_size);
    auto& s = *state;
    for (Word count : {0u, 1u, 2u, 3u, 4u, 5u, 6u, UINT32_MAX}) {
        auto result = suite.compare(s, owner::total_size,
                                    {.reply = Response{.version = count == 2 ? 3u : 4u, .count = count},
                                     .mutation = true,
                                     .repeat_unobserved = true});
        if (count == 4) require(result->r<4>(12) == 0xfffffffau, "Sum wraps and tests the low match byte");
    }
    auto changed = suite.compare(s, owner::total_size, {.reply = [](State& s, Word target, unsigned n) -> Word {
                                     if (target == matches) {
                                         s.memory.write<4>(table + 4, 1);
                                         s.memory.write<4>(table + 12, 0x89);
                                     }
                                     return Response{}(s, target, n);
                                 }});
    require(changed->r<4>(12) == 0x89, "Observe count and size changes during name matching");
    for (unsigned at : {5u, 6u, 9u}) suite.compare(s, owner::total_size, {.reply = Response{}, .stop_at = at});
    suite.compare(s, owner::total_size, {.reply = Response{.count = 12}, .fault = true});
    suite.report(total_size, 84,
                 {allocate, split, context, message, dialog, file_open, release, read_directory, file_close, matches});
}
} // namespace
void check_catalog() {
    kind();
    names();
    total();
}
} // namespace cm::checks::zip
