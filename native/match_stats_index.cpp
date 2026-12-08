// MATCH_STATS.CPP, the store's lifecycle: 0x1029e610 (the constructor), 0x1029e970 (the destructor), 0x1029eb20 (does slot n hold this
// fixture), 0x1029ec40 (read record n) and 0x1029f600 (find the fixture of slot n), native-first. The index's load and save are
// match_stats_persist.cpp.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module MATCH_STATS.CPP`): no capture of ref-week reaches any of these routines
// (the constructor and destructor run at start-up and the readers from screens and the news), so the contract here comes from no
// capture. Each frame keeps the original's size and register save image, so the callees (the file layer, the iterator, the zip layer)
// fall where the original's do, and every local is native but two reads of leftover stack the constructor makes (see below). The
// registers the imports observe (r13-r31 at each call) and those the callers read after the call (the stats_*.inc lines: r5-r10 of the
// constructor and destructor and the slot query, r6-r10 of the record reader, r9-r10 of the fixture lookup) are left as the original
// leaves them, by setting each register where the original does.
#include "match_stats.hpp"
#include "match_stats_detail.hpp"
#include "fix_man.hpp"
#include "guest_values.hpp"

namespace cm::aot::match_stats {
using guest::Frame;
using namespace detail;

// ---- 0x1029eb20 --------------------------------------------------------------------------------------------------------------
std::uint32_t slot_holds(Cpu& c, std::uint32_t index_at, std::int32_t n, std::uint32_t first_club, std::uint32_t second_club, std::uint32_t date_b,
                         std::uint32_t date_a) {
    Frame frame(c, 0x1029eb20, 0x70, {.first_gpr = 30});
    c.set({{30, c.toc(toc::message_buffer)}, {31, c.toc(toc::strings)}});
    // -1 is no slot; the capacity is read (into r9) for every slot from -1 up.
    bool in_range = false;
    if (n >= -1) {
        const auto capacity = c.u32(index_at + index::capacity);
        c.set(9, capacity);
        in_range = n <= std::int32_t(capacity - 1);
    }
    if (!in_range) {
        report(c, frame, 0x1029eb68, 0x40, 0x38, 0xea);
        c.set({{4, c.toc(toc::success_flag)}, {3, 0}});
        return 0;
    }
    if (n == -1) return 0;
    const auto entry = c.u32(index_at + index::entries) + std::uint32_t(n) * IndexEntry::size;
    c.set(4, entry);
    const auto first = c.u32(entry + IndexEntry::first_club), second = c.u32(entry + IndexEntry::second_club);
    const bool clubs = (first == first_club && second == second_club) || (first == second_club && second == first_club);
    const bool held = clubs && c.u16(entry + IndexEntry::date_b) == (date_b & 0xffff) && c.u16(entry + IndexEntry::date_a) == (date_a & 0xffff);
    return guest::result(c, held ? 1 : 0);
}

// ---- 0x1029e970 --------------------------------------------------------------------------------------------------------------
std::uint32_t destroy_index(Cpu& c, std::uint32_t index_at, std::uint32_t deleting) {
    Frame frame(c, 0x1029e970, 0x40, {.first_gpr = 30});
    c.set({{30, index_at}, {31, deleting}});
    if (index_at != 0) {
        const auto entries = c.u32(index_at + index::entries);
        if (entries != 0) {
            c.set(3, entries);
            c.call(routine::free_array, 0x1029e9a0);
            c.put32(index_at + index::entries, 0);
            c.put32(index_at + index::count, 0);
        }
        if (std::int16_t(deleting) > 0) {
            c.set(3, index_at);
            c.call(routine::free_object, 0x1029e9bc);
        }
    }
    return guest::result(c, index_at);
}

// ---- 0x1029ec40 --------------------------------------------------------------------------------------------------------------
std::uint32_t read_record(Cpu& c, std::uint32_t index_at, std::int32_t n, std::uint32_t buffer) {
    Frame frame(c, 0x1029ec40, 0x120, {.first_gpr = 26});
    const auto pool = c.toc(toc::strings);
    c.set({{26, std::uint32_t(n)}, {27, buffer}, {29, c.toc(toc::success_flag)}, {30, c.toc(toc::message_buffer)}, {31, pool}});
    bool in_range = false;
    if (n >= 0) {
        const auto capacity = c.u32(index_at + index::capacity);
        c.set(3, capacity);
        in_range = n <= std::int32_t(capacity - 1);
    }
    if (!in_range) {
        if (n == -1) return guest::result(c, 0);
        report(c, frame, 0x1029ec94, 0xe0, 0x58, 0x118);
        return guest::result(c, 0);
    }
    if (buffer == 0) {
        report(c, frame, 0x1029ecf4, 0xc0, 0x50, 0x120);
        return guest::result(c, 0);
    }
    c.set({{3, pool + text::folder}, {4, pool + text::name}});
    c.call(routine::folder_path, 0x1029ed44);
    c.set(4, pool + text::mode_read);
    c.call(routine::open_file, 0x1029ed4c);
    const auto file = c.r(3);
    c.set(28, file);
    if (file == 0) {
        report(c, frame, 0x1029ed68, 0xa0, 0x48, 0x128);
        return guest::result(c, 0);
    }
    const auto close_and_fail = [&](std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line, std::uint32_t closing_back) {
        report(c, frame, at, name, extension, line);
        c.set(3, file);
        c.call(routine::close, closing_back);
        return guest::result(c, 0);
    };
    c.set({{3, file}, {4, std::uint32_t(n) * record::size}, {5, 0}});
    c.call(routine::seek, 0x1029edb8);
    if (c.r(3) != 0) return close_and_fail(0x1029edd4, 0x80, 0x40, 0x12f, 0x1029ee18);
    c.set({{3, buffer}, {4, record::size}, {5, 1}, {6, file}});
    c.call(routine::read_file, 0x1029ee34);
    if (c.r(3) != 1) return close_and_fail(0x1029ee50, 0x60, 0x38, 0x137, 0x1029ee94);
    c.set(3, file);
    c.call(routine::close, 0x1029eea4);
    return guest::result(c, 1);
}

// ---- 0x1029f600 --------------------------------------------------------------------------------------------------------------
std::uint32_t find_fixture(Cpu& c, std::uint32_t index_at, std::int32_t n, std::uint32_t out) {
    Frame frame(c, 0x1029f600, 0xc0, {.first_gpr = 26});
    const auto pool = c.toc(toc::strings);
    c.set({{26, index_at}, {27, std::uint32_t(n)}, {28, c.toc(toc::success_flag)}, {29, c.toc(toc::message_buffer)}, {30, pool}, {31, out}});
    // FIX_MAN's list iterator is built in this frame and handed to its callees by address, so it lives at the original's sp + 0x50.
    const auto iterator = frame.at(0x50);
    c.set(3, iterator);
    c.call(routine::iterator_construct, 0x1029f630);
    const auto destroy = [&](std::uint32_t back) {
        c.set({{3, iterator}, {4, 0xffffffffu}});
        c.call(routine::iterator_destroy, back);
        return guest::result(c, 0);
    };
    bool in_range = false;
    if (n >= 0) {
        const auto capacity = c.u32(index_at + index::capacity);
        c.set(3, capacity);
        in_range = n <= std::int32_t(capacity - 1);
    }
    if (!in_range) {
        report(c, frame, 0x1029f65c, 0x80, 0x48, 0x27b);
        return destroy(0x1029f6a4);
    }
    if (out == 0) {
        report(c, frame, 0x1029f6c8, 0x60, 0x40, 0x283);
        return destroy(0x1029f710);
    }
    // The slot's entry, and FIX_MAN's lookup by its dates and first club (the two date halfwords twice, the iterator, and -2 and -1 on
    // the stack where the callee reads its ninth and tenth arguments).
    const auto entry = c.u32(index_at + index::entries) + std::uint32_t(n) * IndexEntry::size;
    c.set(28, entry);
    const auto fix_man = c.u32(c.toc(toc::fix_man));
    const auto date_a = c.u16(entry + IndexEntry::date_a), date_b = c.u16(entry + IndexEntry::date_b);
    c.set({{3, fix_man}, {5, date_a}, {4, date_b}, {7, date_a}, {6, date_b}, {8, c.u32(entry + IndexEntry::first_club)}, {9, iterator},
           {10, 0xffffffffu}});
    c.put32(frame.at(0x38), 0xfffffffeu);
    c.put32(frame.at(0x3c), 0xffffffffu);
    fix_man::call_copy_range_fixtures(c, 0x1029f75c);
    // The iterator's state word 0x5c takes the value of 0x54 before the walk.
    c.put32(frame.at(0x5c), c.u32(frame.at(0x54)));
    for (;;) {
        c.set(3, iterator);
        c.call(routine::iterator_next, 0x1029f8ec);
        const auto row = c.r(3);
        if (row == 0) return destroy(0x1029f900);
        const auto second_club = c.u32(entry + IndexEntry::second_club);
        c.set(4, second_club);
        if (second_club != c.u32(row + fixture::first_club_id) && second_club != c.u32(row + fixture::second_club_id)) continue;
        c.set(4, 0xffffffffu);
        // The row's 0x50 bytes: nine words, eleven halfwords, twenty bytes and a last halfword, in the original's order.
        std::uint32_t at = 0;
        for (; at < 0x24; at += 4) c.put32(out + at, c.u32(row + at));
        for (; at < 0x3a; at += 2) c.put16(out + at, c.u16(row + at));
        for (; at < 0x4e; ++at) c.put8(out + at, c.u8(row + at));
        c.put16(out + 0x4e, c.u16(row + 0x4e));
        c.set(3, iterator);
        c.call(routine::iterator_destroy, 0x1029f8d8);
        return guest::result(c, 1);
    }
}

// ---- 0x1029e610 --------------------------------------------------------------------------------------------------------------
std::uint32_t construct_index(Cpu& c, std::uint32_t index_at, std::uint32_t zip_file, std::int32_t capacity) {
    Frame frame(c, 0x1029e610, 0x11d0, {.first_gpr = 22});
    const auto pool = c.toc(toc::strings);
    const auto even = c.toc(toc::name_even), odd = c.toc(toc::name_odd);
    c.set({{23, index_at}, {24, zip_file}, {25, std::uint32_t(capacity)}, {27, c.toc(toc::success_flag)}, {28, c.toc(toc::message_buffer)}, {29, pool},
           {30, even}, {31, odd}});
    // The two team blocks the original constructs in its frame (a local array): a call the call trace sees, over stack nobody reads.
    c.set({{3, frame.at(0x4cc)}, {4, c.toc(toc::array_constructor)}, {5, 0}, {6, team::size}, {7, 2}});
    c.call(routine::array_construct, 0x1029e658);
    // The scratch file's spec: the name is the two pascal strings interleaved (the first's characters at the odd places, the second's at
    // the even ones), its length byte the two lengths' sum. The original copies the strings into its frame, 17 and 16 bytes, and walks the
    // copies up to the first zero byte of the first: 16 characters, then the byte after the copy (sp + 0xd1), which no one wrote, so
    // the walk is as long as the stack's leftover makes it; r22 ends past the second string's last byte read. The copies and the walk are
    // made as the original does, so the walk reads the same bytes. (A leftover that is not zero lengthens the name's tail, which the
    // length byte excludes, and moves r22, which the callees save.)
    const auto first_copy = frame.at(0xc0), second_copy = frame.at(0x50), name = frame.at(0x11c), spec = frame.at(0xd4);
    for (;;) {
        c.set(26, 0);
        for (unsigned word = 0; word < 4; ++word) c.put32(first_copy + 4 * word, c.u32(odd + 4 * word));
        c.put8(first_copy + 16, c.u8(odd + 16));
        for (unsigned word = 0; word < 4; ++word) c.put32(second_copy + 4 * word, c.u32(even + 4 * word));
        std::uint32_t walked = 0;
        for (; c.i8(first_copy + 1 + walked) != 0; ++walked) {
            c.put8(name + 1 + 2 * walked, c.u8(first_copy + 1 + walked));
            c.put8(name + 2 + 2 * walked, c.u8(second_copy + 1 + walked));
        }
        c.set(22, second_copy + 1 + walked);
        // The words the original loads into r8-r10 for the copy are left there across the call (r7 takes the first length).
        c.set({{10, c.u32(odd)}, {9, c.u32(odd + 4)}, {8, c.u32(odd + 8)}, {7, c.u8(first_copy)}});
        c.put8(name, c.u8(first_copy) + c.u8(second_copy));
        c.set({{3, 0}, {4, 0}, {5, name}, {6, spec}});
        c.call(routine::make_file_spec, 0x1029e700);
        c.set(2, c.u32(frame.at(0x14)));
        const bool found = std::int16_t(c.r(3)) == 0;
        c.set(26, found ? 1 : 0);
        if (found) break;
        // Not found: ask for the CD, then look again.
        c.set({{3, frame.at(0x2e4)}, {4, pool + text::insert_title}});
        c.call(routine::copy_string, 0x1029e724);
        c.set({{3, frame.at(0x21c)}, {4, pool + text::insert_message}});
        c.call(routine::copy_string, 0x1029e730);
        c.set({{3, frame.at(0x2e4)}, {4, frame.at(0x21c)}, {5, 1}});
        c.call(routine::dialog, 0x1029e740);
    }
    if (zip_file != 0) {
        guest::enter(c, 0x1029e75c, {index_at, zip_file});
        const auto loaded = load_index(c, index_at, zip_file);
        c.set(3, loaded);
        if (std::int8_t(loaded) != 0) return guest::result(c, index_at);
    }
    // Allocate: the count is the capacity, twelve bytes each.
    c.put32(index_at + index::count, std::uint32_t(capacity));
    c.set(3, c.u32(index_at + index::count) * IndexEntry::size);
    c.call(routine::allocate, 0x1029e77c);
    c.put32(index_at + index::entries, c.r(3));
    if (c.u32(index_at + index::entries) == 0) {
        report(c, frame, 0x1029e7a0, 0xa0, 0x48, 0x62);
        c.set(3, 0xffffffffu);
        c.call(routine::exit, 0x1029e7e4);
        return guest::result(c, index_at);
    }
    // The cursors: the start of each bucket's quarter of the slots (truncating divisions, as the original's shifts and carries).
    const auto quarter = [](std::uint32_t value) { return std::uint32_t(std::int32_t(value) / 4); };
    const auto cap = std::uint32_t(capacity);
    c.put32(index_at + index::capacity, cap);
    c.set(4, 0);
    c.put32(index_at + index::cursors, 0);
    c.put32(index_at + index::cursors + 4, quarter(cap));
    c.put32(index_at + index::cursors + 8, quarter(cap << 1));
    c.put32(index_at + index::cursors + 12, quarter(cap * 3));
    c.set({{3, pool + text::folder}, {4, pool + text::name}, {5, quarter(cap)}});
    c.call(routine::folder_path, 0x1029e830);
    c.set(4, pool + text::mode_write);
    c.call(routine::open_file, 0x1029e838);
    const auto file = c.r(3);
    c.set(24, file);
    if (file == 0) {
        report(c, frame, 0x1029e854, 0x80, 0x40, 0x71);
        return guest::result(c, index_at);
    }
    // The empty file: `capacity` zero records, written one at a time from a zeroed buffer.
    const auto buffer = frame.at(0x3ac);
    c.set({{3, buffer}, {4, 0}, {5, record::size}});
    c.call(routine::memory_fill, 0x1029e8a8);
    c.set(26, 0);
    for (std::int32_t written = 0; written < capacity; ++written) {
        c.set(26, std::uint32_t(written));
        c.set({{6, file}, {3, buffer}, {4, record::size}, {5, 1}});
        c.call(routine::write, 0x1029e8c4);
        if (c.r(3) != 1) {
            report(c, frame, 0x1029e8e0, 0x60, 0x38, 0x7e);
            c.set(3, file);
            c.call(routine::close, 0x1029e924);
            return guest::result(c, index_at);
        }
    }
    c.set(26, std::uint32_t(capacity < 0 ? 0 : capacity));
    c.set(3, file);
    c.call(routine::close, 0x1029e944);
    c.put32(index_at + index::saved_word, 0);
    return guest::result(c, index_at);
}
}
