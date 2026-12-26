#pragma once
#include "call.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::officials_manager::save {
struct Member {
    Call& call;
    guest::Cpu& c;
    explicit Member(Call& owner) : call(owner), c(owner.cpu) {}

    Word handle() const { return c.sp() + 0x38; }
    void invoke(Word target, Word back) const {
        const auto& d = zipdir_diagnostics(static_cast<const State&>(c.s));
        call.member<try_modern_zipdir>(target, back, d.resume == target, d.observer);
    }
    bool open(Word pool, bool writing) const {
        c.set({{3, c.r(4)}, {4, pool + 0x37}, {5, writing}, {6, 22}, {7, 4}});
        invoke(0x107475b0, writing ? 0x102d1270 : 0x102d0ea4);
        if (writing) {
            c.set(6, c.r(3));
            call.record(c.r(6));
        } else c.compare_logical(0, c.r(3), 0);
        c.put32(handle(), c.r(3));
        return !(c.cr(0) & 2);
    }
    void close(Word back) const {
        c.set(3, handle());
        invoke(0x10747900, back);
    }

    static constexpr Word read_member = 0x10747a80, write_member = 0x10747cc0;
    bool scalar(Word service, Word back) const {
        invoke(service, back);
        c.compare(0, Signed(c.r(3)), 1);
        return c.r(3) == 1;
    }
    // ZIPDIR reports complete elements. Resolve the count cell on
    // return, even if the child resumed on a different guest frame.
    bool transfer(Word service, Word back, auto count_cell) const {
        invoke(service, back);
        c.set(0, c.u32(count_cell()));
        c.compare(0, Signed(c.r(0)), Signed(c.r(3)));
        return c.r(0) == c.r(3);
    }
};
} // namespace cm::aot::officials_manager::save
