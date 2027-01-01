#pragma once
#include "records.hpp"
#include "allocator_adapter.hpp"
#include "compat/runtime/required_file.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "date_adapter.hpp"
#include "memory_primitives_adapter.hpp"
#include "utils_adapter.hpp"

namespace cm::aot::staff_records {
struct Lifetime : Method {
    using Method::Method;
    template<Word Entry> void heap(Word back) {
        auto& s = c.s;
        service<Entry, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
    }
    template<Word Entry> void storage(Word back) {
        auto& s = c.s;
        service<Entry, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
    }
    void file(bool clubs) {
        const Word back = clubs ? 0x10381294 : 0x10381264;
        c.set(3, 8);
        storage<0x10773520>(back);
        c.set(20, c.r(3));
        record(c.r(20));
        if (c.r(20)) {
            c.set({{3, c.r(28) + 0x37}, {4, c.r(28) + (clubs ? 0x52 : 0x40)}});
            owned<try_modern_utils>(0x10746280, back + 20);
            c.set({{4, c.r(3)}, {3, c.r(20)}, {5, clubs ? 52u : 56u}});
            owned<try_modern_file_llist>(0x10748bb0, back + 36);
        }
        c.put32(records.stream(clubs), c.r(20));
    }
    bool allocated(Word address, compat::AlertSite site) {
        c.put32(address, c.r(3));
        c.set(0, c.u32(address));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) return true;
        alert(28, 26, site);
        c.set({{0, 0}, {3, records.address}});
        c.put8(c.r(25), 0);
        return false;
    }
    bool allocate() {
        c.set({{0, 0}, {3, 8}});
        c.put16(records.address + Records::year, 0);
        c.put16(records.address + Records::month, 0);
        file(false);
        file(true);
        c.set(4, Records::stride);
        c.set(3, c.u32(c.r(27)) + Records::slots);
        heap<0x10775200>(0x103812cc);
        if (!allocated(records.address + Records::totals, {0x87, 0xa8, 0x50, 0x103812f4})) return false;
        c.set(0, c.u32(c.r(24)));
        c.set(3, c.r(0) * 8);
        heap<0x10775130>(0x10381340);
        if (!allocated(records.index(false), {0x8f, 0x88, 0x48, 0x10381368})) return false;
        c.set(0, c.u32(c.r(23)));
        c.set(3, c.r(0) * 8);
        heap<0x10775130>(0x103813b4);
        return allocated(records.index(true), {0x97, 0x68, 0x40, 0x103813dc});
    }
    void appointment(bool national) {
        c.set(0, Word(c.i8(c.r(7) + (national ? 96 : 98))));
        c.compare(0, Int(c.r(0)), 5);
        if (c.r(0) != 5) {
            c.compare(0, Int(c.r(0)), 12);
            if (c.r(0) != 12) return;
        }
        c.set(0, c.u32(c.r(7) + (national ? 32 : 36)));
        c.compare_logical(0, c.r(0), 0);
        if (!c.r(0)) return;
        c.set(3, c.u32(c.r(7) + 28));
        c.compare_logical(0, c.r(3), 0);
        if (!c.r(3)) return;
        c.set(3, c.u32(c.r(3)));
        c.set(0, 1);
        c.set(5, c.u32(records.address + Records::totals));
        c.set(4, c.r(3) * Records::stride);
        c.set(3, c.u32(c.r(7)));
        c.set(4, c.r(5) + c.r(4));
        c.put32(c.r(4) + 140, c.r(3));
        c.put8(c.r(4) + (national ? 189 : 188), 1);
    }
    void clearIndex(bool club) {
        if (club) {
            c.set(0, c.u32(c.r(23)));
            c.set(4, Word(-1));
        }
        c.set(3, c.u32(records.index(club)));
        c.set(5, c.r(0) * 8);
        if (!club) c.set(4, Word(-1));
        auto& s = c.s;
        service<0x10778300, try_modern_memory_primitives, memory_primitives_entries>(
            club ? 0x10381568 : 0x10381554, s.memory_primitives_original, s.memory_primitives_entry_original,
            s.memory_primitives_original_resume, s.memory_primitives_observer);
    }
    void fresh() {
        c.set(6, c.u32(records.address + Records::totals));
        c.set({{5, 0}, {4, Word(-1)}});
        for (;;) {
            c.set(3, c.u32(c.r(27)));
            c.set(0, c.r(3) + Records::slots);
            c.compare(0, Int(c.r(5)), Int(c.r(0)));
            if (Int(c.r(5)) >= Int(c.r(0))) break;
            c.put32(c.r(6) + 140, c.r(4));
            c.set(5, c.r(5) + 1);
            for (Word field : {204, 208, 80, 100, 120}) c.put32(c.r(6) + field, c.r(4));
            c.set(6, c.r(6) + Records::stride);
        }
        c.set(3, c.toc(-0x7be0));
        c.set(6, 0);
        c.set(7, c.u32(c.r(3)));
        for (;;) {
            c.set(0, c.u32(c.r(24)));
            c.compare(0, Int(c.r(6)), Int(c.r(0)));
            if (Int(c.r(6)) >= Int(c.r(0))) break;
            appointment(false);
            appointment(true);
            c.set(6, c.r(6) + 1);
            c.set(7, c.r(7) + 112);
        }
        clearIndex(false);
        clearIndex(true);
    }

    void construct() {
        save<20>();
        c.set(21, c.r(4));
        c.set(23, c.toc(-0x7b50));
        c.set(24, c.toc(-0x7be4));
        c.set(31, records.address);
        c.set(25, c.toc(-0x7bac));
        c.set(4, 13);
        c.set(26, c.toc(-0x7ba8));
        c.set(5, 11);
        c.set(27, c.toc(-0x79f4));
        c.set(6, 1975);
        c.set(28, c.toc(-0x4d94));
        c.set(7, Word(-1));
        c.set(29, c.toc(-0x4d90));
        c.set(30, c.toc(-0x4d8c));
        push(0x3f0);
        c.set(3, c.sp() + 0x38);
        owned<try_modern_date>(0x107156f0, 0x10381160);
        constexpr compat::RequiredFileLayout paths{30, 29, 28, 0xc8, 0x58, 0x124};
        while (!compat::required_file<20, 22, paths>(*this, 0x10381208)) c.s.step(0x10381160);
        if (allocate()) {
            c.compare_logical(0, c.r(21), 0);
            if (c.r(21)) {
                c.set({{3, records.address}, {4, c.r(21)}});
                owned<try_modern_staff_records>(0x10388e80, 0x10381430);
                c.set(0, Word(std::int8_t(c.r(3))));
                record(c.r(0));
                if (c.r(0)) return finish<20>(0x3f0, records.address);
            }
            fresh();
        }
        finish<20>(0x3f0, records.address);
    }
    void destroy() {
        save<32>();
        spill(31);
        c.set(31, c.r(4));
        spill(30);
        c.set(30, records.address);
        record(records.address);
        push(0x40);
        if (records.address) {
            for (Word i : {0, 4, 8, 12, 16}) {
                c.set(3, c.u32(records.address + i));
                c.compare_logical(0, c.r(3), 0);
                if (!c.r(3)) continue;
                if (i < 8) {
                    c.set(4, 1);
                    owned<try_modern_file_llist>(0x10748c80, i ? 0x103815c8 : 0x103815b4);
                } else heap<0x10775170>(0x103815d8 + (i - 8) * 4);
            }
            c.set(0, Word(std::int16_t(c.r(31))));
            record(c.r(0));
            if (Int(c.r(0)) > 0) {
                c.set(3, records.address);
                storage<0x107735a0>(0x10381608);
            }
        }
        restore<30>(0x40, records.address);
    }
};
inline void construct(State& s, Port* p) { Lifetime(s, 0x10381110, p).construct(); }
inline void destroy(State& s, Port* p) { Lifetime(s, 0x10381580, p).destroy(); }
} // namespace cm::aot::staff_records
