// MANAGER_MANAGER.CPP setup block (manager_manager_setup.hpp): the object's writer, 0x10194380.
//
// Every failure files the game's assertion with its own line number and its own pair of name buffers in the
// frame (0x350 - 0x20 k and 0xe8 - 8 k for the k-th site), clears the success flag, closes the stream when it
// is open, and ends.
#include "manager_manager_setup.hpp"
#include "manager_manager_setup_detail.hpp"

namespace cm::aot::manager_manager {
using guest::Cpu;
using namespace setup;
namespace {
constexpr std::int32_t stream_at = 0x4c;
// The assertion sites in the order of the code: the address of the first call of each report (its `bl 0x10739890`)
// and the line it names. Sites 0 and 1 end without closing a stream.
struct Site {
    std::uint32_t at, line;
};
constexpr Site sites[20] = {
    {0x101943c0, 0x21a}, {0x10194438, 0x222}, {0x101944a4, 0x228}, {0x1019450c, 0x22e}, {0x10194584, 0x234},
    {0x10194608, 0x23d}, {0x10194688, 0x247}, {0x101946fc, 0x24d}, {0x10194798, 0x256}, {0x10194818, 0x260},
    {0x1019488c, 0x266}, {0x10194928, 0x26f}, {0x101949a8, 0x279}, {0x10194a1c, 0x27f}, {0x10194ab8, 0x288},
    {0x10194b38, 0x292}, {0x10194bac, 0x298}, {0x10194c48, 0x2a2}, {0x10194cc8, 0x2ac}, {0x10194d3c, 0x2b2}};
// The five lists in the order they are written, with the frame word that carries the count, the entry size and the
// original's call sites (the count's write, the first list_next of the walk and the entry's write).
struct ListPlan {
    std::uint32_t member;
    std::int32_t count_at;
    std::uint32_t size, count_write, next, entry_write;
};
constexpr ListPlan lists[5] = {{object::offers, 0x48, 0x28, 0x101945e8, 0x10194668, 0x101946dc},
                               {object::queue, 0x44, 8, 0x10194778, 0x101947f8, 0x1019486c},
                               {object::deals, 0x40, 0x10, 0x10194908, 0x10194988, 0x101949fc},
                               {object::extras, 0x3c, 4, 0x10194a98, 0x10194b18, 0x10194b8c},
                               {object::news, 0x38, 0x20, 0x10194c28, 0x10194ca8, 0x10194d1c}};

class Saver {
public:
    Saver(Cpu& c, std::uint32_t object, std::uint32_t file, const guest::Frame& frame)
        : c(c), object(object), file(file), frame(frame) {}

    void run() {
        // Archive operations can call the OS, including when close flushes
        // buffered data. The import sees these five registers of the writer.
        const auto counted = c.toc(cell::club_count);
        const auto pool = c.toc(cell::pool_string);
        c.set({{27, counted}, {28, object}, {29, c.toc(cell::success)}, {30, c.toc(cell::message)}, {31, pool}});
        if (file == 0) return refuse(0);
        const auto stream = out(c, 0x107475b0, 0x10194418, {file, pool + 0x5e, 1, 0x16, 4});
        c.put32(frame.at(stream_at), stream);
        if (stream == 0) return refuse(1);
        // The club count word itself, then the rows.
        if (std::int32_t(write(counted, 4, 1, 0x10194488)) != 1) return refuse(2);
        const auto clubs = c.u32(counted);
        if (clubs == 0) return refuse(3);
        const auto written = write(c.u32(object + object::rows), object::row_size, clubs, 0x10194564);
        if (std::int32_t(c.u32(counted)) != std::int32_t(written)) return refuse(4);
        // Each list: its halfword count as a word, then its entries from the first node.
        for (unsigned k = 0; k < 5; ++k) {
            const auto& plan = lists[k];
            const auto first_site = 5 + 3 * k;
            c.put32(frame.at(plan.count_at), std::uint32_t(std::int32_t(c.i16(c.u32(object + plan.member)))));
            if (std::int32_t(write(frame.at(plan.count_at), 4, 1, plan.count_write + 4)) != 1) return refuse(first_site);
            c.set(27, 0);  // r27 counts completed entries, including for an empty list
            const auto head = c.u32(c.u32(object + plan.member) + list::head);
            c.put32(c.u32(object + plan.member) + list::cursor, head);
            for (std::int32_t n = 0; n < c.i16(c.u32(object + plan.member)); ++n) {
                const auto node = out(c, 0x10738e00, plan.next + 4, {c.u32(object + plan.member)});
                if (node == 0) return refuse(first_site + 1);
                if (std::int32_t(write(node, plan.size, 1, plan.entry_write + 4)) != 1) return refuse(first_site + 2);
                c.set(27, std::uint32_t(n + 1));
            }
        }
        out(c, 0x10747900, 0x10194da4, {frame.at(stream_at)});
    }

private:
    Cpu& c;
    std::uint32_t object, file;
    const guest::Frame& frame;

    // 0x10747cc0: `items` items of `size` bytes from `from` to the stream; the count written comes back.
    std::uint32_t write(std::uint32_t from, std::uint32_t size, std::uint32_t items, std::uint32_t back) {
        return out(c, 0x10747cc0, back, {from, size, items, c.u32(frame.at(stream_at))});
    }
    // The k-th assertion; with a stream open (sites 2 and after), the stream is closed after it.
    void refuse(unsigned k) {
        const auto& site = sites[k];
        report(c, site.at, frame.at(0x350 - 0x20 * std::int32_t(k)), frame.at(0xe8 - 8 * std::int32_t(k)), site.line);
        if (k >= 2) out(c, 0x10747900, site.at + 0x44, {frame.at(stream_at)});
    }
};
}

void save_club_object(Cpu& c, std::uint32_t object, std::uint32_t file) {
    guest::Frame frame(c, 0x10194380, 0x390, {.first_gpr = 27});
    Saver(c, object, file, frame).run();
}
}
