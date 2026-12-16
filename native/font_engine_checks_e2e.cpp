// The font engine, end to end: the original engine against the build with the C++ entries, on what the game asks of it.
//
// The game's own font code (FONT.CPP, the same driver in both runs) drives the engine: for each font file a UI state holds (the
// snapshot's font records, found by the engine's stamps) a fresh record is built as FONT.CPP builds one (the memory object
// 0x10767460, the stream over a copy of the file 0x107631c0), then for each (style flags, size) the font code's own selector
// 0x10750320 creates the scaler, 0x10750580 renders and caches every character 0x20..0xff, and the engine's character
// entry 0x10760e30 renders every character the font's cmap maps. What each glyph hands back (its metrics, its bitmap's
// hash and the bitmap's address) is logged into guest memory; the run's dirty pages (the engine's heap, the glyph caches, the
// log) and the allocator tables are compared between the two runs byte for byte, then the record is released through the
// font code's own 0x10750200. The two runs are two forked children: the original with every hook declining, the other with the
// routed entries (the production path). A run reports the engine entries the dispatcher saw, the sizes and styles it covered.
//
// The hinted mode (--end-to-end-hinted, font_engine_end_to_end_hinted): the same two runs, but the glyphs are rendered with the hinter on, through the
// engine's own entries (the game never asks: FONT.CPP passes hint = 0 and cmd = 2). For each style set and size the font code's selector makes the
// scaler as before, then for each (hint flag, command, quality) variant the hinter is released (purge level 2) and the font's global hint data
// (sfnt + 0x38) is released, so the variant makes both again; T2K_NewTransformation 0x1075eef0 is called with the variant's hint flag, and the engine's
// character entry 0x10760e30 with its command on each character code the font maps. The commands reach the hinter through prepare_hinting
// 0x1075eb10: a grid bit (cmd & 0x281) makes the glyph go through the autogridder 0x107552b0; hint = 1 prepares it at the transformation.
#include "font_engine_checks.hpp"
#include "support/font_settings.hpp"
#include "support/routine_outcomes.hpp"
#include "allocator_adapter.hpp"
#include "application_exit.hpp"
#include "font_engine_adapter.hpp"
#include "guest_abi.hpp"
#include "routine_check.hpp"
#include <sys/mman.h>
#include <sys/wait.h>
#include <unistd.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace cm::aot { extern void (*font_engine_leaver_probe)(State&, std::uint32_t); }
namespace cm::aot::font_engine_checks {
namespace {
constexpr std::uint32_t game_toc = 0x108bba90;
// The engine's stamps: the scaler (T2K.C: first word and the word at +0x5f4) and the font record FONT.CPP keeps (0x24 bytes).
constexpr std::uint32_t scaler_stamp = 0x5a1234a5, scaler_end_stamp = 0xa5fedc5a;
constexpr std::uint32_t log_base = 0x62000000, log_size = 0x10000000, work = scratch_base + 0x40000;

struct Font {
    std::uint32_t record = 0, data = 0, size = 0;
    checks::fonts::Settings used;
};

std::uint32_t word(State& s, std::uint32_t at) { return std::uint32_t(s.memory.read<4>(at)); }

// The scalers in the heap, the font records that name them, and the (flags, size) their caches hold.
std::vector<Font> find_fonts(State& s) {
    std::set<std::uint32_t> scalers;
    for (const auto& [low, size] : s.memory.mapped_ranges()) {
        if (low < 0x20000000 || low >= 0x60000000) continue;
        for (std::uint64_t at = low; at + 0x5f8 <= std::uint64_t(low) + size; at += 4)
            if (word(s, std::uint32_t(at)) == scaler_stamp && word(s, std::uint32_t(at) + 0x5f4) == scaler_end_stamp) scalers.insert(std::uint32_t(at));
    }
    std::cerr << "font engine scalers in the heap: " << scalers.size() << '\n';
    std::vector<Font> fonts;
    for (const auto& [low, size] : s.memory.mapped_ranges()) {
        if (low < 0x20000000 || low >= 0x60000000) continue;
        for (std::uint64_t at = low; at + 4 <= std::uint64_t(low) + size; at += 4) {
            const auto value = word(s, std::uint32_t(at));
            if (!scalers.count(value) || at < low + 0x14) continue;
            const auto record = std::uint32_t(at) - 0x14;
            if (s.memory.read<1>(record) != 1 || word(s, record + 8) != word(s, value + 4) || word(s, record + 0x10) != word(s, value + 0x144)) continue;
            fonts.push_back({record, word(s, record + 4), word(s, word(s, record + 0xc) + 8),
                             checks::fonts::settings(s.memory, record)});
        }
    }
    return fonts;
}

// The character codes a font's cmap maps (format 4, (3,1) or (3,0) or Unicode), from the file's bytes in guest memory.
std::vector<std::uint32_t> mapped_codes(State& s, const Font& font) {
    const auto u16 = [&](std::uint32_t at) { return std::uint32_t(s.memory.read<2>(font.data + at)); };
    std::uint32_t cmap = 0;
    for (std::uint32_t n = 0, tables = u16(4); n < tables; ++n)
        if (word(s, font.data + 12 + 16 * n) == 0x636d6170) cmap = word(s, font.data + 20 + 16 * n);
    std::vector<std::uint32_t> codes;
    if (!cmap) return codes;
    for (std::uint32_t n = 0, subtables = u16(cmap + 2); n < subtables; ++n) {
        const auto platform = u16(cmap + 4 + 8 * n), offset = cmap + word(s, font.data + cmap + 8 + 8 * n);
        if (platform != 3 && platform != 0) continue;
        if (u16(offset) != 4) continue;
        const auto segments = u16(offset + 6) / 2, ends = offset + 14, starts = ends + segments * 2 + 2;
        for (std::uint32_t seg = 0; seg < segments; ++seg)
            for (auto code = u16(starts + seg * 2); code <= u16(ends + seg * 2) && code != 0xffff; ++code) codes.push_back(code);
        break;
    }
    std::sort(codes.begin(), codes.end());
    codes.erase(std::unique(codes.begin(), codes.end()), codes.end());
    return codes;
}

struct Plan {
    std::vector<unsigned> flags, sizes;
    bool codes_at_every_size = false;
    // The characters requested through the cache and the cmap codes rendered by the engine's entry (the error sweep uses a few).
    unsigned first_char = 0x20, last_char = 0xff;
    std::size_t code_limit = ~std::size_t(0);
    // The hinted mode: (hint flag of the transformation, render command, quality byte) and the step between the mapped codes rendered.
    bool hinted = false;
    struct Variant { unsigned hint, cmd, quality; };
    std::vector<Variant> variants;
    std::size_t code_stride = 1, code_first = 0;
};

// The error sweep (CM_FONT_ENGINE_E2E_FAULTS): a fault injected into the allocator at the n-th malloc TSIMEM.C's tsi_AllocMem makes
// in a run (its return address 0x107678e4), so that the engine's error exits run for real, through the generated API entries'
// setjmp: "oom" answers the malloc with null (error 0x2718); "header", "trailer" and "slot" spoil every block the table holds
// (the next release raises 0x2719 or 0x271f); "count" and "full" make the table full by count and by slots (0x271c, 0x2721).
struct Fault { std::string kind; unsigned nth = 0, api_error = 0; };
Fault g_fault;
unsigned g_allocations = 0;
bool g_original_child = false;
// Each child owns one slot. Compare the actual edits and all longjmp
// codes after injection, including any secondary error during cleanup.
struct Injection {
    unsigned reached, edits, transfers, returned_error;
    std::array<std::uint32_t, 16> codes;
    bool operator==(const Injection&) const = default;
};
struct Seen { Injection runs[2]; unsigned renders, errors, pinned; std::uint64_t dispatch[64], hooked[64]; };
// A native loop cannot exhaust the generated instruction budget. Bound
// each child separately, including the allocator fault and recovery runs.
unsigned sweep_seconds = 150;
Seen* seen = [] {
    void* shared = ::mmap(nullptr, sizeof(Seen), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
    if (shared == MAP_FAILED) throw std::runtime_error("mmap");
    return static_cast<Seen*>(shared);
}();
constexpr std::uint32_t alloc_malloc_return = 0x107678e4, game_malloc = 0x10775130, longjmp_entry = 0x10773f30;
bool inject_fault(State& s) {
    guest::Cpu c(s);
    auto& run = seen->runs[g_original_child ? 0 : 1];
    if (s.pc == longjmp_entry && run.reached) {
        if (run.transfers < run.codes.size()) run.codes[run.transfers] = c.r(4);
        ++run.transfers;
        if (std::getenv("CM_FONT_ENGINE_E2E_TRACE"))
            std::cerr << "longjmp code " << std::hex << c.r(4) << std::dec << " (" << g_fault.kind << ' ' << g_fault.nth << ")\n";
    }
    if (s.pc != game_malloc || c.lr() != alloc_malloc_return) return false;
    ++g_allocations;
    // tsi_AllocMem's frame is the sp at its malloc call: the return address into its caller sits at sp + 0x58.
    if (std::getenv("CM_FONT_ENGINE_E2E_TRACE") && g_fault.kind == "census") std::cerr << "allocation from " << std::hex << c.u32(c.sp() + 0x58) << std::dec << '\n';
    if (g_fault.kind.empty() || g_allocations != g_fault.nth) return false;
    ++run.reached;
    const auto mem = c.r(30);  // tsi_AllocMem holds its object in r30
    if (g_fault.kind == "oom") {
        c.set(3, 0);
        s.pc = c.lr();
        ++run.edits;
        return true;
    }
    const auto table = c.u32(mem + 0xc), capacity = c.u32(mem + 8);
    if (g_fault.kind == "count") {
        if (c.u32(mem + 4) != capacity) { c.put32(mem + 4, capacity); ++run.edits; }
        return false;
    }
    if (g_fault.api_error && g_fault.kind == "full") {
        // One occupied slot from the first stream. Restrict the table
        // to it, leaving the count low so the slot scan itself fails.
        if (!c.u32(table) || c.u32(mem + 0x170) != 0) throw std::runtime_error("Missing first stream slot");
        c.put32(mem + 4, 0);
        c.put32(mem + 8, 1);
        ++run.edits;
        return false;
    }
    for (std::uint32_t slot = 0; slot < capacity; ++slot) {
        const auto header = c.u32(table + 4 * slot);
        if (g_fault.kind == "full") {
            if (!header) { c.put32(table + 4 * slot, 0x20000000 + 4 * slot); ++run.edits; }
            continue;
        }
        if (!header) continue;
        if (g_fault.kind == "header") c.put32(header, c.u32(header) ^ 1);
        else if (g_fault.kind == "trailer" || g_fault.kind == "trailer2") {
            const auto at = header + (g_fault.kind == "trailer" ? 0x10 : 0x11) + c.u32(header + 4);
            if (!c.u8(at)) continue;
            c.put8(at, 0);
        } else if (g_fault.kind == "slot") {
            if (c.u32(header + 8) == (slot + 1) % capacity) continue;
            c.put32(header + 8, (slot + 1) % capacity);
        } else continue;
        ++run.edits;
    }
    return false;
}
// The hinter's entries: GHINTS.C, HSTRAT97.C and AUTOGRID.C (blocks ghints, hstrat97, autogrid_a, autogrid_b).
constexpr std::uint32_t hinter_entries[] = {  // 54, as the audit lists them (sorted below)
    0x1075ac40, 0x1075acd0, 0x1075ad60, 0x1075ae30, 0x1075af60, 0x1075c980, 0x1075ca60, 0x1075cbc0,
    0x10751350, 0x10751b10, 0x10751bd0, 0x10751eb0, 0x10751fd0, 0x107522b0, 0x107524b0, 0x10752990, 0x10753110,
    0x10753560, 0x107536b0, 0x107537c0, 0x10753980, 0x10753a80, 0x10753ab0, 0x10753bf0, 0x10753c30, 0x10753c70, 0x10753cd0, 0x10753d20, 0x10753d50,
    0x10753d60, 0x10753d70, 0x10753e70, 0x10753f70, 0x10753fa0, 0x10753fd0, 0x10754050, 0x107540d0, 0x10754130, 0x10754190, 0x10754370, 0x10754550,
    0x107545b0, 0x10754610, 0x10754810, 0x107548d0, 0x10754990, 0x10754cd0, 0x10754f70, 0x10754ff0, 0x107551c0, 0x107552b0, 0x107555d0, 0x10755840,
    0x10755930};
// The index of a hinter entry in hinter_entries, or -1.
int hinter_index(std::uint32_t entry) {
    for (unsigned n = 0; n < std::size(hinter_entries); ++n) if (hinter_entries[n] == entry) return int(n);
    return -1;
}
std::map<std::uint32_t, std::uint64_t> dispatched;  // the engine entries the dispatcher saw in this child (written out at the end)
constexpr std::uint32_t hint_data_maker = 0x1075af60;
bool g_pin_stack = false;
bool probe(State& s) {
    if (inject_fault(s)) return true;
    if (s.pc >= module_start && s.pc < module_end) {
        ++dispatched[s.pc];
        if (g_original_child) if (const auto n = hinter_index(s.pc); n >= 0) __atomic_fetch_add(&seen->dispatch[n], 1, __ATOMIC_SEQ_CST);
    }
    // The hinter's own analysis (0x1075af60, for a font without a T2KG table or with a style callback) leaves bytes of the 0x6c buffer the caller passes in r5
    // unwritten, and the caller then copies the whole buffer (stack leftovers) into the font's hint data block: the bytes of the original's frame and of a
    // native frame differ. Both sides fill the buffer with one value before the analysis runs, so what it leaves unwritten is the same.
    if (g_pin_stack && s.pc == hint_data_maker) {
        guest::Cpu c(s);
        static const unsigned pin = std::getenv("CM_FONT_ENGINE_E2E_PIN_VALUE") ? unsigned(std::strtoul(std::getenv("CM_FONT_ENGINE_E2E_PIN_VALUE"), nullptr, 16)) : 0xa5;
        for (std::uint32_t n = 0; n < 0x6c; ++n) c.put8(c.r(5) + n, pin);
        if (g_original_child) __atomic_fetch_add(&seen->pinned, 1, __ATOMIC_SEQ_CST);
    }
    constexpr std::uint32_t exit_entry = 0x1076f7d0, dialog_entry = 0x10769b60;
    if (s.pc == exit_entry) throw ApplicationExit{};
    if (s.pc != dialog_entry) return false;
    s.pc = std::uint32_t(s.r<4>(4128));
    return true;
}

std::vector<Font> g_fonts;
Plan g_plan;
void (*previous_probe)(State&, std::uint32_t) = nullptr;
std::vector<std::vector<std::uint32_t>> g_codes;
// The sweep, in the current process (a forked child): `original` runs every hook declining.
void sweep(State& s, bool original) {
    alarm(sweep_seconds);
    const auto& fonts = g_fonts;
    const auto& plan = g_plan;
    const auto& codes = g_codes;
    font_engine_declining = original;
    routine_checker = nullptr;
    dispatch_probe = probe;
    s.budget = ~std::uint64_t(0) / 2;
    install_leaver_check(s);
    g_original_child = original;
    g_pin_stack = plan.hinted && !std::getenv("CM_FONT_ENGINE_E2E_NO_PIN");
    if (plan.hinted) {  // count the original's entries at every hooked routine too (a same-page call never reaches the dispatcher)
        previous_probe = font_engine_leaver_probe;
        font_engine_leaver_probe = [](State& state, std::uint32_t entry) {
            if (g_original_child) if (const auto n = hinter_index(entry); n >= 0) __atomic_fetch_add(&seen->hooked[n], 1, __ATOMIC_SEQ_CST);
            if (previous_probe) previous_probe(state, entry);
        };
    }
    guest::Cpu c(s);
    c.set(2, game_toc);
    for (unsigned n = 13; n < 32; ++n) c.set(n, 0x5a000000u + n * 0x10101u);
    std::uint32_t log = log_base;
    const auto put = [&](std::uint32_t value) { s.memory.write<4>(log, value); log += 4; };
    const auto call = [&](std::uint32_t target, std::initializer_list<std::uint32_t> arguments) {
        unsigned n = 3;
        for (const auto argument : arguments) c.set(n++, argument);
        c.call(target, return_sentinel);
        return c.r(3);
    };
    const auto error = work, cell = work + 8, record = work + 0x100;
    const auto hash_of = [&](std::uint32_t bitmap, std::uint32_t bytes) {
        std::uint64_t h = 0xcbf29ce484222325ull;
        for (std::uint32_t n = 0; n < bytes; ++n) h = (h ^ s.memory.read<1>(bitmap + n)) * 0x100000001b3ull;
        return h;
    };
    for (std::size_t index = 0; index < fonts.size(); ++index) {
        const auto& font = fonts[index];
        // FONT.CPP's own loading sequence over a fresh copy of the file's bytes.
        const auto data = call(0x107735f0, {font.size});
        for (std::uint32_t n = 0; n < font.size; ++n) s.memory.write<1>(data + n, s.memory.read<1>(font.data + n));
        for (std::uint32_t n = 0; n < 0x24; n += 4) s.memory.write<4>(record + n, 0);
        s.memory.write<4>(cell, record);
        s.memory.write<4>(record + 4, data);
        s.memory.write<4>(error, 0);
        const auto mem = call(0x10767460, {error});
        const auto stream = call(0x107631c0, {mem, data, font.size, error});
        if (g_fault.api_error) {
            // Observe the API return before FONT.CPP reports an error
            // and requests application exit. Use real setjmp and cleanup.
            if (!stream || word(s, error)) throw std::runtime_error("Cannot construct first stream");
            const auto second = call(0x107631c0, {mem, data, font.size, error});
            const bool release = g_fault.api_error == 0x2719 || g_fault.api_error == 0x271f;
            if (release) {
                if (!second || word(s, error)) throw std::runtime_error("Cannot construct second stream");
                call(0x107632a0, {stream, error});
            } else if (second) throw std::runtime_error("Unexpected stream after allocation failure");
            seen->runs[original ? 0 : 1].returned_error = word(s, error);
            return;
        }
        if (std::getenv("CM_FONT_ENGINE_TRACE")) std::cerr << (original ? "original" : "rewrite") << ": font " << index << " data " << hex_address(data) << " mem " << hex_address(mem) << " stream " << hex_address(stream) << " error " << word(s, error) << '\n';
        s.memory.write<4>(record + 8, mem);
        s.memory.write<4>(record + 0xc, stream);
        s.memory.write<1>(record, 1);  // the record's first byte: loaded
        put(0xf0f00000u + std::uint32_t(index));
        put(word(s, error));
        if (plan.hinted) {
            const auto matrix = work + 0x40;
            for (const auto flags : plan.flags)
                for (const auto size : plan.sizes) {
                    call(0x10750320, {cell, flags, size});  // the font code's selector: the sfnt with the style's callbacks, the scaler, hint = 0
                    const auto scaler = word(s, record + 0x14);
                    const auto sfnt = word(s, scaler + 0x144), memory_object = word(s, scaler + 4);
                    const auto dump_data = [&](unsigned hint_flag) {
                        // CM_FONT_ENGINE_E2E_DATA_DUMP=file: the 0x6c bytes of the font's hint data after the transformation (the original's run), to compare two runs.
                        if (const char* dump = std::getenv("CM_FONT_ENGINE_E2E_DATA_DUMP"); dump && original && word(s, sfnt + 0x38)) {
                            std::ofstream out(dump, std::ios::app);
                            out << index << ' ' << flags << ' ' << size << ' ' << hint_flag << ':';
                            for (std::uint32_t n = 0; n < 0x6c; ++n) { char text[4]; std::snprintf(text, sizeof text, "%02x", unsigned(s.memory.read<1>(word(s, sfnt + 0x38) + n))); out << text; }
                            out << '\n';
                        }
                    };
                    for (const auto& variant : plan.variants) {
                        // A fresh hinter and fresh global hint data for each variant.
                        if (word(s, scaler + 0x148)) {
                            s.memory.write<4>(error, 0);
                            call(0x1075f980, {scaler, 2, error});
                            put(0xbeef0001u); put(word(s, error));
                        }
                        if (const auto data = word(s, sfnt + 0x38)) {
                            call(0x10767bb0, {memory_object, data});
                            s.memory.write<4>(sfnt + 0x38, 0);
                        }
                        // The matrix FONT.CPP builds: the size in 16.16 on the diagonal, a skew for the italic bits.
                        const std::uint32_t diagonal = (size & 0xff) << 16;
                        s.memory.write<4>(matrix, diagonal);
                        s.memory.write<4>(matrix + 4, flags & 4 ? diagonal / 4 : flags & 8 ? 0u - diagonal / 4 : 0u);
                        s.memory.write<4>(matrix + 8, 0);
                        s.memory.write<4>(matrix + 12, diagonal);
                        s.memory.write<4>(error, 0);
                        try { call(0x1075eef0, {scaler, variant.hint, 0x60, 0x60, matrix, 1, error}); }
                        catch (const std::exception& e) {
                            if (std::getenv("CM_FONT_ENGINE_E2E_TRACE") && original)
                                std::cerr << "stopped: " << e.what() << " in the transformation at pc " << hex_address(s.pc) << " flags " << flags << " size " << size << " hint " << variant.hint << '\n';
                            dump_data(variant.hint);
                            throw;
                        }
                        put(0xbeef0002u | variant.hint << 8); put(word(s, error));
                        for (const auto field : {0x12cu, 0x130u, 0x134u, 0x138u, 0x148u}) put(word(s, scaler + field));
                        if (word(s, error) != 0 && original) __atomic_fetch_add(&seen->errors, 1, __ATOMIC_SEQ_CST);
                        for (std::size_t n = plan.code_first, rendered = 0; n < codes[index].size() && rendered < plan.code_limit; n += plan.code_stride, ++rendered) {
                            const auto code = codes[index][n];
                            s.memory.write<4>(error, 0);
                            try { call(0x10760e30, {scaler, code, 0, 0, variant.quality, variant.cmd, error}); }
                            catch (const std::exception& e) {
                                if (std::getenv("CM_FONT_ENGINE_E2E_TRACE") && original)
                                    std::cerr << "stopped: " << e.what() << " at pc " << hex_address(s.pc) << " font " << index << " flags " << flags << " size " << size << " hint " << variant.hint
                                              << " cmd " << std::hex << variant.cmd << std::dec << " quality " << variant.quality << " code " << code << " lr " << hex_address(std::uint32_t(s.r<4>(4128))) << '\n';
                                dump_data(variant.hint);
                                throw;
                            }
                            // Some commands omit a bitmap. A successful engine
                            // return is the witness, even for a blank character.
                            const auto glyph_error = word(s, error);
                            if (original) __atomic_fetch_add(glyph_error ? &seen->errors : &seen->renders, 1, __ATOMIC_SEQ_CST);
                            put(0xc0de0000u | code);
                            put(glyph_error);
                            for (const auto field : {0xa8u, 0xa4u, 0xd0u, 0xd8u, 0xd4u, 0x94u, 0x98u, 0x9cu, 0xa0u, 0xb0u, 0xb4u, 0xb8u, 0xbcu}) put(word(s, scaler + field));
                            const auto hash = hash_of(word(s, scaler + 0xdc), word(s, scaler + 0xd8) * word(s, scaler + 0xd4));
                            put(std::uint32_t(hash >> 32)); put(std::uint32_t(hash));
                            put(0);
                        }
                        dump_data(variant.hint);
                    }
                }
        } else
        for (const auto flags : plan.flags)
            for (const auto size : plan.sizes) {
                // The game's glyph path: the selector, then each character through the cache.
                call(0x10750320, {cell, flags, size});
                for (unsigned ch = plan.first_char; ch <= plan.last_char; ++ch) {
                    const auto glyph = call(0x10750580, {cell, flags, size, ch});
                    const auto width = word(s, glyph + 0x0c), rows = word(s, glyph + 0x10);
                    put(flags << 16 | size << 8 | ch);
                    for (const auto field : {0u, 4u, 8u, 0xcu, 0x10u, 0x14u, 0x18u}) put(word(s, glyph + field));
                    const auto hash = hash_of(word(s, glyph + 0x14), width * rows);
                    put(std::uint32_t(hash >> 32)); put(std::uint32_t(hash));
                    put(0);
                }
                // The engine's character entry on every code the cmap maps, at the sizes selected, through the scaler.
                if (plan.codes_at_every_size || size == plan.sizes.front()) {
                    const auto scaler = word(s, record + 0x14);
                    for (const auto code : std::vector<std::uint32_t>(codes[index].begin(), codes[index].begin() + std::ptrdiff_t(std::min(codes[index].size(), plan.code_limit)))) {
                        s.memory.write<4>(error, 0);
                        call(0x10760e30, {scaler, code, 0, 0, 5, 2, error});
                        put(0xc0de0000u | code);
                        put(word(s, error));
                        for (const auto field : {0xa8u, 0xa4u, 0xd0u, 0xd8u, 0xd4u, 0x94u}) put(word(s, scaler + field));
                        const auto hash = hash_of(word(s, scaler + 0xdc), word(s, scaler + 0xd8) * word(s, scaler + 0xd4));
                        put(std::uint32_t(hash >> 32)); put(std::uint32_t(hash));
                        put(0);
                    }
                }
            }
        // The interpreter mode (blocks fnt_a/b/c): synthetic programs on the font's hint font, if it has one (symbol.ttf's fpgm has run).
        if (!plan.hinted && !std::getenv("CM_FONT_ENGINE_E2E_NO_INTERPRETER"))
            if (const auto sfnt = word(s, record + 0x10))
                if (const auto hint = word(s, sfnt + 4))
                    for (const auto value : run_interpreter_programs(s, hint)) put(value);
        c.set(2, game_toc);
        call(0x10750200, {cell});
        put(0xf0f0ffffu);
    }
    put(0xdeadf00du);
    s.memory.write<4>(log_base + log_size - 8, log - log_base);
    // The census of what the dispatcher saw goes to a file (CM_FONT_ENGINE_CENSUS.original / .rewrite): it differs between the
    // runs by design (an owner called in place never reaches the dispatcher), so it is not part of the compared state.
    if (const char* file = std::getenv("CM_FONT_ENGINE_CENSUS")) {
        std::ofstream out(std::string(file) + (original ? ".original" : ".rewrite"));
        for (const auto& [entry, count] : dispatched) out << hex_address(entry) << ' ' << count << '\n';
    }
    if (std::getenv("CM_FONT_ENGINE_E2E_TRACE"))
        std::cerr << (original ? "original" : "rewrite") << ": allocations " << g_allocations << " edits " << seen->runs[original ? 0 : 1].edits << '\n';
    c.set(3, 0);
}
void sweep_original(State& s, std::uint32_t) { sweep(s, true); }
void sweep_rewrite(State& s, std::uint32_t) { sweep(s, false); }

unsigned number(std::string_view text, int base = 10) {
    unsigned value = 0;
    const auto end = text.data() + text.size();
    const auto [pos, error] = std::from_chars(text.data(), end, value, base);
    if (error != std::errc{} || pos != end) throw std::runtime_error("Invalid sweep number: " + std::string(text));
    return value;
}

// The driver can exit or fault after an engine error. Keep these outcomes
// separate. Also require a returned error from the engine for each kind.
int run_fault_sweep(State& s, const std::string& spec) {
    const auto malloc_switch = std::ranges::find(allocator_entries, game_malloc) - allocator_entries.begin();
    s.allocator_entry_original[std::size_t(malloc_switch)] = true;
    if (spec.starts_with("census:")) {
        g_fault = {"census", number(spec.substr(7))};
        const auto pair = compare_routine_pair(s, 0x10750580, sweep_original, sweep_rewrite, 0);
        for (const auto& line : pair.differences) std::cerr << line << '\n';
        return pair.returned() && pair.differences.empty() ? 0 : 1;
    }
    const std::map<std::string, unsigned> codes{{"oom", 0x2718}, {"header", 0x2719}, {"trailer", 0x2719},
        {"trailer2", 0x2719}, {"slot", 0x271f}, {"count", 0x271c}, {"full", 0x2721}};
    unsigned runs = 0, returned = 0, exits = 0, alike = 0, different = 0, unused = 0, no_transfer = 0;
    std::map<std::string, unsigned> by_kind;
    if (spec.empty() || spec.back() == ',') throw std::runtime_error("Missing injection");
    std::size_t from = 0;
    while (from < spec.size()) {
        const auto to = spec.find(',', from);
        const auto item = spec.substr(from, to - from);
        from = to == std::string::npos ? spec.size() : to + 1;
        const auto colon = item.find(':'), dash = item.find('-');
        const auto kind = item.substr(0, colon);
        if (colon == std::string::npos || !codes.contains(kind)) throw std::runtime_error("Invalid injection: " + item);
        const auto first = number(item.substr(colon + 1, dash - colon - 1));
        const auto last = dash == std::string::npos ? first : number(item.substr(dash + 1));
        if (!first || first > last) throw std::runtime_error("Invalid allocation range: " + item);
        auto& count = by_kind[kind];
        for (std::uint64_t nth = first; nth <= last; ++nth) {
            g_fault = {kind, unsigned(nth)};
            *seen = {};
            const auto pair = compare_routine_pair(s, 0x10750580, sweep_original, sweep_rewrite, 0);
            ++runs;
            const auto& hit = seen->runs[0];
            const bool matched = hit == seen->runs[1] && hit.transfers <= hit.codes.size();
            const bool fault = !checks::matching_fault(pair.differences).empty();
            const bool exited = pair.original == RoutinePair::End::exit && pair.rewrite == RoutinePair::End::exit;
            if (matched && (((pair.returned() || exited) && pair.differences.empty()) || fault)) {
                if (!hit.edits) { ++unused; continue; }
                if (!hit.transfers) { ++no_transfer; continue; }
                // A file may already provoke another setjmp before a
                // damaged block is freed. The entire sequence must match.
                if (hit.reached == 1 && std::ranges::find(hit.codes, codes.at(kind)) != hit.codes.end()) {
                    ++count;
                    if (fault) ++alike;
                    else if (exited) ++exits;
                    else ++returned;
                    continue;
                }
            }
            ++different;
            std::cout << "difference at " << kind << ' ' << nth;
            for (const auto& child : seen->runs)
                std::cout << " | edits " << child.edits << " transfers " << child.transfers << " first " << hex_address(child.codes[0]);
            for (const auto& line : pair.differences) std::cout << " | " << line;
            std::cout << '\n';
        }
    }
    std::cout << "error sweep: " << runs << " attempts, " << returned << " driver returns, " << exits << " matching exits, " << alike << " matching faults, " << different
              << " different, " << unused << " without a target, " << no_transfer << " without a longjmp\n";
    for (const auto& [kind, count] : by_kind) {
        if (!count) { std::cerr << "No paired injection for " << kind << '\n'; ++different; continue; }
        g_fault = {kind, 2, codes.at(kind)};
        *seen = {};
        const auto pair = compare_routine_pair(s, 0x107631c0, sweep_original, sweep_rewrite, 0);
        const auto& hit = seen->runs[0];
        if (!pair.returned() || !pair.differences.empty() || hit != seen->runs[1] || hit.reached != 1 || !hit.edits ||
            hit.transfers != 1 || hit.codes.front() != g_fault.api_error || hit.returned_error != g_fault.api_error) {
            ++different;
            std::cerr << "Missing API recovery for " << kind << '\n';
            for (const auto& line : pair.differences) std::cerr << "  " << line << '\n';
        } else std::cout << "  " << kind << ": " << count << " paired injections, API returned " << hex_address(hit.returned_error) << '\n';
    }
    return different ? 1 : 0;
}
}

int run_end_to_end(State& s, bool list_only, bool exhaustive, bool corrupt, const std::vector<std::filesystem::path>& files, bool hinted) {
    const char* faults = std::getenv("CM_FONT_ENGINE_E2E_FAULTS");
    if ((list_only && corrupt) || (faults && (list_only || hinted || corrupt)))
        throw std::runtime_error("Choose one of list, injection sweep or render comparison");
    auto fonts = find_fonts(s);
    // Font files given on the command line (the game's other shipped files): copied into a mapped area beside the snapshot's.
    constexpr std::uint32_t file_area = 0x64000000;
    std::uint32_t next_file = file_area;
    if (!files.empty()) s.memory.map(file_area, 0x100000);
    for (const auto& path : files) {
        std::ifstream in(path, std::ios::binary);
        if (!in) throw std::runtime_error("Missing font file " + path.string());
        const std::vector<char> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        for (std::size_t n = 0; n < bytes.size(); ++n) s.memory.write<1>(next_file + std::uint32_t(n), std::uint8_t(bytes[n]));
        fonts.push_back(Font{0, next_file, std::uint32_t(bytes.size()), {}});
        next_file += std::uint32_t((bytes.size() + 15) & ~15u);
    }
    std::vector<Font> distinct;
    std::set<std::pair<unsigned, unsigned>> used;
    for (const auto& font : fonts) {
        used.insert(font.used.begin(), font.used.end());
        // The same file in two records is rendered once: equal size and equal bytes.
        const auto same = std::ranges::any_of(distinct, [&](const Font& other) {
            if (other.size != font.size) return false;
            for (std::uint32_t n = 0; n < font.size; ++n) if (s.memory.read<1>(other.data + n) != s.memory.read<1>(font.data + n)) return false;
            return true;
        });
        if (!same) distinct.push_back(font);
    }
    if (const char* only = std::getenv("CM_FONT_ENGINE_E2E_FONT")) {  // one distinct file of the list (an exhaustive run takes minutes a file)
        const auto index = std::size_t(std::stoul(only));
        if (index >= distinct.size()) throw std::runtime_error("CM_FONT_ENGINE_E2E_FONT is past the distinct files");
        distinct = {distinct[index]};
    }
    std::cout << "fonts: " << fonts.size() << " records, " << distinct.size() << " distinct files\n";
    for (const auto& font : fonts) {
        std::cout << "  record " << hex_address(font.record) << " data " << hex_address(font.data) << " size " << font.size << " used (flags:size):";
        for (const auto& [flags, size] : font.used) std::cout << ' ' << std::hex << flags << std::dec << ':' << size;
        std::cout << '\n';
    }
    if (list_only || distinct.empty()) return distinct.empty() ? 1 : 0;
    Plan plan;
    std::set<unsigned> flag_set, size_set;
    unsigned slice = 0, slices = 1;
    if (exhaustive) if (const char* text = std::getenv("CM_FONT_ENGINE_E2E_SLICE")) {
        const std::string_view value(text);
        const auto slash = value.find('/');
        if (slash == value.npos) throw std::runtime_error("Expected k/n slice");
        slice = number(value.substr(0, slash));
        slices = number(value.substr(slash + 1));
        if (slice >= slices) throw std::runtime_error("Invalid style slice");
    }
    if (!exhaustive) {
        flag_set = {0, 1, 2, 3, 0x10, 0x11};
        for (const auto& [flags, size] : used) { flag_set.insert(flags & 0x1f); if (size) size_set.insert(size); }
        for (const unsigned size : {6u, 8u, 10u, 12u, 14u, 16u, 20u, 24u, 32u, 48u, 72u}) size_set.insert(size);
    }
    if (exhaustive) {
        // CM_FONT_ENGINE_E2E_SLICE=k/n keeps the style sets whose number is k modulo n (a large font's exhaustive run takes longer than ten minutes whole).
        for (unsigned f = 0; f < 0x20; ++f) if (f % slices == slice) flag_set.insert(f);
        for (unsigned size = 6; size <= 72; ++size) size_set.insert(size);
        plan.codes_at_every_size = true;
    }
    if (hinted) {
        // The hinted plan: its own style sets and sizes (the selector's bits 0/1 give the bold and italic callbacks, which send the hinter's data through the
        // analysis 0x1075af60 even for a font with a T2KG table; bits 2/3 skew the matrix) and the (hint, command, quality) variants.
        flag_set.clear();
        size_set.clear();
        plan.hinted = true;
        plan.variants = {{0, 0x03, 5}, {1, 0x03, 5}, {1, 0x02, 5}, {0, 0x203, 5}, {1, 0x83, 5}, {0, 0x01, 5}, {0, 0x03, 0}, {0, 0x82, 5}, {0, 0x83, 5}};
        if (exhaustive) {
            for (unsigned f = 0; f < 0x10; ++f) if (f % slices == slice) flag_set.insert(f);
            for (unsigned size = 6; size <= 72; ++size) size_set.insert(size);
            plan.variants = {};
            for (const unsigned hint : {0u, 1u})
                for (const unsigned cmd : {0x01u, 0x02u, 0x03u, 0x81u, 0x82u, 0x83u, 0x201u, 0x203u, 0x283u, 0x13u})
                    for (const unsigned quality : {0u, 5u}) plan.variants.push_back({hint, cmd, quality});
        } else {
            flag_set = {0, 1, 2, 3, 4, 5, 8};
            for (const unsigned size : {6u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 16u, 18u, 20u, 22u, 24u, 28u, 32u, 40u, 48u, 60u, 72u}) size_set.insert(size);
            plan.code_stride = 2;
        }
    }
    if (hinted) {
        // Overrides for a debugging or sliced run: CM_FONT_ENGINE_E2E_FLAGS=0,1 CM_FONT_ENGINE_E2E_SIZES=9,14 CM_FONT_ENGINE_E2E_VARIANTS=hint:cmd:quality,... (cmd in hex)
        // CM_FONT_ENGINE_E2E_STRIDE=n (every n-th mapped code) CM_FONT_ENGINE_E2E_FIRST=n (start at the n-th mapped code) CM_FONT_ENGINE_E2E_LIMIT=n (at most n codes after the start).
        const auto list = [](const char* name) {
            std::vector<unsigned> values;
            if (const char* text = std::getenv(name)) {
                std::string_view rest(text);
                for (;;) {
                    const auto end = rest.find(',');
                    values.push_back(number(rest.substr(0, end)));
                    if (end == rest.npos) break;
                    rest.remove_prefix(end + 1);
                }
            }
            return values;
        };
        if (const auto values = list("CM_FONT_ENGINE_E2E_FLAGS"); !values.empty()) flag_set = std::set<unsigned>(values.begin(), values.end());
        if (const auto values = list("CM_FONT_ENGINE_E2E_SIZES"); !values.empty()) size_set = std::set<unsigned>(values.begin(), values.end());
        if (const char* text = std::getenv("CM_FONT_ENGINE_E2E_VARIANTS")) {
            plan.variants.clear();
            std::string_view rest(text);
            for (;;) {
                const auto end = rest.find(',');
                const auto item = rest.substr(0, end);
                const auto first = item.find(':'), last = item.rfind(':');
                if (first == last) throw std::runtime_error("Expected hint:cmd:quality");
                auto cmd = item.substr(first + 1, last - first - 1);
                if (cmd.starts_with("0x") || cmd.starts_with("0X")) cmd.remove_prefix(2);
                plan.variants.push_back({number(item.substr(0, first)), number(cmd, 16), number(item.substr(last + 1))});
                if (end == rest.npos) break;
                rest.remove_prefix(end + 1);
            }
        }
        if (const auto values = list("CM_FONT_ENGINE_E2E_STRIDE"); !values.empty()) plan.code_stride = values[0];
        if (const auto values = list("CM_FONT_ENGINE_E2E_FIRST"); !values.empty()) plan.code_first = values[0];
        if (const auto values = list("CM_FONT_ENGINE_E2E_LIMIT"); !values.empty()) plan.code_limit = values[0];
    }
    plan.flags.assign(flag_set.begin(), flag_set.end());
    plan.sizes.assign(size_set.begin(), size_set.end());
    if (!plan.code_stride || !plan.code_limit || plan.flags.empty() || plan.sizes.empty())
        throw std::runtime_error("Empty glyph plan or zero stride");
    if (faults) {  // the error sweep: a short plan (the first allocations are where each error lands)
        plan = Plan{.flags = {0, 1, 2}, .sizes = {14}, .first_char = 0x41, .last_char = 0x43, .code_limit = 3};
    }
    g_fonts = distinct;
    g_plan = plan;
    for (const auto& font : distinct) g_codes.push_back(mapped_codes(s, font));
    std::size_t mapped = 0;
    for (const auto& list : g_codes) mapped += list.size();
    if (hinted)
        std::cout << "plan (hinted): " << plan.flags.size() << " style sets, " << plan.sizes.size() << " sizes, " << distinct.size() << " fonts, " << plan.variants.size()
                  << " (hint, command, quality) variants, every " << plan.code_stride << (plan.code_stride == 1 ? "st" : "nd") << " of " << mapped << " mapped codes\n";
    else
        std::cout << "plan: " << plan.flags.size() << " style sets, " << plan.sizes.size() << " sizes, " << distinct.size() << " fonts, "
                  << (plan.last_char - plan.first_char + 1) * plan.flags.size() * plan.sizes.size() * distinct.size() << " cached glyph requests, " << mapped << " mapped codes\n";
    s.memory.map(log_base, log_size);
    // Exhaustive mode can spend over ten minutes per file. The fault
    // driver always uses the short plan, even in an exhaustive shell.
    sweep_seconds = exhaustive && !faults ? 3600 : 150;
    routine_check_native_contract = true;  // the entries are compared one by one in the cases; here what the runs leave in memory
    if (faults) return run_fault_sweep(s, faults);
    const auto other = std::getenv("CM_FONT_ENGINE_E2E_SELF") ? sweep_original : sweep_rewrite;
    checks::RoutineComparisons comparisons;
    const auto compare = [&](std::string_view label) {
        return comparisons.compare([&] {
            return compare_routine_pair(s, 0x10750580, sweep_original, other, 0, corrupt && !comparisons.corruption_detected);
        }, sweep_seconds, label, false);
    };
    if (hinted) {
        // One comparison per (font, variant): the hinter faults on a font that has nothing to measure (symbol.ttf has no letter glyphs: its analysis stores zero
        // heights and the first size setup divides by them, in the original and in the production run alike), and a fault ends a run, so a variant that faults
        // is compared up to the fault ("ended in the same fault", the memory both leave still compared) and does not stop the others.
        const auto variants = plan.variants;
        const auto fonts_now = distinct;
        const auto codes_now = g_codes;
        unsigned runs = 0, returned = 0, alike = 0, different = 0;
        std::uint64_t renders = 0, errors = 0, pinned = 0;
        std::map<std::string, std::string> by_font;  // "font n": a summary of the variants that faulted
        for (std::size_t index = 0; index < fonts_now.size(); ++index)
            for (const auto& variant : variants) {
                g_fonts = {fonts_now[index]};
                g_codes = {codes_now[index]};
                g_plan.variants = {variant};
                const auto reach_dispatch = std::vector<std::uint64_t>(seen->dispatch, seen->dispatch + 64), reach_hooked = std::vector<std::uint64_t>(seen->hooked, seen->hooked + 64);
                *seen = {};
                std::copy(reach_dispatch.begin(), reach_dispatch.end(), seen->dispatch);
                std::copy(reach_hooked.begin(), reach_hooked.end(), seen->hooked);
                char label[64];
                std::snprintf(label, sizeof label, "font %zu hint %u cmd %x quality %u", index, variant.hint, variant.cmd, variant.quality);
                const auto outcome = compare(label);
                ++runs;
                renders += seen->renders; errors += seen->errors; pinned += seen->pinned;
                if (outcome.returned && seen->renders) { ++returned; continue; }
                if (outcome.faulted) {
                    ++alike;
                    by_font[std::to_string(index)] += std::string(" [") + label + ": " + routine_check_stop_message[0] + "]";
                    continue;
                }
                ++different;
                std::cout << "incomplete or different at " << label << ':';
                if (outcome.returned) std::cout << " no successful glyph return";
                for (const auto& line : outcome.differences) std::cout << " | " << line;
                std::cout << '\n';
            }
        std::cout << "hinted runs: " << runs << " (font x variant), " << returned << " identical returns, " << alike << " matching faults, " << different << " different, "
                  << renders << " glyph renders, " << errors << " non-zero error codes, " << pinned << " hint-data analyses with the stack buffer pinned\n";
        for (const auto& [font, list] : by_font) std::cout << "  ended in the same fault, font " << font << ":" << list << '\n';
        std::string reached, missed;
        for (unsigned n = 0; n < std::size(hinter_entries); ++n) {
            const auto count = std::max(seen->dispatch[n], seen->hooked[n]);
            if (count) reached += " " + hex_address(hinter_entries[n]) + ":" + std::to_string(count);
            else missed += " " + hex_address(hinter_entries[n]);
        }
        std::cout << "hinter entries reached by the original (dispatches or hook entries, all runs):" << reached << "\nhinter entries not seen:" << missed << '\n';
        if (!returned) { std::cerr << "No hinted comparison returned\n"; return 1; }
        if (different) return 1;
        return corrupt ? comparisons.control_status() : 0;
    }
    // The two runs from the same state, compared: dirty pages (the engine's heap, the glyph caches, the log), the allocator
    // tables and the registers the runs leave.
    // CM_FONT_ENGINE_E2E_SELF=1: the original against the original (does a run repeat itself?).
    const auto outcome = compare("font render");
    for (const auto& line : outcome.differences) std::cout << "difference: " << line << '\n';
    std::cout << "end-to-end: " << (outcome.returned ? "identical returns" : "incomplete or different") << '\n';
    if (!outcome.returned) return 1;
    return corrupt ? comparisons.control_status() : 0;
}
}
