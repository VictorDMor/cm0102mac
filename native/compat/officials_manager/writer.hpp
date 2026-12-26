#pragma once
#include "archive.hpp"

namespace cm::aot::officials_manager {
namespace save {
class Writer : public Member {
    bool write_rows(Word back, unsigned count_register) const {
        return transfer(write_member, back, [&] { return c.r(count_register); });
    }
    void finish(bool success) const { call.finish<26>(0x1a0, success); }

    void error(compat::AlertSite site, Word close_at = 0) const {
        call.alert<29, 31>(site);
        c.set({{0, 0}, {3, close_at ? handle() : 0}});
        c.put8(c.r(30), 0);
        if (close_at) invoke(0x10747900, close_at);
        finish(false);
    }

public:
    using Member::Member;
    void run() const {
        if (c.cr(0) & 2) return error({322, 0x15c, 0x74, 0x102d1218});
        if (!open(c.r(29), true)) return error({330, 0x13c, 0x6c, 0x102d1294});

        c.set({{3, c.r(28)}, {4, 4}, {5, 1}});
        if (!scalar(write_member, 0x102d12e4)) return error({336, 0x11c, 0x64, 0x102d1304}, 0x102d1344);
        c.set(5, c.u32(c.r(28)));
        c.compare(0, Signed(c.r(5)), 0);
        if (!c.r(5)) return error({342, 0xfc, 0x5c, 0x102d1370}, 0x102d13b0);
        c.set(3, c.u32(Manager{c.r(26)}.grades()));
        c.set(4, Record::bytes);
        c.set(6, c.u32(handle()));
        if (!write_rows(0x102d13c8, 28)) return error({348, 0xdc, 0x54, 0x102d13ec}, 0x102d142c);

        c.set(6, c.u32(handle()));
        c.set({{3, c.r(27)}, {4, 4}, {5, 1}});
        if (!scalar(write_member, 0x102d1448)) return error({356, 0xbc, 0x4c, 0x102d1468}, 0x102d14a8);
        c.set(3, c.u32(Manager{c.r(26)}.groups()));
        c.set(4, Group::bytes);
        c.set(5, c.u32(c.r(27)));
        c.set(6, c.u32(handle()));
        if (!write_rows(0x102d14c4, 27)) return error({364, 0x9c, 0x44, 0x102d14e8}, 0x102d1528);

        c.set(3, c.u32(Manager{c.r(26)}.duties()));
        c.set(4, 1);
        c.set(5, c.u32(c.r(28)));
        c.set(6, c.u32(handle()));
        if (!write_rows(0x102d1544, 28)) return error({372, 0x7c, 0x3c, 0x102d1568}, 0x102d15a8);
        close(0x102d15b8);
        finish(true);
    }
};
} // namespace save

inline void write_records(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::write_records, dispatch);
    auto& c = call.cpu;
    call.save<26>();
    c.compare_logical(0, c.r(4), 0);
    c.set(27, c.toc(slot::nations));
    c.set(30, c.toc(slot::running));
    c.set(26, c.r(3));
    c.set(31, c.toc(slot::message));
    c.set(28, c.toc(slot::count));
    c.set(29, c.toc(slot::source));
    call.push(0x1a0);
    save::Writer(call).run();
}
} // namespace cm::aot::officials_manager
