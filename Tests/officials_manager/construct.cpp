#include "fixture.hpp"
#include "compat/officials_manager/construct.hpp"
#include "support/required_file.hpp"

namespace cm::checks::officials_manager {
namespace {
constexpr Word strand = fixture + 0x6a10, partner = fixture + 0x6a40;
constexpr Word lookup = 0x1077fee0, localize = 0x10727890;
auto initial(Word file = 0, Word length = 15) {
    auto s = input(0x102d0a50, object, file);
    guest::Cpu c(*s);
    c.put32(toc - 0x50c4, strand);
    c.put32(toc - 0x50c8, partner);
    c.put8(strand, length);
    c.put8(partner, length);
    for (Word i = 1; i <= length; ++i) {
        c.put8(strand + i, 0x40 + 2 * i);
        c.put8(partner + i, 0x41 + 2 * i);
    }
    constexpr int ratings[]{-128, 5, 6, 12, 13, 18, 19, 127};
    c.put32(count, std::size(ratings));
    for (Word i = 0; i < std::size(ratings); ++i) {
        c.put8(official + 44 * i + 37, ratings[i]);
        for (Word f = 0; f < 20; f += 4) c.put32(records + 20 * i + f, 0x12121212);
    }
    return s;
}

struct Begin {
    Word length = 15;
    bool retry = false;
    Word loaded = 0;
    Word buffer = records;
    Word operator()(State& s, Word target, unsigned n) const {
        guest::Cpu c(s);
        switch (target) {
        case lookup:
            require(c.r(5) == c.sp() + 0xa4 && c.r(6) == c.sp() + 0x5c && !c.r(3) && !c.r(4), "File arguments");
            require(c.u8(c.r(5)) == length * 2, "Name length");
            for (Word i = 0; i < length * 2; ++i)
                require(c.u8(c.r(5) + 1 + i) == 0x42 + i, "Interleaved name");
            c.put32(c.sp() + 20, toc);
            c.set(2, 0x87654321);
            return retry && n == 1 ? 0xffff : 0x10000;
        case localize:
            require(c.r(2) == toc && (c.r(4) == pool || c.r(4) == pool + 10), "Localized retry");
            c.put32(c.r(3), c.r(4));
            break;
        case dialog:
            require(c.r(3) == c.sp() + 0x26c && c.r(4) == c.sp() + 0x1a4 && c.r(5) == 1, "Retry dialog");
            break;
        case 0x102d0e60:
            require(c.r(3) == object && c.r(4) == archive, "Read archive");
            return loaded;
        case 0x102d1600:
            require(c.r(3) == object, "Rebuild grades");
            c.put32(object + 12, groups + 260);
            break;
        case allocation:
            require(c.r(3) == c.u32(count) * 20, "Grade storage size");
            return buffer;
        default:
            throw std::runtime_error("Unexpected initialization dependency");
        }
        return 0;
    }
};
} // namespace

void check_construct() {
    const auto run = owner::construct;
    for (Word file : {0u, archive}) {
        for (Word length : {0u, 1u, 15u}) {
            const auto out = check_variants(*initial(file, length), run, Begin{length, true, 0x100});
            require(guest::Cpu(*out).u8(records + 16) == (file ? 0x12 : 0xff), "Initial grade sentinel");
        }
    }
    check_variants(*initial(archive), run, Begin{.loaded = 0x80});
    check_handled_lookup<25>(lookup, dialog, Begin{.retry = true}, [&](const Reply& reply) {
        check_variants(*initial(), run, reply);
    });
    auto s = initial();
    suite.compare(*s, run, {.reply = Begin{}, .on_write = replace(records, count, 2)});
    suite.compare(*s, run, {.reply = Begin{}, .on_write = replace(records + 4, object, output)});
    suite.compare(*s, run, {.reply = Begin{.buffer = 0}, .fault = true});
    guest::Cpu(*s).put32(count, 0);
    check_variants(*s, run, Begin{.buffer = 0});
    auto full = initial(0, 16);
    check_unterminated_lookup<0x360>(*full, [&](State& state) {
        return suite.compare(state, run, {.reply = Begin{16}, .fault = true});
    });
    guest::Cpu(*s).put32(toc - 0x50c4, invalid);
    suite.compare(*s, run, {.fault = true});
}
} // namespace cm::checks::officials_manager
