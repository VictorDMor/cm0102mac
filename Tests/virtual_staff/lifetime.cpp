#include "fixture.hpp"
#include "support/required_file.hpp"
#include "compat/virtual_staff/lifetime.hpp"

namespace cm::checks::virtuals {
namespace {
constexpr Word odd = cells + 0x100, even = cells + 0x140, manager = fixture + 0x1800;
constexpr Word lookup = 0x1077fee0, localize = 0x10727890, popup = 0x10769b60, zero = 0x10778300;
constexpr Word create = 0x1042fe10, dispose = 0x10430030;

auto startup(Word length) {
    auto s = input(create);
    guest::Cpu c(*s);
    c.set(3, manager);
    c.put32(toc - 0x4ab0, cells);
    c.put32(toc - 0x4aa8, odd);
    c.put32(toc - 0x4aac, even);
    c.put8(odd, length);
    c.put8(even, length);
    for (Word i = 1; i <= length; ++i) {
        c.put8(odd + i, 2 * i + 0x40);
        c.put8(even + i, 2 * i + 0x41);
    }
    for (Word i = 0; i < 0x70; i += 4) c.put32(manager + i, 0xadadadad);
    return s;
}
struct Start {
    unsigned misses, length;
    Word operator()(State& s, Word service, unsigned n) const {
        guest::Cpu c(s);
        switch (service) {
        case 0x10738c00:
            require(n == 1 && c.r(3) == manager + 0x5c, "Initialize match list");
            c.put32(c.r(3) + 4, 0);
            break;
        case lookup:
            require(!c.r(3) && !c.r(4) && c.r(5) == c.sp() + 0xa4 && c.r(6) == c.sp() + 0x5c,
                    "Virtual staff file request");
            if (length <= 15) {
                require(c.u8(c.r(5)) == length * 2, "Virtual staff file length");
                for (Word i = 0; i < length * 2; ++i)
                    require(c.u8(c.r(5) + 1 + i) == 0x42 + i, "Virtual staff file order");
            }
            c.put32(c.sp() + 0x14, toc);
            c.set(2, 0xfefefefe);
            c.put32(c.r(6), 0x8899aabb);
            return n < 2 + 4 * misses ? 0x5800ffffu : 0x65000000u;
        case localize:
            require(c.r(2) == toc, "Missing file TOC restore");
            c.put8(c.r(3), 0);
            break;
        case popup:
            require(c.r(5) == 1, "Virtual staff retry");
            break;
        case zero:
            require(!c.r(4) && c.r(5) == 0x44, "Reservation length");
            for (Word i = 0; i < c.r(5); i += 4) c.put32(c.r(3) + i, 0);
            break;
        default:
            throw std::runtime_error("Unexpected startup service");
        }
        return c.r(3);
    }
};

void creation() {
    for (unsigned n : {0u, 1u, 14u, 15u, 16u}) {
        auto s = startup(n);
        for (unsigned misses : {0u, 1u, 2u}) {
            const auto r = suite.compare(
                *s, owner::construct, {.reply = Start{misses, n}, .mutation = misses == 1, .repeat_unobserved = true});
            guest::Cpu c(*r);
            require(c.r(3) == manager && c.u8(manager + 23) == 4 && c.u32(manager + 0x18) == 0 &&
                        !c.u32(manager + 0x58) && c.u32(manager + 0x5c) == 0xadadadad && !c.u32(manager + 0x60),
                    "Manager initialization");
        }
    }
    auto s = startup(15);
    for (unsigned n = 1; n <= 7; ++n) suite.compare(*s, owner::construct, {.reply = Start{1, 15}, .stop_at = n});
    suite.compare(*s, owner::construct,
                  {.reply = Start{0, 15}, .on_write = [](State& st, Effects& e, Word at, unsigned) {
                       if (!e.mutated && at == manager + 9) {
                           e.mutated = true;
                           guest::Cpu c(st);
                           c.put32(c.sp() + 0x368, manager + 0x100);
                       }
                   }});
    suite.compare(*s, owner::construct, {.reply = Start{0, 16}, .change = [](State& st, Effects& e, Word at, unsigned) {
                                             if (!e.mutated && at == stack - 0x350 + 0x49) {
                                                 e.mutated = true;
                                                 guest::Cpu(st).put8(at, 0);
                                             }
                                         }});
    auto stale = startup(16);
    stale->memory.copy_in(stack - 0x350 + 0x59, {0x53, 0x14, 0x89, 0x55, 0x46, 0, 0, 0});
    suite.compare(*stale, owner::construct, {.reply = Start{1, 16}, .repeat_unobserved = true});
    for (Word slot : {0x4aa8u, 0x4aacu}) {
        auto bad = clone(*s);
        guest::Cpu(*bad).put32(toc - slot, invalid);
        suite.compare(*bad, owner::construct, {.reply = Start{0, 16}, .fault = true});
    }
    // The list constructor can resume in another copy of the frame.
    auto moved = suite.compare(*s, owner::construct, {.reply = [](State& st, Word service, unsigned n) {
        const auto value = Start{0, 15}(st, service, n);
        if (n == 1) redirect_manager(st, manager + 0x100);
        if (service == zero) guest::Cpu(st).set(1, stack - 0x350);
        return value;
    }});
    require(guest::Cpu(*moved).r(3) == manager && guest::Cpu(*moved).u8(manager) == 0xad &&
                guest::Cpu(*moved).u8(manager + 0x100) == 4,
            "Constructor lost live frame");
    check_handled_lookup(lookup, popup, Start{1, 15},
                         [&](const Reply& reply) { suite.compare(*s, owner::construct, {.reply = reply}); });
    auto unterminated = startup(16);
    check_unterminated_lookup(*unterminated, [](State& state) {
        return suite.compare(state, owner::construct, {.reply = Start{0, 16}, .fault = true});
    });
    suite.report(create, 135, {0x10738c00, lookup, localize, popup, zero});
}

void deletion() {
    auto s = input(dispose);
    const auto release = [](State& st, Word t, unsigned n) -> Word {
        guest::Cpu c(st);
        if (t == 0x10738c20)
            require(n == 1 && c.r(3) == manager + 0x5c && c.r(4) == UINT32_MAX, "Match list teardown");
        else
            require(n == 2 && t == 0x107735a0 && c.r(3) == manager, "Delete manager");
        return 0x75974515;
    };
    guest::Cpu c(*s);
    for (Word object : {0u, manager})
        for (Word flag : {0u, 0x10001u, 0x7fffu, 0x8000u, 0xffffu, 0x1fffeu}) {
            c.set({{3, object}, {4, flag}});
            auto r = suite.compare(*s, owner::destroy,
                                   {.reply = release, .mutation = flag == 0x10001, .repeat_unobserved = true});
            require(guest::Cpu(*r).r(3) == object, "Destructor returned wrong manager");
        }
    c.set({{3, manager}, {4, 1}});
    suite.compare(*s, owner::destroy, {.reply = release, .on_write = mark_empty});
    for (unsigned i = 1; i <= 2; ++i) suite.compare(*s, owner::destroy, {.reply = release, .stop_at = i});
    c.set(1, stack - 0x5000 + 32);
    suite.compare(*s, owner::destroy, {.fault = true});
    suite.report(dispose, 22, {0x10738c20, 0x107735a0});
}
} // namespace
void check_lifetime() {
    creation();
    deletion();
}
} // namespace cm::checks::virtuals
