#pragma once
// GAME.CPP block `daily`: 0x1011c330 (21,328 instructions), the daily pass over the people, written in sections by separate agents
// (.local/rewrites/game_unit/c330_notes.md has the section map, the contracts at each boundary and how to check one section).
//
// The draft is a C++ driver (game_unit_daily.cpp: the frame, the loop over the people, the record filter and the loop's end) that
// runs each section of the per-person body either as handwritten C++ (run_<section>) or as the generated body: a stretch of the
// generated body runs until it reaches the entry of another section (a splice point, game_unit_daily_sections.inc), where its page
// hands control back. Which sections run as C++ is chosen at run time (CM_GAME_UNIT_DAILY_SECTIONS, below), so a section is
// checked alone (generated code before and after it, for every person) and then together with the others. The routine stays a
// draft (GAME_UNIT_DRAFT: the game runs the original) until every section is written; then the driver calls the sections directly
// and the splice points go.
//
// Between sections the guest state is the truth: r13-r31, f14-f31, r7-r10 (leftovers later callees read) and the frame's locals
// are where the original holds them. A C++ section starts from the registers (`Daily::k` is reloaded before it) and must leave every
// register the original would leave at its exit (k is synced after it; FPRs are written with c.set_f where the original writes them).
#include "aot_runtime.hpp"
#include "game_unit_detail.hpp"
#include "game_unit_pool.hpp"
#include <bit>
#include <initializer_list>

namespace cm::aot::game_unit::daily {
// The routine's frame: `stwu r1,-0x340(r1)`, r13-r31 by stmw at -0x8c, f24-f31 at -0x40 (the save helper 0x107737f8 and the restore
// 0x10773848), the link register at +8 of the caller's frame.
inline constexpr std::uint32_t frame_size = 0x340;
inline constexpr guest::Saves frame_saves{.first_gpr = 13, .gpr_offset = -0x8c, .first_fpr = 24};

// Locals of the frame (sp offsets) that more than one section reads. They stay in guest memory, never native locals: generated
// and C++ sections share them, and some are read before this routine writes them.
namespace local {
inline constexpr std::uint32_t
    scope = 0xa4,         // a 16-byte object: 0x10738c00(sp+0xa4) at the start, 0x10738c20(sp+0xa4, -1) at the end
    person_query = 0x298, // word: 0x100dc4d0(person, club)'s answer for the current person (the loop writes it; s2 and s7 read it)
    club_moved = 0x29c,   // byte: 1 when the club found is not person +0x24 (the loop writes it; s4..s7 read it)
    carry = 0x294,        // signed halfword the routine never initialises: s2 adds to it, person after person (the stack audit's reader
                          // at 0x1011d1d4 reads what CUP.CPP or DATE.CPP left there): guest memory only
    last_person = 0x2a0,  // word: the address of the people table's last record (the loop stops there: that record is not visited)
    sort_needed = 0x2a4,  // byte: 0 at the start; s7 sets it; at the end a nonzero byte sorts the progress table
    club_byte = 0x3a;     // byte: 0x100ce320(person +0x24, sp+0x3a, 1)'s answer, 0 for a person without +0x24 (s6 reads it)
// The conversion slots sp+0x25c..0x290 (int to double through `stw 0x43300000`/`lfd`) are scratch each section writes before it
// reads them; sp+0x14 is the TOC save the pointer glue's callers reload r2 from.
}

// The registers the original keeps for the whole routine (set by the prologue) and per person (set by the loop's filter).
namespace reg {
inline constexpr unsigned
    people = 13,          // the people cell (TOC -0x7be0); scratch after the loop's start
    clubs = 14,           // the clubs cell (TOC -0x7be8)
    contracts = 17,       // the contract index cell (TOC -0x7b9c): 100-byte rows by person id
    found_contract = 18,  // the cell 0x10082f20's answer is stored in (TOC -0x7b78)
    constants = 19,       // the unit's doubles (TOC -0x54f4): cn(i) = the double at +8i
    salt = 20, pool_start = 21, pool_end = 22, cursor = 23,  // the pooled generator's cells (TOC -0x7b90/-0x7b8c/-0x7b88/-0x7b84)
    contract_manager = 24,  // the contract manager's cell (TOC -0x7b7c)
    game_date = 25,       // the game date (TOC -0x7b80): halfword day +0, unsigned halfword year +2
    club = 27,            // the person's club row (0 for none)
    contract = 28,        // 0x10082f90(manager, person, club): the person's contract with the club (0 for none)
    player = 29,          // person +0x14: the player record (0 for a person without one: the arm at 0x1012f430)
    person = 30,          // the person record (0x70 bytes)
    id = 31;              // person +0: the id (live in the loop, s2 and s3)
}

// The shared state of one call of the routine, handed to each section.
struct Daily {
    Cpu& c;
    Kept k;
    Fpu fp;
    Pool pool{0, 0, 0, 0};

    explicit Daily(Cpu& cpu) : c(cpu), k(cpu), fp(cpu) {}
    // Around a C++ section (the driver does both).
    void reload() { k.reload(); pool = Pool{k[reg::salt], k[reg::pool_start], k[reg::pool_end], k[reg::cursor]}; }
    void sync() { k.sync(); }

    std::uint32_t person() { return k[reg::person]; }
    std::uint32_t player() { return k[reg::player]; }
    std::uint32_t club() { return k[reg::club]; }
    std::uint32_t contract() { return k[reg::contract]; }
    // A frame local's address (the stack pointer is the routine's frame for the whole call).
    std::uint32_t local(std::uint32_t offset) const { return c.sp() + offset; }
    // The unit's doubles and the int-to-double conversions the compiler writes (`xoris 0x8000`, `fsub` of cn(1)).
    double cn(unsigned index) { return c.f64(k[reg::constants] + 8 * index); }
    static double bits(std::uint32_t low) { return std::bit_cast<double>(std::uint64_t(0x43300000) << 32 | low); }
    double from_signed(std::int32_t value) { return fp.fsub(bits(std::uint32_t(value) ^ 0x80000000u), cn(1)); }
    std::int32_t truncated(double value) { return std::int32_t(std::uint32_t(fp.fctiwz(0, value))); }

    // The draws, inlined in the original at each site: the cursor moves two bytes, past the pool's end the refill 0x1077b770 is called
    // (its return address in the original is `back`, always the address after that `bl`), then the sample plus the salt.
    std::int32_t sample(std::uint32_t back) { return next_sample(c, k, pool, back); }
    // A draw below a byte or halfword limit (the large arm cannot run): the original tests the limit against 0 first; read the listing.
    std::int32_t below(std::int32_t limit, std::uint32_t back) { return limit == 0 ? 0 : draw_small(c, k, pool, limit, back); }
    // A draw below a limit that may exceed +-0xffff: the large arm calls the second level 0x10119e90 (`pooled_draw`, typed) at
    // `call_back`, with the first level's quotient in register `result`. A limit of 0 reaches the small arm's divw by 0, which the
    // generated pages treat as quotient-free only where tools/compile_recomp.py proves it (divisions.cpp lists those sites):
    // check the site before using `zero_quotient_free`.
    std::int32_t below_word(std::int32_t limit, unsigned result, std::uint32_t refill_back, std::uint32_t call_back, bool zero_quotient_free = false) {
        if (limit == 0 && zero_quotient_free) return std::int32_t(0u - std::uint32_t(sample(refill_back)));
        return draw_word(c, k, pool, limit, result, k[reg::constants], refill_back, call_back);
    }
    // The same where the original tests the limit against 0 first (nothing is drawn for 0).
    std::int32_t below_nonzero(std::int32_t limit, unsigned result, std::uint32_t refill_back, std::uint32_t call_back) {
        return limit == 0 ? 0 : draw_word(c, k, pool, limit, result, k[reg::constants], refill_back, call_back);
    }
    // `bl` to another unit's routine or a generated one: through the dispatcher at the original's return address, r13-r31 synced. A
    // check runs the callee's generated body on both sides this way (the other units' hooks decline), so leftover registers match.
    std::uint32_t owner(std::uint32_t entry, std::uint32_t back, std::initializer_list<std::uint32_t> arguments = {}) {
        k.sync();
        return invoke(c, entry, back, arguments);
    }
    // `bl` through the pointer glue 0x10781320 or an import that clobbers r2: the caller reloads r2 from sp+0x14 afterwards.
    void reload_toc() { c.set(2, c.u32(c.sp() + 0x14)); }
};

// A section: runs from `entry` (one of its GAME_UNIT_DAILY_ENTRY points) to its exit and returns the exit's address: the entry of
// another section, or 0x10130f5c (the next person). The driver reloads `d` before and syncs it after.
using SectionRun = std::uint32_t (*)(Daily&, std::uint32_t entry);
std::uint32_t run_s2(Daily&, std::uint32_t entry);
std::uint32_t run_s3(Daily&, std::uint32_t entry);
std::uint32_t run_s4(Daily&, std::uint32_t entry);
std::uint32_t run_s5(Daily&, std::uint32_t entry);
std::uint32_t run_s6(Daily&, std::uint32_t entry);
std::uint32_t run_s7(Daily&, std::uint32_t entry);
// Set to true in a section's file once its C++ is complete (the default selection runs every written section).
extern const bool written_s2, written_s3, written_s4, written_s5, written_s6, written_s7;

// Runs the generated body from `pc` (a section entry, or any instruction inside a section) until it reaches a splice point, and returns
// that point; the driver uses it for the sections not selected. A section written in parts may end with `return resume_generated(d, pc)`
// to hand its unwritten rest to the generated body (r13-r31 synced first; the registers reloaded after). Drafts only: it goes with the splices.
std::uint32_t resume_generated(Daily&, std::uint32_t pc);

// The loop section (game_unit_daily_loop.cpp): the prologue's loads and the scope object, then the first visited person; `next` at
// 0x10130f5c moves to the next one; both return the body entry the person continues at (0x1011c598, 0x10122498 or 0x1012f430) or
// `finished`; `close` is the loop's end (the progress table sorted when asked, the scope object destroyed).
inline constexpr std::uint32_t finished = 0, next_person = 0x10130f5c;
std::uint32_t open(Daily&);
std::uint32_t next(Daily&);
void close(Daily&);
}
