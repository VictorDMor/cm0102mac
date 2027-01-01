#pragma once
#include "month_award_adapter.hpp"
#include "award_base_adapter.hpp"
#include "compat/runtime/native_call.hpp"
#include "cpp_object_storage_adapter.hpp"

namespace cm::aot::month_award {
using Word = std::uint32_t;
using Int = std::int32_t;
using Cpu = guest::Cpu;
using Port = SemanticDependencyDispatch;
using Call = compat::NativeCall;

struct Award {
    Cpu& c;
    Word base;
    static constexpr Word first = 0x20, stride = 12, slots = 12, count = first + slots * stride;
    Word row(Word index) const { return base + first + index * stride; }
    int size() const { return c.i8(base + count); }
    Word next() const { return row(Word(size())); }
};

// The base constructor can change the receiver saved in the parameter
// area. The calendar writes also use the live slot count on each store.
struct Calendar : Call {
    using Call::Call;
    Cpu& c = cpu;
    Word receiver() const { return c.u32(c.sp() + 0x78); }

    void initialize() {
        Word month = c.r(27), year = c.r(28);
        const auto lastMonth = std::int8_t(c.r(29));
        const auto lastYear = c.r(30);
        c.set(5, c.toc(-0x61d4));
        c.set({{4, 2}, {3, receiver()}, {0, 0}});
        c.put32(c.r(3), c.r(5));
        c.set(3, receiver());
        c.put8(c.r(3) + 4, 2);
        c.set(3, receiver());
        c.put8(c.r(3) + Award::count, 0);
        // One slot is created even for a reversed interval.
        for (;;) {
            c.put8(Award{c, receiver()}.next() + 8, month);
            ++month;
            c.put16(Award{c, receiver()}.next() + 10, year);
            c.put32(Award{c, receiver()}.next(), Word(-1));
            const Award award{c, receiver()};
            const Word current = c.u8(award.base + Award::count);
            const auto slot = award.row(Word(std::int8_t(current)));
            c.put8(award.base + Award::count, current + 1);
            c.put32(slot + 4, Word(-1));
            c.set({{4, current + 1}, {5, Word(-1)}, {6, award.base}});
            if (std::int8_t(month) > 11) {
                month = 0;
                ++year;
            }
            // The exit operand remains live when a save is supplied.
            if (std::uint16_t(year) == lastYear && std::int8_t(month) > lastMonth) {
                c.set(0, Word(lastMonth));
                break;
            }
            if (std::uint16_t(year) > lastYear) {
                c.set(0, std::uint16_t(year));
                break;
            }
            const int size = Award{c, receiver()}.size();
            if (size >= int(Award::slots)) {
                c.set(0, Word(size));
                break;
            }
        }
        c.set({{27, month}, {28, year}});
    }

    void run() {
        save<27>();
        c.set(27, c.r(10));
        push(0x60);
        const auto sp = c.sp();
        c.put32(sp + 0x78, c.r(3));
        const auto stream = c.u32(sp + 0xa4);
        c.set({{31, stream}, {28, c.u16(sp + 0x9a)}, {29, c.u8(sp + 0x9f)}, {10, stream},
               {30, c.u16(sp + 0xa2)}, {0, c.u8(sp + 0xab)}});
        c.put32(sp + 0x38, c.r(0));
        c.set(3, receiver());
        owned<try_modern_award_base>(0x10435ba0, 0x1044295c);
        initialize();
        c.compare_logical(0, stream, 0);
        if (stream) {
            c.set({{3, receiver()}, {4, stream}});
            owned<try_modern_month_award>(0x10442ae0, 0x10442a54);
        }
        finish<27>(0x60, receiver());
    }
};
inline void construct(State& s, Port* port) { Calendar(s, 0x10442920, port).run(); }

inline void destroy(State& s, Port* port) {
    Call f(s, 0x10442a80, port);
    auto& c = f.cpu;
    const auto object = c.r(3);
    f.save<32>();
    f.spill(31);
    c.set(31, c.r(4));
    f.spill(30);
    c.set(30, object);
    f.record(object);
    f.push(0x40);
    if (object) {
        c.set({{0, c.toc(-0x61d4)}, {4, 0}});
        c.put32(object, c.r(0));
        f.owned<try_modern_award_base>(0x10435c00, 0x10442ab0);
        const auto deletion = std::int16_t(c.r(31));
        c.set(0, Word(deletion));
        f.record(Word(deletion));
        if (deletion > 0) {
            c.set(3, object);
            f.service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                0x10442ac0, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        }
    }
    f.restore<30>(0x40, object);
}

inline void advanceYear(State& s, Port* port) {
    Call f(s, 0x10442f70, port);
    auto& c = f.cpu;
    const Award award{c, c.r(3)};
    const auto count = award.size();
    c.set(0, Word(count));
    f.record(Word(count));
    if (count <= 0) return c.finish();
    const Word first = c.u16(award.row(0) + 10);
    const Word year = std::uint16_t(c.r(4));
    c.set({{0, first}, {4, year}});
    c.compare_logical(0, year, first);
    if (year == first) return c.finish();

    // Any unequal year advances the stored dates by one, even if the
    // caller supplied an earlier year or skipped several seasons.
    c.set({{4, Word(-1)}, {6, 0}, {8, 0}});
    for (Word i = 0; ; ++i) {
        const int active = award.size();
        c.set(0, Word(active));
        c.compare(0, Int(i), active);
        if (Int(i) >= active) break;
        const Word row = award.row(i);
        const auto stamp = c.u16(row + 10);
        c.set({{7, row - Award::first}, {6, (i + 1) * Award::stride}, {5, stamp}, {8, i + 1}, {0, Word(stamp + 1)}});
        c.put16(row + 10, stamp + 1);
        c.put32(row, Word(-1));
        c.put32(row + 4, Word(-1));
    }
    c.finish();
}
} // namespace cm::aot::month_award
