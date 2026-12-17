// FIX_MAN.CPP block 2: the season objects' lifecycle and files (tools/fix_man_audit.py). The constructor, the destructor and
// the re-target of a season object, the save and load of its fixtures_<year>.tmp, and the first object's two files
// (club_dates.tmp, check_fixture_legs.tmp). File and save handling: every file call keeps its arguments, buffer sizes, counts
// and failure paths. Native-first; each routine keeps its frame because it calls and its assertions' buffers live there
// (fix_man.hpp). The registers a routine's assertion report saves are set where the original holds them.
#include "english_competition_rules.hpp"
#include "fix_man.hpp"
#include "fix_man_detail.hpp"
#include "inter_amer_cup_retirement.hpp"
#include <algorithm>
#include <array>

namespace cm::aot::fix_man {
namespace {
using guest::Cpu;
using guest::Frame;
using namespace detail;

// The C library and helpers the unit calls (all still generated; reached with c.call).
namespace libc {
constexpr std::uint32_t allocate_array = 0x10775130;  // (bytes): heap block, 0 on failure
constexpr std::uint32_t free_array = 0x10775170;      // (block)
constexpr std::uint32_t delete_object = 0x107735a0;   // (object): frees a heap object
constexpr std::uint32_t leap_year = 0x10718440;       // DATE.CPP (year): a nonzero byte in a leap year
constexpr std::uint32_t absolute = 0x10775550;        // abs(int)
constexpr std::uint32_t copy_text = 0x10727890;       // (to, from): a text from the unit's pool
constexpr std::uint32_t alert = 0x10769b60;           // (text, title, kind): the modal alert
constexpr std::uint32_t join_path = 0x10746280;       // (folder, name): the path of a file in the temporary folder
constexpr std::uint32_t open_file = 0x10739de0;       // (path, mode): the file, 0 on failure
constexpr std::uint32_t read = 0x10775fe0;            // (buffer, size, count, file): the count read
constexpr std::uint32_t write = 0x10776360;           // (buffer, size, count, file): the count written
constexpr std::uint32_t close_file = 0x107766f0;      // (file)
constexpr std::uint32_t remove_file = 0x10776690;     // (name)
constexpr std::uint32_t seek = 0x10777f10;            // (file, offset, origin): 0 on success
constexpr std::uint32_t clear_bytes = 0x10778300;     // memset(block, value, size)
constexpr std::uint32_t format = 0x1077b720;          // sprintf(buffer, format, ...)
constexpr std::uint32_t exit_game = 0x1076f7d0;       // exit(status)
constexpr std::uint32_t make_spec = 0x1077fee0;       // the import glue of FSMakeFSSpec (vref, dirid, name, spec): 0 when found
}

constexpr std::uint32_t day_count = 0x16e;     // days[366]
constexpr std::uint32_t exit_failure = 0xffffffff;
constexpr std::uint32_t first_read_version = 0x3e030;  // the save versions that keep the legs list

// The call of a routine that still runs generated code: arguments r3.., the original return address, r3 back.
std::uint32_t call(Cpu& c, std::uint32_t target, std::uint32_t back, std::initializer_list<std::uint32_t> arguments = {}) {
    unsigned n = 3;
    for (const auto value : arguments) c.set(n++, value);
    c.call(target, back);
    return c.r(3);
}

// The path of a file of the temporary folder, opened with the mode of the pool at `mode`: the file, 0 on failure.
// `joined` and `opened` are the addresses after the original's two calls.
std::uint32_t open_in_temp(Cpu& c, std::uint32_t name, std::uint32_t mode, std::uint32_t joined, std::uint32_t opened) {
    const auto path = call(c, libc::join_path, joined, {pool(c) + pool_offset::temp_folder, name});
    return call(c, libc::open_file, opened, {path, pool(c) + mode});
}

// The kinds' lists are freed per slot array; these are the addresses after the original's three calls of list::destroy.
using Three = std::array<std::uint32_t, 3>;

// The registers a free loop holds as the original does: the day, its offset (day * 0xc), its entry, the kind and the kind * 4.
// The list destroy and free calls save them on the stack, where the bytes stay (a later frame's leftovers).
struct FreeRegisters { unsigned day, offset, entry, kind, kind_offset; };
constexpr FreeRegisters destroy_registers{26, 28, 27, 25, 29}, retarget_registers{22, 25, 24, 23, 26};

// Destroys and clears every list of one day's three slots (the arrays' pointers are loaded afresh each time).
void free_day_lists(Cpu& c, std::uint32_t day, std::uint32_t entry, const Three& after_destroy, const FreeRegisters& r) {
    c.set({{r.day, day}, {r.offset, day * season::day_size}, {r.entry, entry}});
    std::uint32_t k = 0;
    for (; std::int16_t(k) < c.i8(c.toc(toc::list_kinds)); ++k) {
        c.set({{r.kind, k}, {r.kind_offset, k * 4}});
        for (unsigned slot = 0; slot < 3; ++slot) {
            const auto list = c.u32(c.u32(entry + slot * 4) + k * 4);
            if (list == 0) continue;
            call(c, list::destroy, after_destroy[slot], {list, 1});
            c.put32(c.u32(entry + slot * 4) + k * 4, 0);
        }
    }
    c.set({{r.kind, k}, {r.kind_offset, k * 4}});
}

// What differs between the constructor's and the re-target's building of a day's lists.
struct BuildSite {
    Three after_allocate, after_construct;
    std::uint32_t assertion_at, name, extension, line;
    unsigned index_register, offset_register, allocation_register;  // the original's counters (an assertion report saves them)
};

// Allocates and constructs the lists of every kind of one day (three slots); false once the assertion has run because a
// list could not be allocated.
bool build_day_lists(Cpu& c, const Frame& frame, std::uint32_t entry, const BuildSite& site) {
    std::uint32_t k = 0;
    c.set({{site.index_register, 0}, {site.offset_register, 0}});
    for (; std::int16_t(k) < c.i8(c.toc(toc::list_kinds)); ++k) {
        c.set({{site.index_register, k}, {site.offset_register, k * 4}});
        for (unsigned slot = 0; slot < 3; ++slot) {
            const auto list = call(c, routine::allocate, site.after_allocate[slot], {list::size});
            c.set(site.allocation_register, list);
            if (list != 0) call(c, list::construct, site.after_construct[slot], {list});
            c.put32(c.u32(entry + slot * 4) + k * 4, list);
        }
        if (c.u32(c.u32(entry) + k * 4) == 0 || c.u32(c.u32(entry + 4) + k * 4) == 0 || c.u32(c.u32(entry + 8) + k * 4) == 0) {
            assertion(c, frame, site.assertion_at, site.name, site.extension, site.line, {});
            return false;
        }
    }
    c.set({{site.index_register, k}, {site.offset_register, k * 4}});
    return true;
}

// The constructor's first step for the primary object without a previous one: asks the system for the CD's volume (the
// original joins the volume name and the disc name into a Pascal string, interleaving their characters) and alerts until it
// is found. The strings are copied into the frame, where the original reads them back.
void wait_for_disc(Cpu& c, const Frame& frame) {
    const auto name = c.toc(toc::cd_name), volume = c.toc(toc::cd_volume);
    for (;;) {
        c.set(22, 0);
        for (std::uint32_t i = 0; i < 16; i += 4) {
            c.put32(frame.at(0x98 + i), c.u32(volume + i));
            c.put32(frame.at(0x48 + i), c.u32(name + i));
        }
        c.put8(frame.at(0xa8), c.u8(volume + 16));
        auto out = frame.at(0xf5), from_volume = frame.at(0x99), from_name = frame.at(0x49);
        while (c.i8(from_volume) != 0) {
            const auto first = c.u8(from_volume++), second = c.u8(from_name++);
            c.put8(out, first);
            c.put8(out + 1, second);
            out += 2;
        }
        c.set(20, from_name);
        c.put8(frame.at(0xf4), c.u8(frame.at(0x98)) + c.u8(frame.at(0x48)));
        const auto status = call(c, libc::make_spec, 0x104880dc, {0, 0, frame.at(0xf4), frame.at(0xac)});
        c.set(2, c.u32(c.sp() + 0x14));
        if (std::int16_t(status) == 0) {
            c.set(22, 1);
            return;
        }
        call(c, libc::copy_text, 0x10488100, {frame.at(0x2bc), pool(c)});
        call(c, libc::copy_text, 0x1048810c, {frame.at(0x1f4), pool(c) + 0xa});
        call(c, libc::alert, 0x1048811c, {frame.at(0x2bc), frame.at(0x1f4), 1});
    }
}
}

std::uint32_t season_construct(Cpu& c, std::uint32_t object, std::uint32_t year, std::uint32_t previous, std::uint32_t primary) {
    Frame frame(c, 0x10487ff0, 0x3c0, {.first_gpr = 20});
    c.set({{21, year}, {23, primary}, {24, previous}, {25, flag(c)}, {26, buffer(c)}, {27, c.toc(toc::list_kinds)},
           {28, pool(c)}, {29, c.toc(toc::cd_name)}, {30, c.toc(toc::cd_volume)}, {31, object}});
    if (previous == 0 && std::int8_t(primary) != 0) wait_for_disc(c, frame);
    c.put32(object + season::next, previous);
    c.put32(object + season::pending, 0);
    c.put8(object + season::primary, primary);
    if (std::int8_t(c.u8(object + season::primary)) != 0) {
        c.link(0x10488158);
        club_dates_allocate(c);
        const auto version = call(c, libc::absolute, 0x10488164, {c.u32(c.toc(toc::save_version))});
        if (std::int32_t(version) >= std::int32_t(first_read_version)) {
            c.link(0x10488178);
            legs_load(c);
        }
    }
    c.put16(object + season::year, year);
    c.put8(object + season::leap, std::int8_t(call(c, libc::leap_year, 0x10488184, {year})) != 0 ? 1 : 0);
    // The kinds' arrays, then their lists, day by day.
    const BuildSite site{{0x10488280, 0x1048829c, 0x104882b8}, {0x1048828c, 0x104882a8, 0x104882c4}, 0x10488310, 0x58, 0x38, 0xba,
                         22, 29, 20};
    constexpr Three after_array{0x104881bc, 0x104881d4, 0x104881e8};
    for (std::uint32_t day = 0; std::int16_t(day) < std::int16_t(day_count); ++day) {
        const auto entry = object + day * season::day_size;
        c.set({{23, day}, {30, day * season::day_size}});
        for (unsigned slot = 0; slot < 3; ++slot) {
            const auto bytes = std::uint32_t(std::int32_t(c.i8(c.toc(toc::list_kinds)))) << 2;
            c.put32(entry + slot * 4, call(c, libc::allocate_array, after_array[slot], {bytes}));
            if (slot == 0) c.set(24, entry);
        }
        if (c.u32(entry) == 0 || c.u32(entry + 4) == 0 || c.u32(entry + 8) == 0) {
            assertion(c, frame, 0x10488224, 0x78, 0x40, 0xaf, {});
            return object;
        }
        if (!build_day_lists(c, frame, entry, site)) return object;
    }
    // The loop's registers as the original leaves them: season_load keeps r23 until its file call, whose import sees it.
    c.set({{23, day_count}, {30, day_count * season::day_size}});
    c.link(0x10488390);
    season_load(c, object);
    return object;
}

std::uint32_t season_destroy(Cpu& c, std::uint32_t object, std::uint32_t flags) {
    // The prologue runs before the null test, as the original's: its image is left on the stack on every path.
    Frame frame(c, 0x104883b0, 0x90, {.first_gpr = 23});
    if (object == 0) return 0;
    c.set({{23, object}, {24, flags}, {25, pool(c)}, {26, buffer(c)}, {30, c.toc(toc::club_dates)}, {31, c.toc(toc::list_kinds)}});
    if (const auto pending = c.u32(object + season::pending); pending != 0) call(c, list::destroy, 0x104883f0, {pending, 1});
    c.link(0x104883fc);
    if (!season_save(c, object, false)) assertion(c, frame, 0x10488418, 0x40, 0x38, 0xe3, {});
    for (std::uint32_t day = 0; day < day_count; ++day) {
        const auto entry = object + day * season::day_size;
        free_day_lists(c, day, entry, {0x10488490, 0x104884b4, 0x104884d8}, destroy_registers);
        c.set(25, entry);  // the original's r25 holds the entry for the three frees
        call(c, libc::free_array, 0x1048850c, {c.u32(entry)});
        call(c, libc::free_array, 0x10488514, {c.u32(entry + 4)});
        call(c, libc::free_array, 0x1048851c, {c.u32(entry + 8)});
    }
    c.set({{destroy_registers.day, day_count}, {destroy_registers.offset, day_count * season::day_size}});
    if (std::int8_t(c.u8(object + season::primary)) != 0) {
        if (const auto next = c.u32(object + season::next); next != 0) {
            c.link(0x10488550);
            season_destroy(c, next, 1);
            c.put32(object + season::next, 0);
        }
        call(c, libc::free_array, 0x10488560, {c.u32(c.toc(toc::club_dates))});
        c.put32(c.toc(toc::club_dates), 0);
    }
    if (std::int16_t(flags) > 0) call(c, libc::delete_object, 0x10488578, {object});
    return object;
}

bool season_retarget(Cpu& c, std::uint32_t object, std::uint32_t year) {
    Frame frame(c, 0x10488590, 0xc0, {.first_gpr = 21});  // before the year test, as the original's prologue
    const auto wanted = year & 0xffff;
    if (wanted == c.u16(object + season::year)) return true;
    c.set({{21, year}, {27, flag(c)}, {28, buffer(c)}, {29, c.toc(toc::list_kinds)}, {30, pool(c)}, {31, object}});
    c.link(0x104885d8);
    if (!season_save(c, object, false)) {
        assertion(c, frame, 0x104885f4, 0x68, 0x40, 0x126, {});
        return false;
    }
    // The next object already holds the wanted year: it moves to the year on the other side of this object's.
    if (const auto next = c.u32(object + season::next); next != 0 && wanted == c.u16(next + season::year)) {
        const auto held = c.u16(next + season::year);
        if (c.u16(object + season::year) == held + 1) {
            c.link(0x10488670);
            season_retarget(c, next, (held - 1) & 0xffff);
        } else {
            c.link(0x10488678);
            season_retarget(c, next, (held + 1) & 0xffff);
        }
    }
    for (std::uint32_t day = 0; day < day_count; ++day)
        free_day_lists(c, day, object + day * season::day_size, {0x104886b4, 0x104886d8, 0x104886fc}, retarget_registers);
    c.set({{retarget_registers.day, day_count}, {retarget_registers.offset, day_count * season::day_size}});
    if (const auto next = c.u32(object + season::next);
        next != 0 && wanted == c.u16(next + season::year) && std::int8_t(c.u8(object + season::primary)) != 0) {
        c.link(0x10488770);
        season_destroy(c, next, 1);
        c.put32(object + season::next, 0);
    }
    c.put16(object + season::year, year);
    c.put8(object + season::leap, std::int8_t(call(c, libc::leap_year, 0x10488784, {c.u16(object + season::year)})) != 0 ? 1 : 0);
    const BuildSite site{{0x104887c4, 0x104887e0, 0x104887fc}, {0x104887d0, 0x104887ec, 0x10488808}, 0x10488854, 0x48, 0x38, 0x170,
                         22, 25, 21};
    for (std::uint32_t day = 0; std::int16_t(day) < std::int16_t(day_count); ++day) {
        const auto entry = object + day * season::day_size;
        c.set({{22, 0}, {23, day}, {24, entry}, {25, 0}, {26, day * season::day_size}});
        if (!build_day_lists(c, frame, entry, site)) return false;
    }
    // The loop's registers as the original leaves them: season_load keeps r23 until its file call, whose import sees it.
    c.set({{23, day_count}, {26, day_count * season::day_size}});
    c.link(0x104888d4);
    season_load(c, object);
    return true;
}

bool season_save(Cpu& c, std::uint32_t object, std::uint32_t recurse) {
    Frame frame(c, 0x1048a580, 0x110, {.first_gpr = 20});
    c.set({{25, c.toc(toc::list_kinds)}, {26, pool(c)}, {27, object}, {28, recurse}, {30, flag(c)}, {31, buffer(c)}});
    const auto name = object + season::file_name;
    const auto count = frame.at(0x38);  // the number of fixtures written, also its place in the file
    c.put32(count, 0);
    call(c, libc::format, 0x1048a5c0, {name, pool(c) + pool_offset::fixtures_file, c.u16(object + season::year)});
    const auto file = open_in_temp(c, name, pool_offset::write_mode, 0x1048a5cc, 0x1048a5d4);
    c.set(29, file);
    if (file == 0) {
        assertion(c, frame, 0x1048a5f0, 0xbc, 0x54, 0x69e, {});
        return false;
    }
    if (call(c, libc::write, 0x1048a648, {count, 4, 1, file}) != 1) {
        assertion(c, frame, 0x1048a664, 0x9c, 0x4c, 0x6aa, {});
        call(c, libc::close_file, 0x1048a6a8, {file});
        return false;
    }
    // Every list of every day, slot by slot: the cursor goes to the head, then each fixture is written (0x50 bytes).
    struct Slot { std::uint32_t after_next, after_write; };
    constexpr std::array<Slot, 3> slots{Slot{0x1048a704, 0x1048a6ec}, Slot{0x1048a74c, 0x1048a734}, Slot{0x1048a794, 0x1048a77c}};
    const auto kinds = std::max<std::int32_t>(c.i8(c.toc(toc::list_kinds)), 0);
    for (std::uint32_t day = 0; day < day_count; ++day) {
        const auto entry = object + day * season::day_size;
        for (std::int32_t k = 0; k < c.i8(c.toc(toc::list_kinds)); ++k) {
            // The loop's registers as the original holds them: the writes reach file imports, whose inputs include r13-r31.
            c.set({{20, std::uint32_t(k)}, {21, day}, {22, entry}, {23, day * season::day_size}, {24, std::uint32_t(k) * 4}});
            for (unsigned slot = 0; slot < 3; ++slot) {
                const auto first = c.u32(c.u32(entry + slot * 4) + std::uint32_t(k) * 4);
                c.put32(first + list::cursor, c.u32(first + list::head));
                for (;;) {
                    const auto list = c.u32(c.u32(entry + slot * 4) + std::uint32_t(k) * 4);
                    const auto item = record_list::next_item(c, list, slots[slot].after_next);
                    if (item == 0) break;
                    call(c, libc::write, slots[slot].after_write, {item, fixture::size, 1, file});
                    c.put32(count, c.u32(count) + 1);
                }
            }
        }
    }
    c.set({{20, std::uint32_t(kinds)}, {21, day_count}, {22, object + (day_count - 1) * season::day_size},
           {23, day_count * season::day_size}, {24, std::uint32_t(kinds) * 4}});
    if (call(c, libc::seek, 0x1048a7d4, {file, 0, 0}) != 0) {
        assertion(c, frame, 0x1048a7f0, 0x7c, 0x44, 0x6d1, {});
        call(c, libc::close_file, 0x1048a834, {file});
        return false;
    }
    if (call(c, libc::write, 0x1048a850, {count, 4, 1, file}) != 1) {
        assertion(c, frame, 0x1048a86c, 0x5c, 0x3c, 0x6d7, {});
        call(c, libc::close_file, 0x1048a8b0, {file});
        return false;
    }
    call(c, libc::close_file, 0x1048a8c0, {file});
    if (c.u32(count) == 0) call(c, libc::remove_file, 0x1048a8d4, {name});  // the bare name, not the temporary folder's path
    if (std::int8_t(recurse) != 0 && std::int8_t(c.u8(object + season::primary)) != 0) {
        if (const auto next = c.u32(object + season::next); next != 0) {
            c.link(0x1048a8fc);
            if (!season_save(c, next, true)) return false;
        }
        c.link(0x1048a910);
        club_dates_save(c);
        c.link(0x1048a914);
        legs_save(c);
    }
    return true;
}

void season_load(Cpu& c, std::uint32_t object) {
    Frame frame(c, 0x1048a930, 0x1b0, {.first_gpr = 22});
    c.set({{22, object}, {25, c.toc(toc::row_table)}, {26, c.toc(toc::row_count)}, {27, c.toc(toc::records)},
           {28, c.toc(toc::clubs)}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
    const auto name = object + season::file_name;
    call(c, libc::format, 0x1048a970, {name, pool(c) + pool_offset::fixtures_file, c.u16(object + season::year)});
    if (c.u16(object + season::year) < 0x7bc) return;
    const auto file = open_in_temp(c, name, pool_offset::read_mode, 0x1048a988, 0x1048a990);
    if (file == 0) return;
    c.set(23, file);
    const auto count = frame.at(0x38);
    const auto buffer_at = frame.at(0x12c);  // the fixture being read (0x50 bytes)
    if (call(c, libc::read, 0x1048a9ac, {count, 4, 1, file}) != 1) {
        assertion(c, frame, 0x1048a9c8, 0x10c, 0x64, 0x72f, {});
        call(c, libc::close_file, 0x1048aa0c, {file});
        return;
    }
    // An assertion of the reader that then leaves the game (the exit comes back here when the host lets it).
    const auto assertion_exit = [&](std::uint32_t at, std::uint32_t names, std::uint32_t extension, std::uint32_t line, std::uint32_t back) {
        assertion(c, frame, at, names, extension, line, {});
        call(c, libc::exit_game, back, {exit_failure});
    };
    std::uint32_t n = 0;
    for (; std::int32_t(n) < c.i32(count); ++n) {
        c.set(24, n);
        if (call(c, libc::read, 0x1048aa30, {buffer_at, fixture::size, 1, file}) != 1) {
            assertion(c, frame, 0x1048aa4c, 0xec, 0x5c, 0x73d, {});
            call(c, libc::close_file, 0x1048aa90, {file});
            return;
        }
        // The two hooks the generator puts at 0x1048aa94 (english_rules, inter_amer_cup_retirement): the loaded Premier League
        // fixture's named reserves, and the retired Inter-American Cup's pending fixtures, which are dropped.
        english_rules::loaded_premier_fixture(c, buffer_at);
        if (inter_amer_cup_cancel_pending(c.s, buffer_at)) continue;
        const auto home_id = c.u32(buffer_at + fixture::home_id), away_id = c.u32(buffer_at + fixture::away_id);
        const auto competition_id = c.u32(buffer_at + fixture::competition_id), index = c.u32(buffer_at + fixture::row_index);
        if (home_id == 0xffffffff) assertion_exit(0x1048aab4, 0xcc, 0x54, 0x74a, 0x1048aaf8);
        c.put32(buffer_at + fixture::home, c.u32(c.toc(toc::clubs)) + home_id * club_record_size);
        if (away_id == 0xffffffff) assertion_exit(0x1048ab2c, 0xac, 0x4c, 0x750, 0x1048ab70);
        c.put32(buffer_at + fixture::away, c.u32(c.toc(toc::clubs)) + away_id * club_record_size);
        if (competition_id == 0xffffffff) assertion_exit(0x1048aba4, 0x8c, 0x44, 0x757, 0x1048abe8);
        else c.put32(buffer_at + fixture::record, c.u32(c.toc(toc::records)) + competition_id * competition_record_size);
        // The row the +4 id indexes, 0 for none (-1 or past the end).
        if (index == 0xffffffff || std::int32_t(index) >= c.i32(c.toc(toc::row_count)))
            c.put32(buffer_at + fixture::row, 0);
        else
            c.put32(buffer_at + fixture::row, c.u32(c.toc(toc::row_table)) + index * 0x50);
        const auto kind = std::int8_t(call(c, routine::competition_kind, 0x1048ac3c, {c.u32(buffer_at + fixture::record), buffer_at}));
        const auto list = c.u32(c.u32(object + c.u16(buffer_at + fixture::day) * season::day_size + c.u8(buffer_at + fixture::day_slot) * 4) +
                                std::uint32_t(std::int32_t(kind)) * 4);
        if (call(c, list::append, 0x1048ac6c, {list, buffer_at, fixture::size}) == 0) {
            assertion_exit(0x1048ac88, 0x6c, 0x3c, 0x784, 0x1048accc);
            call(c, libc::close_file, 0x1048acd4, {file});
            return;
        }
    }
    c.set(24, n);  // the loop's counter as the original leaves it: the close's import sees it
    call(c, libc::close_file, 0x1048acf0, {file});
}

void club_dates_allocate(Cpu& c) {
    Frame frame(c, 0x1048e2b0, 0xd0, {.first_gpr = 26});
    const auto cell = c.toc(toc::club_dates), clubs = c.toc(toc::club_count);
    c.set({{27, clubs}, {28, cell}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
    if (c.u32(cell) != 0) {
        assertion(c, frame, 0x1048e2f4, 0x90, 0x48, 0xfe3, {});
        return;
    }
    const auto array = call(c, libc::allocate_array, 0x1048e340, {c.u32(clubs) << 1});
    c.put32(cell, array);
    if (array == 0) {
        assertion(c, frame, 0x1048e360, 0x70, 0x40, 0xfeb, {});
        return;
    }
    const auto file = open_in_temp(c, pool(c) + pool_offset::club_dates_file, pool_offset::read_mode, 0x1048e3ac, 0x1048e3b4);
    c.set(26, file);
    if (file == 0) {
        call(c, libc::clear_bytes, 0x1048e44c, {c.u32(cell), 0, c.u32(clubs) << 1});
        return;
    }
    const auto read = call(c, libc::read, 0x1048e3d0, {c.u32(cell), 2, c.u32(clubs), file});
    if (c.u32(clubs) != read) assertion(c, frame, 0x1048e3f0, 0x50, 0x38, 0xff5, {});
    call(c, libc::close_file, 0x1048e434, {file});
}

void club_dates_save(Cpu& c) {
    Frame frame(c, 0x1048e460, 0xa0, {.first_gpr = 26});
    const auto cell = c.toc(toc::club_dates), clubs = c.toc(toc::club_count);
    c.set({{27, clubs}, {28, cell}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
    if (c.u32(cell) == 0) {
        assertion(c, frame, 0x1048e4a4, 0x68, 0x40, 0x1010, {});
        return;
    }
    const auto file = open_in_temp(c, pool(c) + pool_offset::club_dates_file, pool_offset::write_mode, 0x1048e4f0, 0x1048e4f8);
    c.set(26, file);
    if (file == 0) return;
    const auto written = call(c, libc::write, 0x1048e514, {c.u32(cell), 2, c.u32(clubs), file});
    if (c.u32(clubs) != written) assertion(c, frame, 0x1048e534, 0x48, 0x38, 0x101a, {});
    call(c, libc::close_file, 0x1048e578, {file});
}

void legs_load(Cpu& c) {
    Frame frame(c, 0x1048e8a0, 0x90, {.first_gpr = 26});
    const auto legs = c.toc(toc::legs_list);
    c.set({{28, legs}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
    call(c, list::clear, 0x1048e8c8, {legs});
    const auto file = open_in_temp(c, pool(c) + pool_offset::legs_file, pool_offset::read_mode, 0x1048e8d4, 0x1048e8dc);
    c.set(27, file);
    if (file == 0) return;
    const auto count = frame.at(0x38), leg = frame.at(0x44);  // a halfword, then each 0x10-byte leg
    call(c, libc::read, 0x1048e8f8, {count, 2, 1, file});
    for (std::uint32_t n = 0; std::int16_t(n) < c.i16(count); ++n) {
        c.set(26, n);
        if (call(c, libc::read, 0x1048e914, {leg, 0x10, 1, file}) != 1) assertion(c, frame, 0x1048e930, 0x54, 0x3c, 0x10b8, {});
        call(c, list::append, 0x1048e97c, {legs, leg, 0x10});
    }
    call(c, libc::close_file, 0x1048e998, {file});
}

void legs_save(Cpu& c) {
    Frame frame(c, 0x1048e9b0, 0x80, {.first_gpr = 27});
    const auto legs = c.toc(toc::legs_list);
    c.set({{28, legs}, {29, flag(c)}, {30, buffer(c)}, {31, pool(c)}});
    const auto count = frame.at(0x38);
    const auto legs_count = c.i16(legs + list::count);
    c.put16(count, legs_count);
    if (legs_count == 0) return;
    const auto file = open_in_temp(c, pool(c) + pool_offset::legs_file, pool_offset::write_mode, 0x1048e9ec, 0x1048e9f4);
    c.set(27, file);
    if (file == 0) return;
    call(c, libc::write, 0x1048ea10, {count, 2, 1, file});
    c.put32(legs + list::cursor, c.u32(legs + list::head));
    for (auto leg = record_list::next_item(c, legs, 0x1048ea8c); leg != 0; leg = record_list::next_item(c, legs, 0x1048ea8c))
        if (call(c, libc::write, 0x1048ea2c, {leg, 0x10, 1, file}) != 1) assertion(c, frame, 0x1048ea48, 0x44, 0x3c, 0x10df, {});
    call(c, libc::close_file, 0x1048ea9c, {file});
}
}
