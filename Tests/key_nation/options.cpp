#include "fixture.hpp"
#include "compat/key_nation/options.hpp"
namespace cm::checks::nations {
void check_options() {
    auto s = input(0x10192d60);
    guest::Cpu c(*s);
    constexpr Word buffer = fixture + 0x21d0;
    constexpr int ids[]{-0x7a10, -0x7af4, -0x7a14, -0x79fc, -0x7a18, -0x7514};
    constexpr Word formats[]{0x2b, 0x63, 0x76, 0x87, 0x87, 0x99};
    for (unsigned i = 0; i < 6; ++i) {
        c.put32(toc + ids[i], cells + 4 * i);
        c.put32(cells + 4 * i, i + 1);
    }
    c.set({{3, 0}, {4, buffer}, {5, 1}});
    suite.compare(*s, owner::lower_divisions, {.mutation = true});
    c.set(3, nation);
    for (unsigned i = 0; i <= 6; ++i) {
        c.put32(nation + 0x68, i + 1);
        c.set({{4, 0}, {5, 0}});
        auto answer = suite.compare(*s, owner::lower_divisions, {.mutation = true, .repeat_unobserved = true});
        require(answer->r<4>(12) == (i < 6), "Lower divisions query");
        c.set({{4, buffer}, {5, 20}});
        const auto reply = [=](State& s, Word t, unsigned) {
            guest::Cpu c(s);
            require(i < 6 && t == 0x10727890 && c.r(3) == buffer && c.r(4) == pool + formats[i] &&
                        c.r(5) == (i ? cells : pool + 0x62),
                    "Lower divisions label");
            c.put32(buffer, i + 1);
            return 0u;
        };
        auto out =
            suite.compare(*s, owner::lower_divisions, {.reply = reply, .mutation = true, .repeat_unobserved = true});
        require(out->r<4>(12) == (i < 6) && out->memory.read<4>(buffer) == (i < 6 ? i + 1 : 0),
                "Lower divisions label result");
        if (i < 6) suite.compare(*s, owner::lower_divisions, {.reply = reply, .stop_at = 1});
    }
    for (auto size : {19u, UINT32_MAX})
        for (unsigned stop = 0; stop <= 4; ++stop) {
            c.set(5, size);
            suite.compare(*s, owner::lower_divisions,
                          {.reply = [](State& s, Word t, unsigned) { return alert(s, t, 0x496); }, .stop_at = stop});
        }
    c.set(4, 0);
    auto out = suite.compare(*s, owner::lower_divisions, {.change = replace_at(cells + 4, cells + 20, 7)});
    require(out->r<4>(12) == 1, "Live nation ID");
    c.put32(toc + ids[5], invalid);
    suite.compare(*s, owner::lower_divisions, {.fault = true});
}
} // namespace cm::checks::nations
