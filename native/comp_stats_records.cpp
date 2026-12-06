// COMP_STATS.CPP block 2a, the records' news: a record's fields of kind 1..22 written as the items of a news record
// (0x10461800) and read back from one for a screen (0x10462020), both through the NEWS.CPP item routines, which stay
// generated. The frame, its news counter byte at +0x38 (which the text routines advance through its address) and the
// non-volatile registers at each call are the original's.
#include "comp_stats.hpp"
#include "comp_stats_detail.hpp"
#include "native_fp.hpp"

namespace cm::aot::comp_stats {
namespace {
using guest::Cpu;
using guest::Frame;

constexpr std::uint32_t put_item = 0x102cb4b0, get_item = 0x102cb570;  // NEWS.CPP: (news, index, value), (news, index)
constexpr std::uint32_t date_of_day = 0x107156b0;
constexpr std::uint32_t counter_offset = 0x38;  // the item index, a byte of the frame

using Registers = std::initializer_list<std::pair<unsigned, std::uint32_t>>;
void assertion(Cpu& c, const Frame& frame, std::uint32_t at, std::uint32_t name, std::uint32_t extension, std::uint32_t line,
               Registers registers) {
    c.set(registers);
    const auto pool = c.toc(toc::pool);
    guest::report_assertion(c, {at, pool + 0x22, pool + 0x31, pool + 0x3e, frame.at(std::int32_t(name)),
                                frame.at(std::int32_t(extension)), line});
}
std::uint32_t flag(Cpu& c) { return c.toc(-0x7bac); }
std::uint32_t buffer(Cpu& c) { return c.toc(-0x7ba8); }
std::uint32_t pool(Cpu& c) { return c.toc(toc::pool); }

// What one item of a record is: a number, from (written to) a record byte (signed in the news, unsigned from it),
// halfword (signed or unsigned) or word, or a text part that a RECORD_UTILS routine moves by itself (text_a: a name,
// text_b and text_c: other string fields; the twin's routines at +0x1e0 higher addresses).
enum class Op : std::uint8_t { s8, s16, u16, word, u8, text_a, text_b, text_c };
struct Item {
    std::int8_t kind;
    Op op;
    std::uint16_t offset;
    std::uint32_t back;  // the return address of the item's call
};
// 0x10461800: the items of each kind in the order the original writes them, except kind 18's first (a percentage).
constexpr Item fill_items[] = {
    {1, Op::s8, 0x0, 0x1046195c},
    {1, Op::word, 0x4, 0x10461974},
    {2, Op::s16, 0x8, 0x10461994},
    {2, Op::word, 0xc, 0x104619ac},
    {2, Op::u16, 0x10, 0x104619c4},
    {3, Op::s16, 0x14, 0x104619e4},
    {3, Op::word, 0x18, 0x104619fc},
    {3, Op::u16, 0x1c, 0x10461a14},
    {4, Op::s16, 0x20, 0x10461a34},
    {4, Op::word, 0x24, 0x10461a4c},
    {4, Op::u16, 0x28, 0x10461a64},
    {5, Op::s8, 0x2c, 0x10461a88},
    {5, Op::s8, 0x2d, 0x10461aa4},
    {5, Op::word, 0x30, 0x10461abc},
    {5, Op::u16, 0x34, 0x10461ad4},
    {6, Op::word, 0x38, 0x10461af4},
    {6, Op::text_a, 0x3c, 0x10461b04},
    {7, Op::word, 0x60, 0x10461b24},
    {7, Op::text_a, 0x64, 0x10461b34},
    {8, Op::word, 0x88, 0x10461b54},
    {8, Op::word, 0x8c, 0x10461b6c},
    {8, Op::u16, 0x90, 0x10461b84},
    {9, Op::text_a, 0x94, 0x10461b9c},
    {10, Op::text_a, 0xb8, 0x10461bb4},
    {11, Op::text_b, 0xdc, 0x10461bcc},
    {11, Op::word, 0xf0, 0x10461be4},
    {12, Op::text_b, 0xf4, 0x10461bfc},
    {12, Op::word, 0x108, 0x10461c14},
    {13, Op::text_b, 0x10c, 0x10461c2c},
    {13, Op::word, 0x120, 0x10461c44},
    {14, Op::text_b, 0x124, 0x10461c5c},
    {14, Op::word, 0x138, 0x10461c74},
    {15, Op::s8, 0x13c, 0x10461c98},
    {15, Op::text_c, 0x140, 0x10461ca8},
    {15, Op::word, 0x158, 0x10461cc0},
    {15, Op::u16, 0x15c, 0x10461cd8},
    {16, Op::s8, 0x160, 0x10461cfc},
    {16, Op::text_c, 0x164, 0x10461d0c},
    {16, Op::text_a, 0x17c, 0x10461d1c},
    {17, Op::s8, 0x1a0, 0x10461d40},
    {17, Op::text_c, 0x1a4, 0x10461d50},
    {17, Op::word, 0x1bc, 0x10461d68},
    {17, Op::u16, 0x1c0, 0x10461d80},
    {18, Op::text_c, 0x1c8, 0x10461dc8},
    {18, Op::s8, 0x1e0, 0x10461de4},
    {18, Op::word, 0x1e4, 0x10461dfc},
    {18, Op::u16, 0x1e8, 0x10461e14},
    {19, Op::s8, 0x1ec, 0x10461e38},
    {19, Op::text_c, 0x1f0, 0x10461e48},
    {19, Op::word, 0x208, 0x10461e60},
    {19, Op::u16, 0x20c, 0x10461e78},
    {20, Op::s8, 0x210, 0x10461e9c},
    {20, Op::s8, 0x211, 0x10461eb8},
    {20, Op::text_c, 0x214, 0x10461ec8},
    {20, Op::word, 0x22c, 0x10461ee0},
    {20, Op::u16, 0x230, 0x10461ef8},
    {21, Op::s16, 0x234, 0x10461f18},
    {21, Op::u16, 0x236, 0x10461f30},
    {21, Op::text_c, 0x23c, 0x10461f40},
    {21, Op::text_a, 0x254, 0x10461f50},
    {22, Op::s16, 0x278, 0x10461f70},
    {22, Op::u16, 0x27a, 0x10461f88},
    {22, Op::text_c, 0x280, 0x10461f98},
    {22, Op::text_a, 0x298, 0x10461fa8},
};
// 0x10462020: the same items read, except kind 18's first and the first two numbers and the date of kinds 21 and 22.
constexpr Item read_items[] = {
    {1, Op::u8, 0x0, 0x10462174},
    {1, Op::word, 0x4, 0x1046218c},
    {2, Op::u16, 0x8, 0x104621ac},
    {2, Op::word, 0xc, 0x104621c4},
    {2, Op::u16, 0x10, 0x104621dc},
    {3, Op::u16, 0x14, 0x104621fc},
    {3, Op::word, 0x18, 0x10462214},
    {3, Op::u16, 0x1c, 0x1046222c},
    {4, Op::u16, 0x20, 0x1046224c},
    {4, Op::word, 0x24, 0x10462264},
    {4, Op::u16, 0x28, 0x1046227c},
    {5, Op::u8, 0x2c, 0x1046229c},
    {5, Op::u8, 0x2d, 0x104622b4},
    {5, Op::word, 0x30, 0x104622cc},
    {5, Op::u16, 0x34, 0x104622e4},
    {6, Op::word, 0x38, 0x10462304},
    {6, Op::text_a, 0x3c, 0x10462318},
    {7, Op::word, 0x60, 0x10462334},
    {7, Op::text_a, 0x64, 0x10462348},
    {8, Op::word, 0x88, 0x10462364},
    {8, Op::word, 0x8c, 0x1046237c},
    {8, Op::u16, 0x90, 0x10462394},
    {9, Op::text_a, 0x94, 0x104623b0},
    {10, Op::text_a, 0xb8, 0x104623c8},
    {11, Op::text_b, 0xdc, 0x104623e0},
    {11, Op::word, 0xf0, 0x104623f4},
    {12, Op::text_b, 0xf4, 0x10462410},
    {12, Op::word, 0x108, 0x10462424},
    {13, Op::text_b, 0x10c, 0x10462440},
    {13, Op::word, 0x120, 0x10462454},
    {14, Op::text_b, 0x124, 0x10462470},
    {14, Op::word, 0x138, 0x10462484},
    {15, Op::u8, 0x13c, 0x104624a4},
    {15, Op::text_c, 0x140, 0x104624b8},
    {15, Op::word, 0x158, 0x104624cc},
    {15, Op::u16, 0x15c, 0x104624e4},
    {16, Op::u8, 0x160, 0x10462504},
    {16, Op::text_c, 0x164, 0x10462518},
    {16, Op::text_a, 0x17c, 0x10462528},
    {17, Op::u8, 0x1a0, 0x10462544},
    {17, Op::text_c, 0x1a4, 0x10462558},
    {17, Op::word, 0x1bc, 0x1046256c},
    {17, Op::u16, 0x1c0, 0x10462584},
    {18, Op::text_c, 0x1c8, 0x104625e4},
    {18, Op::u8, 0x1e0, 0x104625f8},
    {18, Op::word, 0x1e4, 0x10462610},
    {18, Op::u16, 0x1e8, 0x10462628},
    {19, Op::u8, 0x1ec, 0x10462648},
    {19, Op::text_c, 0x1f0, 0x1046265c},
    {19, Op::word, 0x208, 0x10462670},
    {19, Op::u16, 0x20c, 0x10462688},
    {20, Op::u8, 0x210, 0x104626a8},
    {20, Op::u8, 0x211, 0x104626c0},
    {20, Op::text_c, 0x214, 0x104626d4},
    {20, Op::word, 0x22c, 0x104626e8},
    {20, Op::u16, 0x230, 0x10462700},
    {21, Op::text_c, 0x23c, 0x10462770},
    {21, Op::text_a, 0x254, 0x10462780},
    {22, Op::text_c, 0x280, 0x104627ec},
    {22, Op::text_a, 0x298, 0x104627fc},
};
constexpr std::uint32_t text_functions_fill[] = {0x1030dcd0, 0x1030e450, 0x1030e110};  // text_a, text_b, text_c
constexpr std::uint32_t text_functions_read[] = {0x1030dee0, 0x1030e5d0, 0x1030e2a0};
constexpr std::int8_t last_kind = 22;
// Kind 0 and everything outside 1..22 (a signed byte, compared unsigned against 0x16) is an assertion.
bool known_kind(std::int8_t kind) { return std::uint8_t(kind) <= last_kind && kind != 0; }

// The items of a news record being written: an index byte in the frame, one NEWS call per number.
struct Writer {
    Cpu& c;
    const Frame& frame;
    std::uint32_t news;
    std::uint32_t counter() const { return frame.at(counter_offset); }
    void number(std::uint32_t value, std::uint32_t back) {
        const auto index = c.u8(counter());
        c.put8(counter(), index + 1u);
        c.set({{3, news}, {4, index}, {5, value}});
        c.call(put_item, back);
    }
    // A RECORD_UTILS routine writing the text at `source`: (source, news, counter's address).
    void text(std::uint32_t function, std::uint32_t source, std::uint32_t back) {
        c.set({{3, source}, {4, news}, {5, counter()}});
        c.call(function, back);
    }
};
// The items of a news record being read: the index byte again, one NEWS call per number.
struct Reader {
    Cpu& c;
    const Frame& frame;
    std::uint32_t news;
    std::uint32_t counter() const { return frame.at(counter_offset); }
    std::uint32_t number(std::uint32_t back) {
        const auto index = c.u8(counter());
        c.put8(counter(), index + 1u);
        c.set({{3, news}, {4, index}});
        c.call(get_item, back);
        return c.r(3);
    }
    void text(std::uint32_t function, std::uint32_t destination, std::uint32_t back) {
        c.set({{3, news}, {4, counter()}, {5, destination}});
        c.call(function, back);
    }
};
}

bool fill_record_news(Cpu& c, std::uint32_t competition, std::uint32_t record, std::uint32_t kind_word, std::uint32_t news) {
    Frame frame(c, 0x10461800, 0xe0, {.first_gpr = 26});
    c.set({{26, kind_word}, {27, buffer(c)}, {28, pool(c)}, {29, flag(c)}, {30, record}, {31, news}});
    if (record == 0) {
        assertion(c, frame, 0x10461844, 0x94, 0x4c, 0x1ab7, {});
        return false;
    }
    if (news == 0) {
        assertion(c, frame, 0x104618a4, 0x74, 0x44, 0x1abf, {});
        return false;
    }
    Writer out{c, frame, news};
    c.put8(out.counter(), 0);
    out.number(competition, 0x10461908);
    const auto kind = std::int8_t(kind_word);
    out.number(std::uint32_t(std::int32_t(kind)), 0x10461920);
    if (!known_kind(kind)) {
        assertion(c, frame, 0x10461fc4, 0x54, 0x3c, 0x1bc0, {});
        return false;
    }
    if (kind == 18) {  // the percentage at +0x1c4 as whole percent, through the original's spill at frame+0xb4
        native_fp::Arithmetic fp(c);
        const auto bits = fp.fctiwz(0, multiply_single(percent, double(c.f32(record + 0x1c4))));
        c.put64(frame.at(0xb4), bits);
        out.number(c.u32(frame.at(0xb8)), 0x10461db8);
    }
    for (const auto& item : fill_items) {
        if (item.kind != kind) continue;
        const auto at = record + item.offset;
        switch (item.op) {
        case Op::s8: out.number(std::uint32_t(std::int32_t(std::int8_t(c.u8(at)))), item.back); break;
        case Op::s16: out.number(std::uint32_t(std::int32_t(c.i16(at))), item.back); break;
        case Op::u16: out.number(c.u16(at), item.back); break;
        case Op::word: out.number(c.u32(at), item.back); break;
        default: out.text(text_functions_fill[static_cast<unsigned>(item.op) - static_cast<unsigned>(Op::text_a)], at, item.back);
        }
    }
    return true;
}

bool read_record_news(Cpu& c, std::uint32_t news, std::uint32_t competition, std::uint32_t record, std::uint32_t kind_out) {
    Frame frame(c, 0x10462020, 0xf0, {.first_gpr = 25});
    c.set({{25, competition}, {26, kind_out}, {27, buffer(c)}, {28, pool(c)}, {29, flag(c)}, {30, record}, {31, news}});
    if (news == 0) {
        assertion(c, frame, 0x10462064, 0xa4, 0x5c, 0x1bd7, {});
        return false;
    }
    if (record == 0) {
        assertion(c, frame, 0x104620c4, 0x84, 0x54, 0x1bdf, {});
        return false;
    }
    Reader in{c, frame, news};
    c.put8(in.counter(), 0);
    c.put32(competition, in.number(0x10462120));
    c.put8(kind_out, in.number(0x10462138));
    const auto kind = std::int8_t(c.u8(kind_out));
    if (!known_kind(kind)) {
        assertion(c, frame, 0x10462818, 0x64, 0x4c, 0x1ce2, {});
        return false;
    }
    if (kind == 18) {  // whole percent into the fraction at +0x1c4: the int through the bias, divided in double, rounded
        const auto whole = in.number(0x104625a4);
        // The int through the bias at frame+0xc4 (0x43300000, then the word with its sign flipped), as the original.
        c.put32(frame.at(0xc8), whole ^ 0x80000000u);
        c.put32(frame.at(0xc4), 0x43300000u);
        c.put_f32(record + 0x1c4, float(double(std::int32_t(whole)) / percent));
    } else if (kind == 21 || kind == 22) {  // two halfwords make a date, kept as day, year and a byte
        const auto date_at = kind == 21 ? 0x44u : 0x3cu;
        const auto fields = kind == 21 ? 0x234u : 0x278u;
        const auto first = in.number(kind == 21 ? 0x10462720 : 0x1046279c);
        c.set(27, first & 0xffff);
        const auto second = in.number(kind == 21 ? 0x10462738 : 0x104627b4);
        c.set({{3, frame.at(date_at)}, {4, std::uint32_t(std::int32_t(std::int16_t(first)))}, {5, second & 0xffff}});
        c.call(date_of_day, kind == 21 ? 0x10462748 : 0x104627c4);
        c.put16(record + fields + 2, c.u16(frame.at(date_at) + 2));
        c.put16(record + fields, c.u16(frame.at(date_at)));
        c.put8(record + fields + 4, c.u8(frame.at(date_at) + 4));
    }
    for (const auto& item : read_items) {
        if (item.kind != kind) continue;
        const auto at = record + item.offset;
        switch (item.op) {
        case Op::u8: c.put8(at, in.number(item.back)); break;
        case Op::u16: c.put16(at, in.number(item.back)); break;
        case Op::word: c.put32(at, in.number(item.back)); break;
        default: in.text(text_functions_read[static_cast<unsigned>(item.op) - static_cast<unsigned>(Op::text_a)], at, item.back);
        }
    }
    return true;
}
}
