// The original's sort (0x10768300 and its three heapsorts), as C++.
//
// What a caller can observe besides the sorted rows, and so what stays:
// - the order of the comparator calls and of the swaps: comparators are game
//   routines with frames of their own, and ties end where the original's do;
// - the prologue image (saved r21-r31, LR, back chain): the stack audit lists
//   fifteen readers of what 0x107684c0 leaves there, in the match engine, the
//   weather, the league and the finances (tools/stack_contract.py module
//   qsort4x.c), and the other two sorts keep the same image;
// - r21-r31 at each comparator call, which a comparator's prologue saves below
//   that image, and r3-r8, cr0 and the carry as a swap leaves them, which the
//   caller gets back at the return.
// r0 is kept only at the assertion call: the comparator glue and the epilogue
// overwrite it everywhere else.
//
// For the comparators listed in native_orders, the comparisons between the
// first and the last are answered natively on a copy of the rows (the native
// stretch, 2026-12-06): such a comparator leaves nothing that its last call
// and the final swap do not leave again, so only the first comparison (to see
// that the glue reaches the comparator's owner), the last one and the steps
// after it run on the guest. Rows, registers, the stack image and memory end
// as the original's; the instruction count is lower.
#include "qsort4x.hpp"
#include "comparator_glue.hpp"
#include "comp_stats.hpp"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>

namespace cm::aot::qsort4x {
namespace {
using guest::Cpu;

constexpr std::uint32_t comparator_glue = 0x10781320, failed_assertion = 0x107755c0;

// What differs between the three heapsorts.
struct Kind {
    std::uint32_t entry;
    std::uint32_t unit;                          // bytes a swap moves per step
    std::uint32_t after_sibling, after_parent;   // return addresses of the two comparator calls
    std::int32_t assertion = 0;                  // TOC slot of "(member_size & N) == 0", then the file name
    std::uint32_t after_assertion = 0;
};
constexpr Kind bytes{0x10768340, 1, 0x1076842c, 0x10768450};
constexpr Kind words{0x107684c0, 4, 0x107685cc, 0x107685f0, -0x3c04, 0x10768504};
constexpr Kind pairs{0x10768660, 8, 0x10768774, 0x10768798, -0x3c00, 0x107686a4};

// Comparators whose answers the heapsort can take natively, for a run of the
// sort on a copy of the rows (Heapsort::Steps). Each reads only the two rows,
// or the records they point to, writes no memory, and leaves no register that
// one call writes and another does not, other than those the sort's last swap
// overwrites (r3-r6, r3-r8 for the pair sort) and cr0: the comparisons made
// natively leave nothing that the last one, made on the guest, does not.
// `precedes` is the comparator's result < 0, its arithmetic included.
//
// A comparator that makes calls (COMP_STATS.CPP's, which ask for statistics and, for a player, look the club's row
// up) is not call-free, so the glue leaves it to the dispatcher (comparator_glue.hpp) and marks it declined. Such an
// order has `ready`: after the first comparison it says whether every other one is answered as above for this sort
// (no assertion, no sort made by a lookup) and whether the comparator's C++ owner is the one the guest call reached.
struct NativeOrder {
    std::uint32_t code;     // the comparator's code address (its transition vector's first word)
    std::uint32_t width;    // the least row width it reads
    bool (*precedes)(Cpu&, const std::uint8_t* first, const std::uint8_t* second);
    bool (*ready)(Cpu&, std::uint32_t rows, std::uint32_t count, std::uint32_t width) = nullptr;
};
std::int32_t be32(const std::uint8_t* at) {
    return std::int32_t(std::uint32_t(at[0]) << 24 | std::uint32_t(at[1]) << 16 | std::uint32_t(at[2]) << 8 | at[3]);
}
std::int32_t be16(const std::uint8_t* at) { return std::int16_t(std::uint16_t(at[0] << 8 | at[1])); }
bool negative_difference(std::int32_t a, std::int32_t b) { return std::int32_t(std::uint32_t(a) - std::uint32_t(b)) < 0; }
// PLAYER_STATS compare_relations, SHORTLIST_MANAGER compare_pairs: the major word, then the minor one unless
// either is -1 (a wildcard: equal). Rows are never null here.
template<unsigned Major, unsigned Minor, bool ByteMinor>
bool by_major_then_minor(Cpu&, const std::uint8_t* a, const std::uint8_t* b) {
    const auto left = be32(a + Major), right = be32(b + Major);
    if (left != right) return negative_difference(left, right);
    const std::int32_t left_minor = ByteMinor ? std::int8_t(a[Minor]) : be32(a + Minor);
    const std::int32_t right_minor = ByteMinor ? std::int8_t(b[Minor]) : be32(b + Minor);
    if (left_minor == -1 || right_minor == -1) return false;
    return negative_difference(left_minor, right_minor);
}
// SHORTLIST_MANAGER compare_by_value_then_key: the word at +8, then the one at +4.
bool by_value_then_key(Cpu&, const std::uint8_t* a, const std::uint8_t* b) {
    const auto value = std::int32_t(std::uint32_t(be32(a + 8)) - std::uint32_t(be32(b + 8)));
    return value != 0 ? value < 0 : negative_difference(be32(a + 4), be32(b + 4));
}
// GAME compare_records_by_pair: rows are record addresses; the records' halfwords +4, then +6.
bool records_by_pair(Cpu& c, const std::uint8_t* a, const std::uint8_t* b) {
    const auto first = std::uint32_t(be32(a)), second = std::uint32_t(be32(b));
    const auto key = std::int32_t(c.i16(first + 4)), other = std::int32_t(c.i16(second + 4));
    if (key != other) return key < other;
    return std::int32_t(c.i16(first + 6)) < std::int32_t(c.i16(second + 6));
}
// GAME compare_halfwords.
bool halfwords(Cpu&, const std::uint8_t* a, const std::uint8_t* b) { return be16(a) < be16(b); }
constexpr NativeOrder native_orders[] = {
    {0x10309a00, 8, by_major_then_minor<0, 4, true>},
    {0x10358f20, 12, by_value_then_key},
    {0x10358f50, 12, by_value_then_key},
    {0x103663b0, 8, by_major_then_minor<4, 0, false>},
    {0x10366410, 8, by_major_then_minor<0, 4, false>},
    {0x1013ad10, 4, records_by_pair},
    {0x1013acf0, 2, halfwords},
    {0x10460e70, 0x7c, comp_stats::club_rows_precede, comp_stats::club_order_ready},
    {0x10460f50, 0x30, comp_stats::player_rows_precede, comp_stats::player_order_ready},
};
// CM_QSORT4X_GUEST_ORDER=1: every comparison on the guest (to compare); CM_QSORT4X_ORDER_STATS=1: the count of
// native stretches at exit.
std::atomic<bool> native_order_enabled = std::getenv("CM_QSORT4X_GUEST_ORDER") == nullptr;
std::atomic<std::uint64_t> native_stretches{0};
const struct StretchReport {
    ~StretchReport() {
        if (std::getenv("CM_QSORT4X_ORDER_STATS"))
            std::fprintf(stderr, "qsort4x: %llu native stretches\n", static_cast<unsigned long long>(native_stretches.load()));
    }
} stretch_report;
std::atomic<bool> spoiled_stretch{false};  // checks: every native answer inverted
const NativeOrder* native_order(std::uint32_t code, std::uint32_t width) {
    if (!native_order_enabled.load(std::memory_order_relaxed)) return nullptr;
    for (const auto& order : native_orders)
        if (order.code == code && width >= order.width) return &order;
    return nullptr;
}

class Heapsort {
public:
    Heapsort(Cpu& cpu, const Kind& kind, std::uint32_t rows, std::uint32_t count, std::uint32_t width,
             std::uint32_t compare)
        : c(cpu), kind(kind), rows(rows), count(count), width(width), compare(compare) { at.sibling_at = cpu.r(21); }

    void run() {
        guest::Frame frame(c, kind.entry, 0x70, {.first_gpr = 21});
        if (kind.assertion) {
            at.sibling_at = count;  // r21 holds the count until the first sibling
            c.set(4, c.toc(kind.assertion));
        }
        c.compare_logical(0, count, 2);
        if (count < 2) return;
        if (kind.assertion) check_width();

        at.left = (count >> 1) + 1;
        at.right = count;
        at.left_at = rows + width * (at.left - 1);
        at.right_at = rows + width * (count - 1);
        Steps steps{.h = *this};
        // A comparator the sort can answer natively: the first comparison is made on the guest, then the rest
        // natively on a copy of the rows, up to the last one, which is made on the guest again with the rows put
        // back as they are then; the steps after it are the guest's too (Steps).
        if (compare != 0) {
            order = native_order(c.u32(compare), width);
            if (order) {
                start = at;
                steps.mode = Mode::probe;
            }
        }
        heap(at, steps);
        if (steps.mode != Mode::guest) throw std::logic_error("qsort4x: the native stretch did not end on the guest");
    }

private:
    // The heap is rows 1..right (1-based); rows left..right already satisfy
    // it. Each `_at` is the address of that row.
    struct Cursor {
        std::uint32_t left = 0, right = 0, left_at = 0, right_at = 0;
        std::uint32_t node = 0, node_at = 0, parent_at = 0;
        std::uint32_t sibling_at = 0;  // r21: the caller's value (or the count) until a node has a sibling
    };
    enum class Mode { guest, probe, native, count };
    // What each step of the heap does: on the guest (the original's registers and calls), or on `rows_copy`
    // with the comparator answered natively (the counting pass, the native stretch).
    struct Steps {
        Heapsort& h;
        Mode mode = Mode::guest;
        std::vector<std::uint8_t>* copy = nullptr;
        std::uint64_t made = 0, last = 0;  // comparisons made; the one made on the guest again

        std::uint8_t* row(std::uint32_t address) const { return copy->data() + (address - h.rows); }
        void logical(std::uint32_t a, std::uint32_t b) { if (mode == Mode::guest || mode == Mode::probe) h.c.compare_logical(0, a, b); }
        void bounds(const Cursor& k) { if (mode == Mode::guest || mode == Mode::probe) h.bounds(k); }
        bool precedes(const Cursor& k, std::uint32_t first, std::uint32_t second, std::uint32_t back) {
            ++made;
            if (mode == Mode::count) return h.order->precedes(h.c, row(first), row(second));
            if (mode == Mode::native) {
                if (made != last) return h.order->precedes(h.c, row(first), row(second)) != spoiled_stretch.load(std::memory_order_relaxed);
                // The last comparison: the rows as they are now, then the guest from here on.
                h.c.s.memory.copy_in(h.rows, *copy);
                mode = Mode::guest;
                h.bounds(k);
            }
            const bool result = h.precedes(k, first, second, back);
            if (mode == Mode::probe) {
                mode = Mode::guest;
                // Only when the glue reached the comparator's owner directly and it did not decline: otherwise the
                // guest call ran (a check, a diagnostic, the original's body), and the rest stays on the guest.
                // The native answer must agree with the guest's on the same rows (nothing has moved yet).
                const bool owner = h.order->ready ? h.order->ready(h.c, h.rows, h.count, h.width) : !h.comparator.declined;
                if (h.direct && h.comparator.code == h.order->code && owner) {
                    const auto bytes = std::size_t(h.width);
                    const auto a = h.c.s.memory.copy_out(first, bytes), b = h.c.s.memory.copy_out(second, bytes);
                    if (h.order->precedes(h.c, a.data(), b.data()) == result) begin_native();
                }
            }
            return result;
        }
        void swap(std::uint32_t first, std::uint32_t second) {
            if (mode == Mode::guest || mode == Mode::probe) { h.swap(first, second); return; }
            std::swap_ranges(row(first), row(first) + h.width, row(second));
        }
        // The count of comparisons the whole sort makes, from the rows as they were at its start (no row has moved
        // before the first comparison).
        void begin_native() {
            // Reused per thread: the shortlists sort small arrays many times a day.
            thread_local std::vector<std::uint8_t> counted;
            rows_copy = h.c.s.memory.copy_out(h.rows, std::size_t(h.count) * h.width);
            counted.assign(rows_copy.begin(), rows_copy.end());
            Steps counting{.h = h, .mode = Mode::count, .copy = &counted};
            auto cursor = h.start;
            h.heap(cursor, counting);
            if (counting.made <= 1) return;  // the probe was the last one
            copy = &rows_copy;
            last = counting.made;
            mode = Mode::native;
            native_stretches.fetch_add(1, std::memory_order_relaxed);
        }
        std::vector<std::uint8_t> rows_copy;
    };

    template<class S> void heap(Cursor& k, S& steps) {
        for (;;) {
            steps.logical(k.left, 1);
            if (k.left > 1) {
                // Building the heap: the next row down becomes a root.
                k.left_at -= width;
                --k.left;
            } else {
                // The heap is built: its top is the largest row left, and goes to the end.
                steps.swap(k.right_at, k.left_at);
                --k.right;
                steps.logical(k.right, 1);
                if (k.right == 1) return;
                k.right_at -= width;
            }
            steps.bounds(k);
            sift_down(k, steps);
        }
    }

    // What a comparator's prologue may save of the heap's bounds.
    void bounds(const Cursor& k) {
        c.set({{24, k.right_at}, {25, k.left_at}, {27, k.right}, {28, k.left}, {29, rows}, {30, width}, {31, compare}});
    }

    // Moves the row at `left` down until neither child sorts after it.
    template<class S> void sift_down(Cursor& k, S& steps) {
        k.node = k.left;
        k.node_at = rows + width * (k.left - 1);
        for (;;) {
            steps.logical(k.node << 1, k.right);
            if ((k.node << 1) > k.right) return;
            k.parent_at = k.node_at;
            k.node *= 2;
            k.node_at = rows + width * (k.node - 1);
            steps.logical(k.node, k.right);
            if (k.node < k.right) {
                k.sibling_at = k.node_at + width;
                if (steps.precedes(k, k.node_at, k.sibling_at, kind.after_sibling)) {
                    k.node_at = k.sibling_at;
                    ++k.node;
                }
            }
            if (!steps.precedes(k, k.parent_at, k.node_at, kind.after_parent)) return;
            steps.swap(k.node_at, k.parent_at);
        }
    }

    // compare(first, second) < 0, through the comparator's transition vector.
    bool precedes(const Cursor& k, std::uint32_t first, std::uint32_t second, std::uint32_t back) {
        c.set({{21, k.sibling_at}, {22, k.node_at}, {23, k.parent_at}, {26, k.node}});
        c.set({{3, first}, {4, second}, {12, compare}});
        // Without the dispatcher where comparator_glue.hpp can (the same state);
        // the stack check is the one Cpu::call makes.
        const auto stack = c.sp();
        direct = call_glue_directly(c.s, back, comparator);
        if (!direct) c.call(comparator_glue, back);
        else if (c.sp() != stack) throw std::logic_error("Guest call returned on a different stack: " + hex_address(comparator_glue));
        c.set(2, c.u32(c.sp() + 0x14));
        const auto order = std::int32_t(c.r(3));
        c.compare(0, order, 0);
        return order < 0;
    }

    // Exchanges two rows a unit at a time. The byte sort moves `width` bytes;
    // the other two move whole units and leave a remainder of the width alone.
    // The loop counts down from steps + 1, as the original's does.
    void swap(std::uint32_t first, std::uint32_t second) {
        auto remaining = (kind.unit == 1 ? width : kind.unit == 4 ? width >> 2 : width >> 3) + 1;
        if (kind.unit == 8) {
            while (--remaining != 0) {
                const auto second_high = c.u32(second), second_low = c.u32(second + 4);
                const auto first_high = c.u32(first), first_low = c.u32(first + 4);
                c.put32(second + 4, first_low);
                c.put32(second, first_high);
                c.put32(first + 4, second_low);
                c.put32(first, second_high);
                first += 8;
                second += 8;
                c.set({{3, first_low}, {7, second_high}, {8, second_low}});
            }
            c.set({{4, first - 8}, {5, second - 8}, {6, 0}});
        } else if (kind.unit == 4) {
            while (--remaining != 0) {
                const auto moved = c.u32(second);
                c.put32(second, c.u32(first));
                c.put32(first, moved);
                first += 4;
                second += 4;
                c.set(6, moved);
            }
            c.set({{3, first - 4}, {4, second - 4}, {5, 0}});
        } else {
            while (--remaining != 0) {
                const auto moved = c.i8(second);
                c.put8(second, c.u8(first));
                c.put8(first, std::uint8_t(moved));
                ++first;
                ++second;
                c.set(6, std::uint32_t(std::int32_t(moved)));
            }
            c.set({{3, first - 1}, {4, second - 1}, {5, 0}});
        }
        // `subic.` reaching zero: cr0 equal, carry set.
        c.compare(0, 0, 0);
        c.s.wr<1>(guest::reg::xer_ca, 1);
    }

    // The word and pair sorts assert that the width is a multiple of their
    // unit. The entry never sends them another width, and nothing else calls
    // them; the report is here because the original has it.
    void check_width() {
        const auto remainder = width & (kind.unit - 1);
        c.compare(0, std::int32_t(remainder), 0);
        if (remainder == 0) return;
        const auto text = c.r(4);
        c.set({{21, count}, {29, rows}, {30, width}, {31, compare}});
        c.set({{0, remainder}, {3, text}, {4, text + 0x17}, {5, 0x78}});
        c.call(failed_assertion, kind.after_assertion);
    }

    Cpu& c;
    const Kind& kind;
    const std::uint32_t rows, count, width, compare;
    Cursor at, start;  // the heap; as it was before the first comparison
    const NativeOrder* order = nullptr;
    GlueTarget comparator;
    bool direct = false;  // the last comparator call went through the glue directly
};
}

void set_native_order(bool enabled) { native_order_enabled.store(enabled); }
void spoil_native_order(bool spoiled) { spoiled_stretch.store(spoiled); }
std::uint64_t native_order_stretches() { return native_stretches.load(std::memory_order_relaxed); }

void sort_by_bytes(Cpu& c, std::uint32_t rows, std::uint32_t count, std::uint32_t width, std::uint32_t compare) {
    Heapsort(c, bytes, rows, count, width, compare).run();
}
void sort_by_words(Cpu& c, std::uint32_t rows, std::uint32_t count, std::uint32_t width, std::uint32_t compare) {
    Heapsort(c, words, rows, count, width, compare).run();
}
void sort_by_pairs(Cpu& c, std::uint32_t rows, std::uint32_t count, std::uint32_t width, std::uint32_t compare) {
    Heapsort(c, pairs, rows, count, width, compare).run();
}

void sort(Cpu& c, std::uint32_t, std::uint32_t, std::uint32_t width, std::uint32_t compare) {
    // The arguments stay in r3-r6 for the sort chosen here.
    guest::Frame frame(c, 0x10768300, 0x40, {});
    // The pair sort is called through its page, where the fused 8-byte sort
    // (tools/native_sort8.py) answers first for the comparators it knows,
    // unless the heapsort here can answer this comparator natively.
    if ((width & 7) == 0) {
        if (compare != 0 && native_order(c.u32(compare), width)) call(c, pairs.entry, 0x10768318);
        else c.call(pairs.entry, 0x10768318);
    }
    else if ((width & 3) == 0) call(c, words.entry, 0x10768328);
    else call(c, bytes.entry, 0x10768330);
}
}
