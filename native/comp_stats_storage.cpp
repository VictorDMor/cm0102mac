// COMP_STATS.CPP block 3b (tools/comp_stats_audit.py): the object's save file (0x1045f6a0 reads it, 0x10460230 writes
// it) and the history export for the screens (0x1045ec10; its row copy 0x1045efd0 is copy_record_block, in
// comp_stats_lifecycle.cpp, which owns the 22 record kinds). Native-first like the other blocks: the guest ABI only where
// the original calls something it does not own (the stream, the allocator, the history list, the assertion report, exit),
// each call with the original's frame, return address and held registers.
//
// The save file is the object's fields in one order that the reader and the writer share (`fields`, below). Both keep the
// original's frame: the stream routines save their registers below it, and the stream close code reads those bytes
// (tools/stack_contract.py: MAIN.CPP 0x107769a4, 0x107769b8 and 0x10776a40 read what the load's callees left,
// cm-world-replay --stack-audit-all on the save-load capture). Every failed read, write or allocation reports an
// assertion (source line in `Site`), clears the success flag and ends the game's run with `exit`; the original's code
// goes on after `exit` and so does this (a null file is the one assertion without it). The result is 1 or 0, which
// no caller reads.
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;
using u32 = std::uint32_t;

constexpr u32 read_file = 0x10775fe0, write_file = 0x10776360, heap_allocate = 0x10775130, heap_free = 0x10775170;
constexpr u32 exit_program = 0x1076f7d0;
constexpr u32 history_find = 0x10749fd0, history_next = 0x10738e30, history_release = 0x10738c20;
// TOC -0x7b74: the cell of the save file's version (the load's r28). The reader tests its absolute value (0x10775550 is
// abs: a leaf with no frame and no effect but r0 and r4, so it is computed here).
constexpr std::int32_t version_cell = -0x7b74;

// One assertion site: the address of the original's first call of the report (0x10739890), the frame offsets of its
// two buffers and the source line. The exit call returns to `at + 0x44`.
struct Site {
    u32 at;
    std::uint16_t name, extension, line;
};
constexpr u32 exit_after = 0x44;

// How a field travels: a plain block of `size` bytes at `offset` in the object; a row array (the pointer at `offset`,
// `count` rows of `size` bytes, read into `capacity` rows allocated first); the player rows, which the reader fills one
// at a time from an older file; the match totals, which only a newer file holds; the history table
// (a row array that is emptied when there is no capacity) and the history's first count, which the writer lets follow
// the release of an unused table.
enum class Role : std::uint8_t { plain, rows, players, totals, history, history_counts };
struct Field {
    Role role;
    u32 offset, size, count, capacity;  // the last two for the row arrays
    u32 read_back, write_back;          // return addresses of the original's fread / fwrite
    Site read_site, write_site;         // the assertion of a failed read / write (of the rows' count for a row array)
    u32 alloc_back;                     // the reader's allocation of a row array, and its assertion
    Site alloc_site;
};
constexpr Field fields[] = {
    {Role::plain, stats::club_capacity, 4, 0, 0, 0x1045f738, 0x104602c4, {0x1045f754, 0x368, 0xd8, 0x175e}, {0x104602e0, 0x2c8, 0xb8, 0x1828}, 0, {}},
    {Role::plain, stats::club_count, 4, 0, 0, 0x1045f7b4, 0x10460340, {0x1045f7d0, 0x348, 0xd0, 0x1765}, {0x1046035c, 0x2a8, 0xb0, 0x182f}, 0, {}},
    {Role::rows, stats::club_rows, club_row_size, stats::club_count, stats::club_capacity, 0x1045f8b0, 0x104603c4,
     {0x1045f8d0, 0x308, 0xc0, 0x1777}, {0x104603e4, 0x288, 0xa8, 0x1839}, 0x1045f830, {0x1045f854, 0x328, 0xc8, 0x1770}},
    {Role::plain, stats::player_capacity, 4, 0, 0, 0x1045f930, 0x10460444, {0x1045f94c, 0x2e8, 0xb8, 0x177f}, {0x10460460, 0x268, 0xa0, 0x1841}, 0, {}},
    {Role::plain, stats::player_count, 4, 0, 0, 0x1045f9ac, 0x104604c0, {0x1045f9c8, 0x2c8, 0xb0, 0x1786}, {0x104604dc, 0x248, 0x98, 0x1848}, 0, {}},
    {Role::players, stats::player_rows, player_row_size, stats::player_count, stats::player_capacity, 0x1045fbb4, 0x10460544,
     {0x1045fbd4, 0x268, 0x98, 0x17ac}, {0x10460564, 0x228, 0x90, 0x1852}, 0x1045fa28, {0x1045fa4c, 0x2a8, 0xa8, 0x1791}},
    {Role::totals, stats::match_totals, stats::match_totals_size, 0, 0, 0x1045fc4c, 0x104605c4, {0x1045fc68, 0x248, 0x90, 0x17b7}, {0x104605e0, 0x208, 0x88, 0x185f}, 0, {}},
    {Role::plain, stats::record_block, stats::record_block_size, 0, 0, 0x1045fcc8, 0x10460640, {0x1045fce4, 0x228, 0x88, 0x17bf}, {0x1046065c, 0x1e8, 0x80, 0x1866}, 0, {}},
    {Role::plain, stats::best_block, stats::record_block_size, 0, 0, 0x1045fd44, 0x104606bc, {0x1045fd60, 0x208, 0x80, 0x17c6}, {0x104606d8, 0x1c8, 0x78, 0x186d}, 0, {}},
    {Role::plain, stats::store_key_first, 4, 0, 0, 0x1045fdc0, 0x10460738, {0x1045fddc, 0x1e8, 0x78, 0x17cd}, {0x10460754, 0x1a8, 0x70, 0x1874}, 0, {}},
    {Role::plain, stats::store_key_second, 4, 0, 0, 0x1045fe3c, 0x104607b4, {0x1045fe58, 0x1c8, 0x70, 0x17d4}, {0x104607d0, 0x188, 0x68, 0x187b}, 0, {}},
    {Role::plain, stats::results_counter, 2, 0, 0, 0x1045feb8, 0x10460830, {0x1045fed4, 0x1a8, 0x68, 0x17db}, {0x1046084c, 0x168, 0x60, 0x1882}, 0, {}},
    {Role::plain, stats::record_flags, stats::record_flags_size, 0, 0, 0x1045ff34, 0x104608ac, {0x1045ff50, 0x188, 0x60, 0x17e2}, {0x104608c8, 0x148, 0x58, 0x1889}, 0, {}},
    {Role::plain, stats::pending_news, 1, 0, 0, 0x1045ffb0, 0x10460928, {0x1045ffcc, 0x168, 0x58, 0x17e9}, {0x10460944, 0x128, 0x50, 0x1890}, 0, {}},
    {Role::history_counts, stats::history_capacity, 4, 0, 0, 0x1046002c, 0x104609cc, {0x10460048, 0x148, 0x50, 0x17f0}, {0x104609e8, 0x108, 0x48, 0x18a0}, 0, {}},
    {Role::plain, stats::history_used, 4, 0, 0, 0x104600a8, 0x10460a48, {0x104600c4, 0x128, 0x48, 0x17f7}, {0x10460a64, 0xe8, 0x40, 0x18a7}, 0, {}},
    {Role::history, stats::history_table, stats::history_entry_size, stats::history_capacity, stats::history_capacity, 0x104601a4, 0x10460ad4,
     {0x104601c4, 0xe8, 0x38, 0x1809}, {0x10460af4, 0xc8, 0x38, 0x18b1}, 0x10460124, {0x10460148, 0x108, 0x40, 0x1802}},
};

// The versions of the file whose player rows are 0x20 bytes each, one at a time (older ones), and above which it holds
// the match totals.
constexpr std::int32_t row_by_row_below = 0x3e015, totals_above = 0x3e007;
// The row-by-row reader (older files) takes 0x20 bytes of each row and zeroes its halfwords 0x1e, 0x20 .. 0x28.
constexpr u32 row_bytes = 0x20, first_cleared_halfword = 0x1e, cleared_halfwords = 6, row_read_back = 0x1045fad4;
constexpr Site row_read_site{0x1045faf0, 0x288, 0xa0, 0x179c};

// The reader and the writer share the stream, the frame and the assertion.
class Stream {
protected:
    Stream(Cpu& cpu, const Frame& frame, u32 object, u32 file) : c(cpu), frame(frame), object(object), file(file) {}
    // The report of a failed check, then `exit`; the caller returns 0 (the original does after `exit`).
    bool fail(const Site& site) {
        assertion(c, frame, site.at, site.name, site.extension, site.line, {});
        c.set(3, 0xffffffffu);
        c.call(exit_program, site.at + exit_after);
        return false;
    }
    u32 stream(u32 routine, u32 at, u32 size, u32 count, u32 back) {
        c.set({{3, at}, {4, size}, {5, count}, {6, file}});
        c.call(routine, back);
        return c.r(3);
    }
    Cpu& c;
    const Frame& frame;
    u32 object, file;
};

class Reader : Stream {
public:
    Reader(Cpu& cpu, const Frame& frame, u32 object, u32 file) : Stream(cpu, frame, object, file) {}
    bool run() {
        // The original's registers: the object, the file, the heap probe's cell, the flag, the buffer and the pool.
        c.set({{24, object}, {25, file}, {28, c.toc(version_cell)}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
        if (file == 0) {
            assertion(c, frame, 0x1045f6e0, 0x388, 0xe0, 0x1757, {});
            return false;
        }
        for (const auto& field : fields) {
            if (!read(field)) return false;
        }
        return true;
    }

private:
    // The absolute value of the file's version (0x80000000 stays).
    std::int32_t version() {
        const auto value = std::int32_t(c.u32(c.toc(version_cell))), sign = value >> 31;
        return std::int32_t((std::uint32_t(value) ^ std::uint32_t(sign)) - std::uint32_t(sign));
    }
    bool read(const Field& field) {
        switch (field.role) {
        case Role::plain:
        case Role::history_counts: return plain(field);
        case Role::totals:
            return version() <= totals_above || plain(field);
        case Role::players: return players(field);
        default: return rows(field);
        }
    }
    bool plain(const Field& field) {
        return stream(read_file, object + field.offset, field.size, 1, field.read_back) == 1 || fail(field.read_site);
    }
    // The rows are allocated for `capacity`, then `count` of them read; without a capacity nothing is (the history table
    // is then set to none).
    bool allocate(const Field& field) {
        c.set(3, c.u32(object + field.capacity) * field.size);
        c.call(heap_allocate, field.alloc_back);
        c.put32(object + field.offset, c.r(3));
        return c.u32(object + field.offset) != 0 || fail(field.alloc_site);
    }
    bool rows_in_one(const Field& field) {
        const auto read_count = stream(read_file, c.u32(object + field.offset), field.size, c.u32(object + field.count), field.read_back);
        return c.u32(object + field.count) == read_count || fail(field.read_site);
    }
    bool rows(const Field& field) {
        if (c.u32(object + field.capacity) == 0) {
            if (field.role == Role::history) c.put32(object + field.offset, 0);
            return true;
        }
        return allocate(field) && rows_in_one(field);
    }
    bool players(const Field& field) {
        if (c.u32(object + field.capacity) == 0) return true;
        if (!allocate(field)) return false;
        if (version() >= row_by_row_below) return rows_in_one(field);
        // An older file: one row at a time (r26: the row, r27: its offset in the array).
        c.set({{26, 0}, {27, 0}});
        for (std::int32_t n = 0; n < c.i32(object + field.count);) {
            const auto offset = std::uint32_t(n) * field.size, row = c.u32(object + field.offset) + offset;
            if (stream(read_file, row, row_bytes, 1, row_read_back) != 1) return fail(row_read_site);
            for (u32 half = 0; half < cleared_halfwords; ++half) c.put16(row + first_cleared_halfword + 2 * half, 0);
            ++n;
            c.set({{26, std::uint32_t(n)}, {27, std::uint32_t(n) * field.size}});
        }
        return true;
    }
};

class Writer : Stream {
public:
    Writer(Cpu& cpu, const Frame& frame, u32 object, u32 file) : Stream(cpu, frame, object, file) {}
    bool run() {
        c.set({{27, object}, {28, file}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
        if (file == 0) {
            assertion(c, frame, 0x1046026c, 0x2e8, 0xc0, 0x1821, {});
            return false;
        }
        for (const auto& field : fields) {
            if (!write(field)) return false;
        }
        return true;
    }

private:
    bool write(const Field& field) {
        switch (field.role) {
        case Role::history_counts:
            // A table nothing used is freed first, so the file says there is none.
            if (c.u32(object + stats::history_used) == 0 && c.u32(object + stats::history_table) != 0) {
                c.set(3, c.u32(object + stats::history_table));
                c.call(heap_free, 0x104609ac);
                c.put32(object + stats::history_table, 0);
                c.put32(object + stats::history_capacity, 0);
            }
            return plain(field);
        case Role::plain:
        case Role::totals: return plain(field);
        default: return rows(field);
        }
    }
    bool plain(const Field& field) {
        return stream(write_file, object + field.offset, field.size, 1, field.write_back) == 1 || fail(field.write_site);
    }
    bool rows(const Field& field) {
        const auto at = [&] { return c.u32(object + field.offset); };
        if (field.role == Role::history && (c.u32(object + field.count) == 0 || at() == 0)) return true;
        if (field.role != Role::history && at() == 0) return true;
        const auto written = stream(write_file, at(), field.size, c.u32(object + field.count), field.write_back);
        return c.u32(object + field.count) == written || fail(field.write_site);
    }
};
}

bool load_from_file(Cpu& c, u32 stats, u32 file) {
    const Frame frame(c, 0x1045f6a0, 0x3d0, {.first_gpr = 24});
    return Reader(c, frame, stats, file).run();
}

bool save_to_file(Cpu& c, u32 stats, u32 file) {
    const Frame frame(c, 0x10460230, 0x320, {.first_gpr = 27});
    return Writer(c, frame, stats, file).run();
}

std::uint32_t export_records(Cpu& c, u32 stats, u32 count_at) {
    constexpr u32 row_size = 0x2c0, row_limit = 500, season_size = 4;  // a row: the season (a halfword), then a record block at +4
    Frame frame(c, 0x1045ec10, 0x80, {.first_gpr = 27});
    // r27 the buffer (later the last row), r28 the pool, r29 the object, r30 the count, r31 the rows.
    c.set({{27, buffer(c)}, {28, pool(c)}, {29, stats}, {30, count_at}});
    c.put32(count_at, 0);
    c.set(3, row_size * row_limit);
    c.call(heap_allocate, 0x1045ec44);
    const auto rows = c.r(3);
    c.set(31, rows);
    if (rows == 0) {
        assertion(c, frame, 0x1045ec60, 0x40, 0x38, 0x1715, {});
        return 0;
    }
    u32 used = 0;
    const auto row_at = [&](u32 n) { return rows + n * row_size; };
    const auto start_row = [&](u32 season, u32 source) {
        c.put16(row_at(used), season);
        c.set(27, row_at(used) + season_size);
        copy_record_block(c, row_at(used) + season_size, source);
        c.put32(count_at, ++used);
    };
    // Row 0: the current records, with season 0. The leaders they hold are worked out first when still unset.
    start_row(0, stats + stats::record_block);
    // The row's registers stay as the first row left them for the two leader routines.
    if (c.i32(stats + stats::club_leader_value) == -1) {
        c.set(3, stats);
        c.link(0x1045edf0);
        record_club_leader(c, stats);
    }
    // The compare leaves the unit's doubles in r3 and the two values in f0 and f1, as the original does.
    const auto constants = c.toc(-0x498c);
    const auto leader = double(c.f32(stats + stats::player_leader_value)), unset = c.f64(constants + 0x10);
    c.set(3, constants);
    c.set_f(0, leader);
    c.set_f(1, unset);
    if (unset == leader) {
        c.set(3, stats);
        c.link(0x1045ee0c);
        record_player_leader(c, stats);
    }
    // Row 1: the previous records, with the competition's season.
    start_row(c.u16(c.u32(stats + stats::competition) + competition_record::season), stats + stats::best_block);
    // The rows of the kept history, up to the limit.
    c.set({{3, c.toc(toc_cell::store)}, {4, c.u32(stats + stats::store_key_first)}, {5, c.u32(stats + stats::store_key_second)}});
    c.call(history_find, 0x1045ef54);
    const auto list = c.r(3);
    c.set(27, list);
    if (list != 0) {
        c.put32(list + 0xc, c.u32(list + 8));
        for (;;) {
            c.set(3, list);
            c.call(history_next, 0x1045efa0);
            const auto entry = c.r(3);
            if (entry == 0 || used == row_limit) break;
            c.put32(count_at, used + 1);
            c.put16(row_at(used), c.u16(entry));
            copy_record_block(c, row_at(used) + season_size, entry + season_size);
            ++used;
        }
        c.set({{3, list}, {4, 1}});
        c.call(history_release, 0x1045efb4);
    }
    return rows;
}
}
