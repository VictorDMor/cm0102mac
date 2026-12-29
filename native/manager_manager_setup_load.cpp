// MANAGER_MANAGER.CPP setup block (manager_manager_setup.hpp): the object's reader, 0x10193b10.
//
// The frame (0x120 bytes) holds what the callees fill and read: the stream, the six counts, one buffer per list
// entry size (the list copies it, 0x10738d10), and the 0x20-byte record of the last list, which the older format
// builds field by field (its padding bytes are whatever the frame held, as in the original).
#include "manager_manager_setup.hpp"
#include "manager_manager_setup_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace setup;
namespace {
namespace frame_at {
constexpr std::int32_t stream = 0x44, rows = 0x54, offers = 0x50, queue = 0x4c, deals = 0x48, extras = 0x40, news = 0x38;
constexpr std::int32_t offer_entry = 0xb0, queue_entry = 0x60, deal_entry = 0x68, extra_entry = 0x3c, news_entry = 0x90,
                       old_news_entry = 0x78, old_row_date = 0x58, old_news_date = 0x80, news_date = 0x98;
}
// The versions (0x10775550 of the version word) that changed the format.
constexpr std::int32_t last_old_rows = 0x3e040, lists_four_five = 0x3e033, first_wide_news = 0x3e035;

class Loader {
public:
    Loader(Cpu& c, std::uint32_t object, std::uint32_t file, const guest::Frame& frame)
        : c(c), object(object), file(file), frame(frame) {}

    bool run() {
        // Nonvolatile inputs visible to the OS beneath the archive calls.
        // Once the rows have loaded, r17 becomes the current list index.
        c.set({{17, file}, {26, object}, {31, c.toc(cell::version)}});
        out(c, 0x10715880, 0x10193b34, {frame.at(0xc8)});
        out(c, 0x10715880, 0x10193b3c, {frame.at(0xd0)});
        out(c, 0x10715880, 0x10193b44, {frame.at(0x6c)});
        if (file == 0) return false;
        const auto stream = out(c, 0x107475b0, 0x10193b70, {file, c.toc(cell::pool_string) + 0x5e, 0, 0x16, 4});
        c.put32(frame.at(frame_at::stream), stream);
        if (stream == 0) return false;
        if (!read(frame.at(frame_at::rows), 4, 1, 0x10193b98)) return fail(0x10193ba8);
        const auto count = c.u32(frame.at(frame_at::rows));
        if (count == 0) return fail(0x10193bc4);
        c.put32(object + object::rows, out(c, 0x10775130, 0x10193bd4, {count * object::row_size}));
        if (c.u32(object + object::rows) == 0) return fail(0x10193bec);
        if (version(0x10193bfc) > last_old_rows) {
            const auto got = out(c, 0x10747a80, 0x10193c20, {c.u32(object + object::rows), object::row_size,
                                                             c.u32(frame.at(frame_at::rows)), stream});
            if (std::int32_t(c.u32(frame.at(frame_at::rows))) != std::int32_t(got)) return fail(0x10193c34);
        } else if (!widen_rows()) {
            return false;
        }
        if (!list(frame_at::offers, object::offers, frame_at::offer_entry, 0x28, {0x10193fc8, 0x10193fd8, 0x10194000, 0x10194010, 0x1019402c}))
            return false;
        if (!list(frame_at::queue, object::queue, frame_at::queue_entry, 8, {0x10194050, 0x10194060, 0x10194084, 0x10194094, 0x101940b0}))
            return false;
        if (!list(frame_at::deals, object::deals, frame_at::deal_entry, 0x10, {0x101940d4, 0x101940e4, 0x10194108, 0x10194118, 0x10194134}))
            return false;
        if (version(0x1019414c) > lists_four_five) {
            if (!list(frame_at::extras, object::extras, frame_at::extra_entry, 4, {0x10194170, 0x10194180, 0x101941a8, 0x101941b8, 0x101941d4}))
                return false;
            out(c, 0x10715880, 0x101941ec, {frame.at(frame_at::news_date)});
            if (!read(frame.at(frame_at::news), 4, 1, 0x10194200)) return fail(0x10194210);
            if (version(0x10194220) < first_wide_news) {
                if (!widen_news()) return false;
            } else if (!news_entries()) {
                return false;
            }
        }
        return fail(0x10194368, true);
    }

private:
    Cpu& c;
    std::uint32_t object, file;
    const guest::Frame& frame;

    std::uint32_t stream() const { return c.u32(frame.at(frame_at::stream)); }
    // 0x10747a80 into `into`, true when it returned 1 (one item of `size` bytes) as the callers ask.
    bool read(std::uint32_t into, std::uint32_t size, std::uint32_t items, std::uint32_t back) {
        return std::int32_t(out(c, 0x10747a80, back, {into, size, items, stream()})) == 1;
    }
    // The stream is closed (0x10747900 takes the address of the stream word) and the reader ends: 0 on a failure.
    bool fail(std::uint32_t back, bool ok = false) {
        out(c, 0x10747900, back, {frame.at(frame_at::stream)});
        return ok;
    }
    std::int32_t version(std::uint32_t back) { return std::int32_t(out(c, 0x10775550, back, {c.u32(c.toc(cell::version))})); }

    // The return addresses of one list's calls: the count's read and the close after its failure, the entry's read
    // and the close after its failure, and the add.
    struct Sites {
        std::uint32_t count_read, count_fail, entry_read, entry_fail, add;
    };
    // One list: its count (a word), then that many entries of `size` bytes, each added to the list at object+member.
    bool list(std::int32_t count_at, std::uint32_t member, std::int32_t entry_at, std::uint32_t size, const Sites& at) {
        if (!read(frame.at(count_at), 4, 1, at.count_read)) return fail(at.count_fail);
        c.set(17, 0);
        for (std::int32_t n = 0; n < std::int32_t(c.u32(frame.at(count_at))); ++n) {
            if (!read(frame.at(entry_at), size, 1, at.entry_read)) return fail(at.entry_fail);
            out(c, 0x10738d10, at.add, {c.u32(object + member), frame.at(entry_at), size});
            c.set(17, std::uint32_t(n + 1));
        }
        return true;
    }

    // Version 0x3e040 and older: rows of 0x44 bytes are read into a block of their own and widened to 0x4c, the new
    // trailing date made by 0x107156f0. Fields are copied as the original copies them (halfwords, words and
    // doublewords whole, three bytes bit by bit: the effect is the byte, or its high bits, the low bits of
    // row byte 3 keep what the block held).
    bool widen_rows() {
        const auto count = c.u32(frame.at(frame_at::rows));
        const auto old = out(c, 0x10775130, 0x10193c48, {count * object::old_row_size});
        c.set(27, old);
        if (old == 0) return fail(0x10193c58);
        const auto got = out(c, 0x10747a80, 0x10193c70, {old, object::old_row_size, count, stream()});
        if (count != got) {
            out(c, 0x10775170, 0x10193c84, {old});
            return fail(0x10193c8c);
        }
        std::uint32_t from = old, to_offset = 0;
        c.set({{28, 0}, {29, 0}, {30, 0}});
        for (std::int32_t n = 0; n < std::int32_t(c.u32(frame.at(frame_at::rows))); ++n, from += object::old_row_size, to_offset += object::row_size) {
            const auto row = [&] { return c.u32(object + object::rows) + to_offset; };
            c.put8(row() + 0, c.u8(from + 0));
            c.put8(row() + 1, c.u8(from + 1));
            c.put8(row() + 2, c.u8(from + 2));
            c.put8(row() + 3, (c.u8(row() + 3) & 0x07) | (c.u8(from + 3) & 0xf8));
            c.put8(row() + 4, c.u8(from + 4));
            c.put8(row() + 5, c.u8(from + 5));
            for (std::uint32_t at = 6; at <= 0x16; at += 2) {
                const auto field = c.i16(from + at);
                if (at >= 0xe) c.set(17 + (at - 0xe) / 2, std::uint32_t(field));
                c.put16(row() + at, std::uint16_t(field));
            }
            const auto rows = c.u32(object + object::rows);
            c.set({{22, rows}, {23, rows}, {24, to_offset + 0x28}, {25, to_offset + 0x2c}});
            c.put16(row() + 0x1a, c.u16(from + 0x1a));
            c.put16(row() + 0x18, c.u16(from + 0x18));
            c.put8(row() + 0x1c, c.u8(from + 0x1c));
            c.put16(row() + 0x22, c.u16(from + 0x22));
            c.put16(row() + 0x20, c.u16(from + 0x20));
            c.put8(row() + 0x24, c.u8(from + 0x24));
            c.put32(row() + 0x28, c.u32(from + 0x28));
            c.put32(row() + 0x2c, c.u32(from + 0x2c));
            c.put64(row() + 0x30, c.u64(from + 0x30));
            c.put64(row() + 0x38, c.u64(from + 0x38));
            c.put8(row() + 0x40, c.u8(from + 0x40));
            out(c, 0x107156f0, 0x10193f70, {frame.at(frame_at::old_row_date), 0x17, 6, 0x7b3, 0xffffffff});
            const auto date = frame.at(frame_at::old_row_date);
            const auto to = c.u32(object + object::rows) + to_offset + 0x44;
            c.put16(to + 2, c.u16(date + 2));
            c.put16(to, c.u16(date));
            c.put8(to + 4, c.u8(date + 4));
            c.set({{28, std::uint32_t(n + 1)}, {29, to_offset + object::row_size}, {30, from - old + object::old_row_size}});
        }
        out(c, 0x10775170, 0x10193fb4, {old});
        return true;
    }

    // The last list's entries from the files before version 0x3e035 are 0x18 bytes; the 0x20-byte record is made from
    // them (three fields of a date's size and a word stay 0xff: no value in the file).
    bool widen_news() {
        c.set({{17, frame.at(frame_at::old_news_date)}, {18, 0}});
        for (std::int32_t n = 0; n < std::int32_t(c.u32(frame.at(frame_at::news))); ++n) {
            const auto record = frame.at(frame_at::news_entry), old = frame.at(frame_at::old_news_entry);
            out(c, 0x10715880, 0x10194248, {frame.at(frame_at::old_news_date)});
            if (!read(old, 0x18, 1, 0x1019425c)) return fail(0x1019426c);
            const std::uint32_t word = c.u32(old), flag = c.u8(old + 4), second = c.u16(old + 10), first = c.u16(old + 8),
                                fifth = c.u8(old + 12);
            const std::uint32_t a = c.u8(old + 16), b = c.u8(old + 17), d = c.u8(old + 18), e = c.u8(old + 19), f = c.u8(old + 20);
            const std::uint32_t tail = c.u16(old + 22), pivot = c.u8(old + 21);
            c.set({{27, std::uint32_t(std::int16_t(first))}, {28, second}, {29, flag}, {30, word}});
            c.put32(record, word);
            c.put8(record + 4, flag);
            c.put16(record + 10, second);
            c.put16(record + 8, first);
            c.put8(record + 12, fifth);
            c.put8(record + 16, a);
            c.put8(record + 17, b);
            c.put8(record + 18, d);
            c.put8(record + 19, e);
            c.put8(record + 20, f);
            c.put16(record + 22, tail);
            c.put8(record + 21, pivot);
            c.put16(record + 26, 0xffff);
            c.put8(record + 24, 0xff);
            c.put8(record + 28, 0xff);
            out(c, 0x10738d10, 0x101942f4, {c.u32(object + object::news), record, 0x20});
            c.set(18, std::uint32_t(n + 1));
        }
        return true;
    }

    bool news_entries() {
        c.set(17, 0);
        for (std::int32_t n = 0; n < std::int32_t(c.u32(frame.at(frame_at::news))); ++n) {
            if (!read(frame.at(frame_at::news_entry), 0x20, 1, 0x10194324)) return fail(0x10194334);
            out(c, 0x10738d10, 0x10194350, {c.u32(object + object::news), frame.at(frame_at::news_entry), 0x20});
            c.set(17, std::uint32_t(n + 1));
        }
        return true;
    }
};
}

bool load_club_object(Cpu& c, std::uint32_t object, std::uint32_t file) {
    guest::Frame frame(c, 0x10193b10, 0x120, {.first_gpr = 17});
    Loader loader(c, object, file, frame);
    return guest::result(c, loader.run() ? 1 : 0) != 0;
}
}
