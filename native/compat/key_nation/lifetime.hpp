#pragma once
#include "call.hpp"
#include "allocator_adapter.hpp"
#include "import_descriptor_adapter.hpp"

namespace cm::aot::key_nation {
inline void construct_row(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x101935f0, services);
    auto& c = call.cpu;
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(3));
    call.save_link();
    c.set(3, c.r(31) + Calendar::first);
    call.allocate_frame(0x40);
    call.owned<try_modern_date>(0x10715880, 0x1019360c);
    c.set(3, c.r(31) + Calendar::last);
    call.owned<try_modern_date>(0x10715880, 0x10193614);
    call.restore<31>(0x40, c.r(31));
}

namespace lifecycle {
struct Competitions {
    Call& call;
    guest::Cpu& c;

    void invoke(Word back) {
        auto& s = c.s;
        constexpr Word bridge = import_descriptor::generic_entry;
        call.member<try_modern_import_descriptor>(bridge, back, s.import_descriptor_original_body == bridge,
                                                  s.import_descriptor_observer);
        c.set(2, c.u32(c.sp() + 0x14));
    }
    bool more(unsigned index, unsigned offset) {
        c.set(index, c.r(index) + 1);
        c.set(offset, c.r(offset) + Calendar::bytes);
        c.compare(0, std::int32_t(c.r(index)), rules::count);
        return c.cr(0) & 8;
    }

    // A competition constructor may change its own calendar. Read the date
    // specifications only after it has returned and materialize both dates.
    template <bool First> void date() {
        constexpr Word offset = First ? Calendar::first : Calendar::last, scratch = First ? 0x40 : 0x38,
                       result = First ? 4 : 3;
        auto address = c.r(26) + offset;
        c.set(4, Word(c.i16(address + 8)));
        if constexpr (First) c.set(3, c.sp() + scratch);
        c.set(5, c.u8(address + 10));
        c.set(6, c.u16(address + 12));
        c.set(7, Word(c.i16(address + 14)));
        call.owned<try_modern_date>(0x107156f0, First ? 0x10191da8 : 0x10191dd8);
        c.set(result, c.u16(c.sp() + scratch + 2));
        if constexpr (First) c.set(3, c.sp() + 0x38);
        c.set(0, c.u8(c.sp() + scratch + 4));
        address = c.r(26) + offset;
        c.put16(address + 2, c.r(result));
        c.set(result, Word(c.i16(c.sp() + scratch)));
        c.put16(address, c.r(result));
        c.put8(address + 4, c.r(0));
    }
    bool create() {
        c.set(26, c.r(29) + c.r(28));
        c.set(3, c.u32(c.r(26)));
        if (call.nonnull(3)) {
            c.set(0, c.u8(c.r(3) + Nation::active));
            if (!call.byte(0)) return true;
        }
        c.set(12, c.u32(c.r(26) + Calendar::setup));
        if (!call.nonnull(12)) return true;
        c.set(3, c.r(26));
        invoke(0x10191d28);
        if (!call.byte(3)) {
            call.alert(c.r(31), c.r(30), {0x1d1, 0x50, 0x48, 0x10191d4c});
            call.fail();
            return false;
        }
        date<true>();
        date<false>();
        return true;
    }
    // A save visits the same list as teardown. Virtual calls may replace
    // or shrink that list. Read the current count and pointer on every pass.
    template <bool Release> void visit() {
        constexpr unsigned row = Release ? 25 : 26, index = Release ? 26 : 27, offset = Release ? 29 : 30;
        constexpr Word method = Release ? 8 : 0x24;
        const auto list = [&] { return c.u32(c.r(row) + Calendar::list); };
        c.set(0, list());
        if (!call.nonnull(0)) return;
        if constexpr (Release)
            c.set({{offset, 0}, {index, 0}, {31, 0}});
        else
            c.set({{index, 0}, {offset, 0}});
        for (;;) {
            c.set(0, c.u32(c.r(row) + Calendar::competitions));
            c.compare(0, std::int32_t(c.r(index)), std::int32_t(c.r(0)));
            if (!(c.cr(0) & 8)) break;
            c.s.step(Release ? 0x10191e60 : 0x10191f18);
            c.set(3, list());
            c.set(3, c.u32(c.r(3) + c.r(offset)));
            if (call.nonnull(3)) {
                c.set(12, c.u32(c.r(3)));
                c.set(4, 1);
                c.set(12, c.u32(c.r(12) + method));
                invoke(Release ? 0x10191e84 : 0x10191f38);
                if constexpr (Release) {
                    c.set(3, list());
                    c.put32(c.r(3) + c.r(offset), c.r(31));
                }
            }
            c.set(offset, c.r(offset) + 4);
            c.set(index, c.r(index) + 1);
        }
        if constexpr (Release) {
            auto& s = c.s;
            c.set(3, list());
            call.service<0x10775170, try_modern_allocator, allocator_entries>(
                0x10191eac, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume,
                s.allocator_observer);
            c.set(0, 0);
            c.put32(c.r(row) + Calendar::list, c.r(0));
            c.put32(c.r(row) + Calendar::competitions, c.r(0));
        }
    }
};
} // namespace lifecycle

inline void create_competitions(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10191cd0, services);
    auto& c = call.cpu;
    lifecycle::Competitions rows{call, c};
    call.save<26>();
    c.set(29, c.toc(slot::table));
    c.set(27, 0);
    c.set(30, c.toc(slot::message));
    c.set(28, 0);
    c.set(31, c.toc(slot::text));
    call.push(0x90);
    do {
        s.step(0x10191cf8);
        if (!rows.create()) return call.finish<26>(0x90, c.r(3));
    } while (rows.more(27, 28));
    call.finish<26>(0x90, 1);
}
inline void release_competitions(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10191e20, services);
    auto& c = call.cpu;
    lifecycle::Competitions rows{call, c};
    call.save<25>();
    c.set(30, c.toc(slot::table));
    c.set({{27, 0}, {28, 0}});
    call.push(0x60);
    do {
        s.step(0x10191e3c);
        c.set(25, c.r(30) + c.r(28));
        rows.visit<true>();
    } while (rows.more(27, 28));
    call.finish<25>(0x60, c.r(3));
}
inline void save_competitions(State& s, SemanticDependencyDispatch* services) {
    Call call(s, 0x10191ee0, services);
    auto& c = call.cpu;
    lifecycle::Competitions rows{call, c};
    call.save<26>();
    c.set(31, c.toc(slot::table));
    c.set({{28, 0}, {29, 0}});
    call.push(0x50);
    do {
        s.step(0x10191efc);
        c.set(26, c.r(31) + c.r(29));
        rows.visit<false>();
    } while (rows.more(28, 29));
    call.finish<26>(0x50, 1);
}
} // namespace cm::aot::key_nation
