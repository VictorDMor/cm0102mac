// WEATHER.CPP, the set-up: 0x10432540 (the constructor), 0x10432690 (the destructor), 0x10432710 (the file load and the initial states), 0x10432d90
// (a region's lines) and 0x10432ea0 (a season's line), native-first.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module WEATHER.CPP`): no capture of ref-week reaches any of these five routines (they run when a
// career is set up), so the contract here comes from no capture. Each frame keeps the original's size and save image, so the callees (the file layer, the
// library's scan and format routines, the pool's refill) fall where the original's do. The arguments the callees read from the stack are written where they read
// them: the scan's pointers at sp+0x38.. of the season parser, and the buffers the callees write through (the file's line, the scan's outputs, the file spec and
// the name) are guest memory at the original's frame offsets. The constructor makes the two copies of the pascal strings and the walk over them in guest memory, as
// the original does: the walk stops at the second string's first zero byte, and the string has sixteen characters, so it reads the byte after the copy (sp+0x59),
// which nothing wrote: it is leftover stack, read where the original reads it. Every other local is native.
//
// Registers: the imports and callees observe r13-r31, so each call holds the original's (the load's r18-r31, the constructor's r26-r31, the season parser's r27-r31);
// the callers read r5-r10 after the constructor and r3, r7-r10 after the region parser (tools/register_contract.py --after), left by the callees that return last.
#include "weather.hpp"
#include "weather_detail.hpp"
#include "guest_fpu.hpp"
#include "guest_values.hpp"
#include <bit>

namespace cm::aot::weather {
namespace {
using guest::Frame;
using namespace detail;

// The double the original builds on its frame from a signed integer: the high word 0x43300000 beside the integer with its sign bit flipped.
double biased(std::int32_t value) {
    return std::bit_cast<double>((std::uint64_t(0x43300000u) << 32) | (std::uint32_t(value) ^ 0x80000000u));
}
}

// ---- 0x10432ea0 ---------------------------------------------------------------------------------------------------------------------
std::uint32_t parse_season(Cpu& c, std::uint32_t, std::uint32_t file, std::uint32_t season) {
    Frame frame(c, 0x10432ea0, 0x990, {.first_gpr = 27});
    const auto message = c.toc(toc::message_buffer);   // r29
    const auto pool = c.toc(toc::strings);              // r30
    c.set({{29, message}, {30, pool}, {31, season}});
    if (file == 0) {
        report(c, frame, 0x10432ed8, 0x7c, 0x74, 0xea);
        c.set(4, c.toc(toc::success_flag));
        return guest::result(c, 0);
    }
    const auto line = frame.at(0x1a8);
    c.set({{3, file}, {4, line}});
    c.call(routine::read_line, 0x10432f2c);
    if (std::int8_t(c.r(3)) == 0) return guest::result(c, 0);
    // The scan's outputs are words on this frame: the season's text (sp+0xe0, 200 bytes), the day (0x70) and the seventeen thresholds from 0x9c in order; the
    // first five of its pointers are registers, the other thirteen the stack words from sp+0x38.
    const auto day = frame.at(0x70), first_threshold = frame.at(0x9c);
    for (std::uint32_t n = 0; n < 13; ++n) c.put32(frame.at(0x38 + 4 * n), first_threshold + 4 * (n + 4));
    c.set({{27, frame.at(0xdc)}, {28, frame.at(0xd8)}, {29, frame.at(0xd4)}, {3, line}, {4, pool + text::season_format}, {5, frame.at(0xe0)}, {6, day},
           {7, first_threshold}, {8, first_threshold + 4}, {9, first_threshold + 8}, {10, first_threshold + 12}});
    c.call(routine::scan, 0x10432fc8);
    if (c.r(3) != 0x13) return guest::result(c, 0);
    c.put16(season, c.u32(day));
    for (std::uint32_t n = 0; n < 17; ++n) c.put8(season + 2 + n, c.u32(first_threshold + 4 * n));
    return guest::result(c, 1);
}

// ---- 0x10432d90 ---------------------------------------------------------------------------------------------------------------------
std::uint32_t parse_region(Cpu& c, std::uint32_t object, std::uint32_t file, std::uint32_t region) {
    Frame frame(c, 0x10432d90, 0x820, {.first_gpr = 29});
    c.set({{29, object}, {30, file}, {31, region}});
    const auto line = frame.at(0x38);
    c.set({{3, file}, {4, line}});
    c.call(routine::read_line, 0x10432dc0);
    if (std::int8_t(c.r(3)) == 0) return guest::result(c, 0);
    // "id name": the region's first word and its name (a string from +4).
    const auto pool = c.toc(toc::strings);
    c.set({{4, pool + text::region_format}, {5, region}, {3, line}, {6, region + 4}});
    c.call(routine::scan, 0x10432de8);
    if (std::int32_t(c.r(3)) != 2) return guest::result(c, 0);
    // The four seasons, each a line.
    constexpr std::uint32_t backs[4] = {0x10432e08, 0x10432e28, 0x10432e48, 0x10432e68};
    std::uint32_t ok = 0;
    for (unsigned n = 0; n < 4; ++n) {
        const auto season = region + region::seasons + n * region::season_size;
        guest::enter(c, backs[n], {object, file, season});
        ok = parse_season(c, object, file, season);
        if (std::int8_t(ok) == 0) return guest::result(c, 0);
    }
    // The last answer as a flag (the compiler's neg/or/shift of a signed byte).
    return guest::result(c, std::int8_t(ok) != 0 ? 1 : 0);
}

// ---- 0x10432710 ---------------------------------------------------------------------------------------------------------------------
void load(Cpu& c, std::uint32_t object) {
    Frame frame(c, 0x10432710, 0x560, {.first_gpr = 18});
    const auto entry_20 = c.r(20);
    const auto pool_text = c.toc(toc::strings);                 // r27
    const auto doubles = c.toc(toc::doubles);                   // r21
    const Pool pool(c);                                         // r22..r25: the salt, the pool's start and end and the cursor (cells)
    const auto slot_count = c.toc(toc::slot_count);             // r26: the address of the number of slots
    const auto flag = c.toc(toc::success_flag);                 // r29
    const auto message = c.toc(toc::message_buffer);            // r28
    c.set({{30, object}, {21, doubles}, {22, pool.salt}, {23, pool.start}, {24, pool.end}, {25, pool.cursor}, {26, slot_count}, {27, pool_text}, {28, message},
           {29, flag}});
    // A failure of the file or of an allocation: the report, the game's exit and, once the file is open, its close (the generated exit never returns).
    std::uint32_t file = 0;
    const auto fail = [&](std::uint32_t at, std::int32_t name, std::int32_t extension, std::uint32_t line, bool close_file) {
        report(c, frame, at, name, extension, line);
        c.set(3, 0xffffffffu);
        c.call(routine::exit, at + 0x44);
        if (close_file) {
            c.set(3, file);
            c.call(routine::close, at + 0x4c);
        }
    };
    c.set({{3, pool_text + text::directory}, {4, pool_text + text::file_name}});
    c.call(routine::folder_path, 0x10432754);
    c.set(4, pool_text + text::mode_read);
    c.call(routine::open_file, 0x1043275c);
    file = c.r(3);
    c.set(31, file);
    if (file == 0) return fail(0x10432778, 0x108, 0x60, 0x68, false);
    const auto line = frame.at(0x128);
    c.set({{4, line}, {3, file}});
    c.call(routine::read_line, 0x104327c8);
    if (std::int8_t(c.r(3)) == 0) return fail(0x104327e4, 0xe8, 0x58, 0x6f, true);
    // The region count into the object's third word.
    c.set({{3, line}, {4, pool_text + text::count_format}, {5, object + object::region_count}});
    c.call(routine::scan, 0x10432844);
    if (std::int32_t(c.r(3)) != 1) return fail(0x10432860, 0xc8, 0x50, 0x75, true);
    // The regions' block (0x6e bytes each, a signed count and the wrapping product) and the states' (four bytes per slot).
    c.set(3, std::uint32_t(c.i32(object + object::region_count)) * region::size);
    c.call(routine::allocate, 0x104328bc);
    c.put32(object + object::regions, c.r(3));
    if (c.u32(object + object::regions) == 0) return fail(0x104328e0, 0xa8, 0x48, 0x7e, true);
    c.set(3, std::uint32_t(c.i32(slot_count)) * state::size);
    c.call(routine::allocate, 0x1043293c);
    c.put32(object + object::states, c.r(3));
    if (c.u32(object + object::states) == 0) return fail(0x10432960, 0x88, 0x40, 0x86, true);
    // The regions: each a region line and its four seasons; a short file stops after the first, an unreadable first one is fatal.
    c.set({{19, 0}, {18, 0}});
    for (std::int32_t at = 0; at < c.i32(object + object::region_count); ++at) {
        const auto region = c.u32(object + object::regions) + std::uint32_t(at) * region::size;
        guest::enter(c, 0x104329d0, {object, file, region});
        const auto parsed = parse_region(c, object, file, region);
        if (std::int8_t(parsed) == 0) {
            if (at == 0) return fail(0x104329f4, 0x68, 0x38, 0x92, true);
            break;
        }
        c.set({{18, std::uint32_t(at + 1) * region::size}, {19, std::uint32_t(at + 1)}});
    }
    // The initial states. r27-r29 hold the divisions' constants from here, r18 the slot, r19 its offset and r20 the last remainder.
    std::uint32_t last_remainder = entry_20;
    std::uint32_t number = 0;
    c.set({{18, 0}, {27, 0x51eb851fu}, {28, 0x43300000u}, {29, 0x55555556u}, {19, 0}});
    const auto hold = [&] {
        c.set({{18, number}, {19, number * state::size}, {20, last_remainder}, {21, doubles}, {22, pool.salt}, {23, pool.start}, {24, pool.end},
               {25, pool.cursor}, {26, slot_count}, {27, 0x51eb851fu}, {28, 0x43300000u}, {29, 0x55555556u}, {30, object}, {31, file}});
    };
    guest::Fpu fp(c);
    // r4-r6 at the end (the file's close passes them on, and the constructor's callers read r5-r10): the last slot's byte 3 leaves the remainder, the product's high word
    // (the division by 3's multiply) and the sum.
    std::uint32_t left_4 = 0, left_5 = 0, left_6 = 0;
    for (; std::int32_t(number) < c.i32(slot_count); ++number) {
        const auto offset = number * state::size;
        // Bytes 0..2: half of two draws below 100 (each a signed remainder of the sample plus the salt), truncated toward zero.
        constexpr std::uint32_t first_backs[3] = {0x10432aa0, 0x10432b74, 0x10432c4c}, second_backs[3] = {0x10432aec, 0x10432bc0, 0x10432c98};
        for (std::uint32_t k = 0; k < 3; ++k) {
            pool.advance(first_backs[k], hold);
            const auto first = pool.sum() % 100;
            last_remainder = std::uint32_t(first);
            pool.advance(second_backs[k], hold);
            const auto second = pool.sum() % 100;
            const auto bias = c.f64(doubles + 8);
            const auto half = c.f64(doubles);
            const auto bits = fp.fctiwz(0, fp.fmul(half, fp.fsub(biased(first + second), bias)));
            c.put8(c.u32(object + object::states) + offset + k, std::uint32_t(bits));
        }
        // Byte 3: one draw modulo 3 (a signed remainder, as the original stores it).
        pool.advance(0x10432d24, hold);
        const auto sum = pool.sum();
        c.put8(c.u32(object + object::states) + offset + state::wind, std::uint32_t(sum % 3));
        left_4 = std::uint32_t(sum % 3);
        left_5 = std::uint32_t((std::int64_t(0x55555556) * sum) >> 32);
        left_6 = std::uint32_t(sum);
    }
    if (number != 0) c.set({{18, number}, {19, number * state::size}, {20, last_remainder}, {4, left_4}, {5, left_5}, {6, left_6}});
    c.set(3, file);
    c.call(routine::close, 0x10432d78);
}

// ---- 0x10432690 ---------------------------------------------------------------------------------------------------------------------
std::uint32_t destroy(Cpu& c, std::uint32_t object, std::uint32_t deleting) {
    Frame frame(c, 0x10432690, 0x40, {.first_gpr = 30});
    c.set({{30, object}, {31, deleting}});
    if (object != 0) {
        if (const auto regions = c.u32(object + object::regions); regions != 0) {
            c.set(3, regions);
            c.call(routine::release, 0x104326c0);
            c.put32(object + object::regions, 0);
        }
        if (const auto states = c.u32(object + object::states); states != 0) {
            c.set(3, states);
            c.call(routine::release, 0x104326d8);
            c.put32(object + object::states, 0);
        }
        if (std::int16_t(deleting) > 0) {
            c.set(3, object);
            c.call(routine::delete_object, 0x104326f0);
        }
    }
    return guest::result(c, object);
}

// ---- 0x10432540 ---------------------------------------------------------------------------------------------------------------------
std::uint32_t construct(Cpu& c, std::uint32_t object) {
    Frame frame(c, 0x10432540, 0x350, {.first_gpr = 26});
    const auto pool = c.toc(toc::strings);               // r29
    const auto first = c.toc(toc::name_first);           // r30
    const auto second = c.toc(toc::name_second);         // r31
    c.set({{27, object}, {29, pool}, {30, first}, {31, second}});
    // The scratch file's spec: the name is the two pascal strings interleaved (the second's characters at the odd places, the first's at the even ones), its
    // length byte the two lengths' sum. The original copies the strings into its frame (16 and 17 bytes) and walks the copies up to the first zero byte of the
    // second: its sixteen characters, then the byte after the copy (sp+0x59), which no one wrote, so the walk is as long as the stack's leftover makes it;
    // the first copy's walk runs into the second's length byte; r26 ends past the first string's last byte read. The copies and the walk are made as the original
    // does, so the walk reads the same bytes.
    const auto first_copy = frame.at(0x38), second_copy = frame.at(0x48), name = frame.at(0xa4), spec = frame.at(0x5c);
    for (;;) {
        c.set(28, 0);
        for (unsigned word = 0; word < 4; ++word) c.put32(second_copy + 4 * word, c.u32(second + 4 * word));
        c.put8(second_copy + 16, c.u8(second + 16));
        for (unsigned word = 0; word < 4; ++word) c.put32(first_copy + 4 * word, c.u32(first + 4 * word));
        std::uint32_t walked = 0;
        for (; c.i8(second_copy + 1 + walked) != 0; ++walked) {
            c.put8(name + 1 + 2 * walked, c.u8(second_copy + 1 + walked));
            c.put8(name + 2 + 2 * walked, c.u8(first_copy + 1 + walked));
        }
        c.set(26, first_copy + 1 + walked);
        c.put8(name, c.u8(second_copy) + c.u8(first_copy));
        // The registers the original holds at the call: the second string's first three words in r10, r9 and r8 (loaded for its copy), its length in r7.
        c.set({{10, c.u32(second)}, {9, c.u32(second + 4)}, {8, c.u32(second + 8)}, {7, c.u8(second_copy)}, {6, spec}, {5, name}, {4, 0}, {3, 0}});
        c.call(routine::make_file_spec, 0x1043260c);
        c.set(2, c.u32(frame.at(0x14)));
        const bool found = std::int16_t(c.r(3)) == 0;
        if (found) c.set(28, 1);
        if (found) break;
        // Not found: ask for the CD, then look again.
        c.set({{3, frame.at(0x26c)}, {4, pool + text::insert_title}});
        c.call(routine::copy_string, 0x10432630);
        c.set({{3, frame.at(0x1a4)}, {4, pool + text::insert_message}});
        c.call(routine::copy_string, 0x1043263c);
        c.set({{3, frame.at(0x26c)}, {4, frame.at(0x1a4)}, {5, 1}});
        c.call(routine::dialog, 0x1043264c);
    }
    c.put32(object + object::region_count, 0);
    c.put32(object + object::regions, 0);
    c.put32(object + object::states, 0);
    guest::enter(c, 0x1043266c, {object});
    load(c, object);
    return guest::result(c, object);
}
}
