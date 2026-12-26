#pragma once
#include "archive.hpp"
#include "stdlib_core_adapter.hpp"

namespace cm::aot::officials_manager {
namespace save {
class Reader : public Member {
    enum class Rows { officials, nations };
    Word count(Rows rows = Rows::officials) const {
        return c.sp() + (rows == Rows::officials ? 0x40 : 0x3c);
    }
    bool read_rows(Word back, Rows rows = Rows::officials) const {
        return transfer(read_member, back, [&] { return count(rows); });
    }
    Manager manager() const { return {c.r(28)}; }
    void failure(Word close_at = 0) const {
        if (close_at) close(close_at);
        call.finish<26>(0x90, 0);
    }
    void expand_record(Word index) const {
        const Word from = c.r(29) + 16 * index, offset = Record::bytes * index;
        c.set(26, from);
        c.set(6, c.u32(manager().grades()));
        c.set(0, c.u32(from));
        c.set({{12, offset + 4}, {11, offset + 10}, {10, offset + 12}});
        c.put32(c.r(6) + offset, c.r(0));
        c.set({{9, offset + 14}, {8, offset + 15}, {6, offset + 8}});
        c.set_f(0, c.f32(from + 4));
        c.set(0, offset + 16);
        c.set(27, c.u32(manager().grades()));
        c.set({{7, ~Word{}}, {3, 16 * (index + 1)}, {4, offset + Record::bytes}});
        c.put_f32(c.r(27) + c.r(12), float(c.f(0)));
        c.set(5, index + 1);

        // Field order matters if an observer replaces the output array.
        const auto copy = [&](Word field, unsigned value, unsigned base) {
            const bool half = field < 14;
            c.set(value, half ? c.i16(from + field) : c.u8(from + field));
            c.set(base, c.u32(manager().grades()));
            const Word to = c.r(base) + offset + field;
            if (half) c.put16(to, c.r(value));
            else c.put8(to, c.r(value));
        };
        copy(10, 27, 12);
        copy(12, 12, 11);
        copy(14, 11, 10);
        copy(15, 10, 9);
        copy(8, 9, 8);
        c.set(6, c.u32(manager().grades()));
        c.put8(c.r(6) + offset + 16, 0xff);
    }

    // Legacy archives contain 16 bytes per official. A short read or a
    // failed second allocation leaves the original scratch block live.
    Word legacy_grades() const {
        c.set(0, c.u32(count()));
        c.set(3, c.r(0) * 16);
        call.heap<0x10775130>(0x102d0f30);
        c.set(29, c.r(3));
        call.record(c.r(29));
        if (!c.r(29)) return 0x102d0f40;
        c.set(5, c.u32(count()));
        c.set(4, 16);
        c.set(6, c.u32(handle()));
        if (!read_rows(0x102d0f58)) return 0x102d0f6c;
        c.set(3, c.r(0) * Record::bytes);
        call.heap<0x10775130>(0x102d0f7c);
        c.put32(manager().grades(), c.r(3));
        c.set(0, c.u32(manager().grades()));
        if (!call.present(c.r(0))) return 0x102d0f94;

        c.set({{3, 0}, {5, 0}, {4, 0}});
        for (Word i = 0;; ++i) {
            c.set(0, c.u32(count()));
            c.compare(0, Signed(i), Signed(c.r(0)));
            if (Signed(i) >= Signed(c.r(0))) break;
            expand_record(i);
        }
        c.set(3, c.r(29));
        call.heap<0x10775170>(0x102d104c);
        return 0;
    }
    bool rows(Rows table, Word allocate_at, Word read_at) const {
        const bool officials = table == Rows::officials;
        const Word bytes = officials ? Record::bytes : Group::bytes;
        const auto field = [&] { return officials ? manager().grades() : manager().groups(); };
        c.set(0, c.u32(count(table)));
        c.set(3, c.r(0) * bytes);
        call.heap<0x10775130>(allocate_at);
        c.put32(field(), c.r(3));
        c.set(4, bytes);
        c.set(3, c.u32(field()));
        c.set(5, c.u32(count(table)));
        c.set(6, c.u32(handle()));
        return read_rows(read_at, table);
    }

    void allocate_duties() const {
        c.set(3, c.u32(manager().count()));
        c.set(4, 1);
        call.heap<0x10775200>(0x102d1108);
        c.put32(manager().duties(), c.r(3));
        c.set(0, c.u32(manager().duties()));
        if (call.present(c.r(0))) return;
        call.fatal<31, 30>({293, 0x4c, 0x44, 0x102d1130});
    }

public:
    using Member::Member;
    void run() const {
        if ((c.cr(0) & 2) || !open(c.r(31), false)) return failure();
        c.set({{6, c.r(3)}, {3, count()}, {4, 4}, {5, 1}});
        if (!scalar(read_member, 0x102d0ecc)) return failure(0x102d0edc);
        c.set(0, c.u32(count()));
        c.put32(manager().count(), c.r(0));
        c.set(0, c.u32(count()));
        c.compare(0, Signed(c.r(0)), 0);
        if (!c.r(0)) return failure(0x102d0f00);
        c.set(3, c.toc(-0x7b74));
        c.set(3, c.u32(c.r(3)));
        call.owned<try_modern_stdlib_core>(0x10775550, 0x102d0f14);
        constexpr Word first_current = 254019;
        c.set({{4, 0x40000}, {0, first_current}});
        c.compare(0, Signed(c.r(3)), first_current);
        if (Signed(c.r(3)) < Signed(first_current)) {
            if (const Word error = legacy_grades()) return failure(error);
        } else if (!rows(Rows::officials, 0x102d105c, 0x102d1074)) {
            return failure(0x102d1088);
        }
        c.set(6, c.u32(handle()));
        c.set({{3, count(Rows::nations)}, {4, 4}, {5, 1}});
        if (!scalar(read_member, 0x102d10a4)) return failure(0x102d10b4);
        if (!rows(Rows::nations, 0x102d10c8, 0x102d10e0))
            return failure(0x102d10f4);
        allocate_duties();
        c.set(3, c.u32(manager().duties()));
        c.set(4, 1);
        c.set(5, c.u32(count()));
        c.set(6, c.u32(handle()));
        if (!read_rows(0x102d1188)) return failure(0x102d119c);
        close(0x102d11ac);
        call.finish<26>(0x90, 1);
    }
};
} // namespace save

inline void read_records(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::read_records, dispatch);
    auto& c = call.cpu;
    call.save<26>();
    c.compare_logical(0, c.r(4), 0);
    c.set(30, c.toc(slot::message));
    c.set(31, c.toc(slot::source));
    c.set(28, c.r(3));
    call.push(0x90);
    save::Reader(call).run();
}
} // namespace cm::aot::officials_manager
