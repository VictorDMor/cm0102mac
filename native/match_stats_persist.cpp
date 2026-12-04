// MATCH_STATS.CPP, the index in the save: 0x102a07b0 (load) and 0x102a0bd0 (save), native-first. The two routines are 93% the same listing:
// they open the save's member for the index (pool +0x85, read or write), and move the count, the entries, the four cursors, the capacity
// and the saved word through the zip layer, a short transfer being a reported assertion that closes the member and returns 0. The load
// allocates the entries between the count and the entries; the save, when the member cannot be opened, reports and exits the game.
//
// Stack contract (CLAUDE.md; `tools/stack_contract.py module MATCH_STATS.CPP`): no capture reaches either routine (the load only from the
// constructor, the save once from SETUP's save path, which no capture takes), so the contract here comes from no capture. Each frame
// keeps the original's size (0x190, 0x170) and register save image; the member's stream pointer stays at sp + 0x38, where the zip
// layer's close takes its address (it clears the pointer), and every other local is native. r28-r31 hold the original's values at each
// call (the imports observe them).
#include "match_stats.hpp"
#include "match_stats_detail.hpp"
#include "guest_values.hpp"
#include <array>

namespace cm::aot::match_stats {
using guest::Frame;
using namespace detail;
namespace {
// One assertion site: the first call of the report and the frame offsets of its two buffers and the line it names.
struct Site { std::uint32_t at; std::int32_t name, extension; std::uint32_t line; };
// A transfer step of the index and the original's places for it: the zip call's return address, the failure's report and the return
// address of the close that follows it.
struct Step { std::uint32_t back; Site fail; std::uint32_t closing_back; };
struct Plan {
    std::uint32_t entry, frame_size;
    Site no_file, no_member;
    std::uint32_t open_back;
    std::uint32_t exit_back;  // the exit after a failed open (0: none)
    std::uint32_t zip_transfer;
    Step count, entries, cursors, capacity, saved_word;
    Step allocation;          // the load's (back: the allocator's return address)
    std::uint32_t final_close_back;
};
constexpr Plan loading{
    0x102a07b0, 0x190, {0x102a07f8, 0x15c, 0x74, 0x496}, {0x102a0874, 0x13c, 0x6c, 0x49e}, 0x102a0854, 0, routine::zip_read,
    {0x102a08cc, {0x102a08e8, 0x11c, 0x64, 0x4a5}, 0x102a092c}, {0x102a09c0, {0x102a09e0, 0xdc, 0x54, 0x4b6}, 0x102a0a24},
    {0x102a0a40, {0x102a0a5c, 0xbc, 0x4c, 0x4be}, 0x102a0aa0}, {0x102a0abc, {0x102a0ad8, 0x9c, 0x44, 0x4c6}, 0x102a0b1c},
    {0x102a0b38, {0x102a0b54, 0x7c, 0x3c, 0x4ce}, 0x102a0b98}, {0x102a0940, {0x102a0964, 0xfc, 0x5c, 0x4ae}, 0x102a09a8}, 0x102a0ba8};
constexpr Plan saving{
    0x102a0bd0, 0x170, {0x102a0c18, 0x134, 0x6c, 0x4e9}, {0x102a0c94, 0x114, 0x64, 0x4f1}, 0x102a0c74, 0x102a0cd8, routine::zip_write,
    {0x102a0cf4, {0x102a0d10, 0xf4, 0x5c, 0x4f8}, 0x102a0d54}, {0x102a0d70, {0x102a0d90, 0xd4, 0x54, 0x500}, 0x102a0dd4},
    {0x102a0df0, {0x102a0e0c, 0xb4, 0x4c, 0x508}, 0x102a0e50}, {0x102a0e6c, {0x102a0e88, 0x94, 0x44, 0x510}, 0x102a0ecc},
    {0x102a0ee8, {0x102a0f04, 0x74, 0x3c, 0x518}, 0x102a0f48}, {}, 0x102a0f58};

std::uint32_t transfer_index(Cpu& c, const Plan& plan, bool load, std::uint32_t index_at, std::uint32_t zip_file) {
    Frame frame(c, plan.entry, plan.frame_size, {.first_gpr = 28});
    const auto pool = c.toc(toc::strings);
    c.set({{28, index_at}, {29, c.toc(toc::message_buffer)}, {30, pool}, {31, c.toc(toc::success_flag)}});
    const auto stream_slot = frame.at(0x38);
    const auto fail = [&](const Site& site) {
        report(c, frame, site.at, site.name, site.extension, site.line);
        return guest::result(c, 0);
    };
    // A failure after the member is open: report, then close it (the zip layer takes the stream pointer's address).
    const auto fail_closing = [&](const Step& step) {
        report(c, frame, step.fail.at, step.fail.name, step.fail.extension, step.fail.line);
        c.set(3, stream_slot);
        c.call(routine::zip_close, step.closing_back);
        return guest::result(c, 0);
    };
    if (zip_file == 0) return fail(plan.no_file);
    c.set({{3, zip_file}, {4, pool + text::member}, {5, load ? 0u : 1u}, {6, 0x16}, {7, 4}});
    c.call(routine::zip_open, plan.open_back);
    const auto stream = c.r(3);
    c.put32(stream_slot, stream);
    if (stream == 0) {
        report(c, frame, plan.no_member.at, plan.no_member.name, plan.no_member.extension, plan.no_member.line);
        if (!load) {
            c.set(3, 0xffffffffu);
            c.call(routine::exit, plan.exit_back);
        }
        return guest::result(c, 0);
    }
    // One transfer of `count` items of `size` bytes to or from `address`; true when all went through.
    const auto move = [&](std::uint32_t address, std::uint32_t size, std::uint32_t count, std::uint32_t back) {
        c.set({{3, address}, {4, size}, {5, count}, {6, c.u32(stream_slot)}});
        c.call(plan.zip_transfer, back);
        return c.r(3);
    };
    if (move(index_at + index::count, 4, 1, plan.count.back) != 1) return fail_closing(plan.count);
    if (load) {
        c.set(3, c.u32(index_at + index::count) * IndexEntry::size);
        c.call(routine::allocate, plan.allocation.back);
        c.put32(index_at + index::entries, c.r(3));
        c.set(3, c.u32(index_at + index::entries));
        if (c.r(3) == 0) return fail_closing(plan.allocation);
    } else {
        c.set(3, c.u32(index_at + index::entries));
    }
    // The entries' transfer reads the object's count again, and compares it with what moved.
    c.set({{3, c.r(3)}, {4, IndexEntry::size}, {5, c.u32(index_at + index::count)}, {6, c.u32(stream_slot)}});
    c.call(plan.zip_transfer, plan.entries.back);
    if (c.u32(index_at + index::count) != c.r(3)) return fail_closing(plan.entries);
    if (move(index_at + index::cursors, 4, 4, plan.cursors.back) != 4) return fail_closing(plan.cursors);
    if (move(index_at + index::capacity, 4, 1, plan.capacity.back) != 1) return fail_closing(plan.capacity);
    if (move(index_at + index::saved_word, 4, 1, plan.saved_word.back) != 1) return fail_closing(plan.saved_word);
    c.set(3, stream_slot);
    c.call(routine::zip_close, plan.final_close_back);
    return guest::result(c, 1);
}
}

std::uint32_t load_index(Cpu& c, std::uint32_t index_at, std::uint32_t zip_file) { return transfer_index(c, loading, true, index_at, zip_file); }
std::uint32_t save_index(Cpu& c, std::uint32_t index_at, std::uint32_t zip_file) { return transfer_index(c, saving, false, index_at, zip_file); }
}
