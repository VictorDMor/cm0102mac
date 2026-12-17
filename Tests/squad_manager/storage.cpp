#include "fixture.hpp"
#include "support/required_file.hpp"
#include "compat/squad_manager/storage.hpp"

namespace cm::checks::squads {
namespace {
constexpr Word create = 0x104aca50, load = 0x104acba0, save = 0x104accf0;
constexpr Word lookup = 0x1077fee0, localize = 0x10727890, open_member = 0x107475b0, close_member = 0x10747900;
constexpr Word read_member = 0x10747a80, write_member = 0x10747cc0, archive = fixture + 0x808, member = fixture + 0xb01;
constexpr Word strand = cells + 0x80, other = cells + 0xc0;

auto initial(Word entry, Word length = 15) {
    auto s = input(entry);
    guest::Cpu c(*s);
    c.set(4, archive);
    c.put32(toc - 0x46f4, strand);
    c.put32(toc - 0x46f8, other);
    c.put8(strand, length);
    c.put8(other, length);
    for (Word i = 1; i <= length; ++i) {
        c.put8(strand + i, 0x40 + 2 * i);
        c.put8(other + i, 0x41 + 2 * i);
    }
    c.put32(controller, 0xdedeadfe);
    return s;
}

struct Begin {
    unsigned misses = 0, length = 15;
    Word operator()(State& s, Word entry, unsigned n) const {
        guest::Cpu c(s);
        switch (entry) {
        case lookup:
            require(!c.r(3) && !c.r(4) && c.r(5) == c.sp() + 0xa4 && c.r(6) == c.sp() + 0x5c, "Manager lookup");
            require(c.u8(c.r(5)) == 2 * length, "Required file length");
            for (Word i = 0; i < 2 * length; ++i) require(c.u8(c.r(5) + i + 1) == 0x42 + i, "Required file order");
            c.put32(c.sp() + 0x14, toc);
            c.set(2, invalid);
            return n <= 4 * misses ? 0x7700ffff : 0x88000000;
        case localize:
            require(c.r(2) == toc && (c.r(4) == pool || c.r(4) == pool + 10), "Required file localization");
            c.put8(c.r(3), 0x7a);
            break;
        case dialog:
            require(c.r(5) == 1 && c.r(3) == c.sp() + 0x26c && c.r(4) == c.sp() + 0x1a4, "Required file retry");
            break;
        case load:
            require(c.r(3) == controller && c.r(4) == archive && !c.u16(controller), "Constructor load order");
            c.put16(controller, 2001);
            break;
        default:
            throw std::runtime_error("Unexpected constructor dependency");
        }
        return 0;
    }
};
void construct() {
    for (Word length : {0u, 1u, 12u, 15u})
        for (Word file : {0u, archive})
            for (unsigned misses : {0u, 1u, 3u}) {
                auto s = initial(create, length);
                guest::Cpu(*s).set(4, file);
                auto result =
                    suite.compare(*s, owner::construct,
                                  {.reply = Begin{misses, length}, .mutation = true, .repeat_unobserved = true});
                guest::Cpu c(*result);
                require(c.r(3) == controller && c.u16(controller) == (file ? 2001 : 0) &&
                            c.u16(controller + 2) == 0xadfe,
                        "Manager initial year");
            }
    auto s = initial(create);
    for (unsigned i = 1; i <= 6; ++i) suite.compare(*s, owner::construct, {.reply = Begin{1}, .stop_at = i});
    check_handled_lookup(lookup, dialog, Begin{1}, [&](const Reply& reply) {
        suite.compare(*s, owner::construct, {.reply = reply, .mutation = true});
    });
    for (Word slot : {toc - 0x46f4, toc - 0x46f8}) {
        auto bad = clone(*s);
        guest::Cpu(*bad).put32(slot, invalid);
        suite.compare(*bad, owner::construct, {.reply = Begin{}, .fault = true});
    }
    suite.compare(*s, owner::construct, {.reply = Begin{}, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                             if (!e.mutated && at == controller) {
                                                 e.mutated = true;
                                                 guest::Cpu(s).set_cr(0, 2);
                                             }
                                         }});
    suite.report(create, 82, {lookup, localize, dialog, load});
}

enum class Result { transfer, missing, short_item, excess };
struct Year {
    bool write;
    Result result;
    Word value;
    Word operator()(State& s, Word service, unsigned n) const {
        guest::Cpu c(s);
        if (service == open_member) {
            require(n == 1 && c.r(3) == archive && c.r(4) == pool + 0x37 && c.r(5) == write && c.r(6) == 22 &&
                        c.r(7) == 4,
                    "Year archive mode");
            return result == Result::missing ? 0 : member;
        }
        if (service == read_member || service == write_member) {
            require(n == 2 && c.r(3) == c.sp() + 0x38 && c.r(4) == 4 && c.r(5) == 1 && c.r(6) == member &&
                        c.u32(c.sp() + 0x3c) == member,
                    "Year member contract");
            require(service == (write ? write_member : read_member), "Wrong year operation");
            if (write) require(c.u32(c.r(3)) == std::uint16_t(value), "Saved year sign extension");
            const unsigned count = result == Result::short_item ? 3 : 4;
            c.put32(member, value);
            for (unsigned i = 0; i < count; ++i) {
                const auto from = write ? c.r(3) : member;
                const auto to = write ? member : c.r(3);
                c.put8(to + i, c.u8(from + i));
            }
            return result == Result::short_item ? 0 : result == Result::excess ? 2 : 1;
        }
        if (service == close_member) {
            require(n == 3 && c.r(3) == c.sp() + 0x3c && c.u32(c.r(3)) == member && result == Result::transfer,
                    "Unexpected year close");
            require(c.u16(controller) == std::uint16_t(value), "Loaded year must precede close");
            c.put32(c.r(3), 0);
            return 0xfede0000;
        }
        const bool missing = result == Result::missing;
        return alert(s, service, write ? (missing ? 0x68 : 0x6f) : (missing ? 0x43 : 0x4a), missing ? 0x70 : 0x50,
                     missing ? 0x48 : 0x40);
    }
};

void years(bool write) {
    auto fn = write ? owner::write_year : owner::read_year;
    const auto entry = write ? save : load;
    for (auto mode : {Result::transfer, Result::missing, Result::short_item, Result::excess})
        for (Word value : {0u, 2001u, 0x7fffu, 0xffffu, 0xfefeff80u}) {
            auto s = initial(entry);
            if (write) guest::Cpu(*s).put16(controller, value);
            const Year reply{write, mode, value};
            auto out = suite.compare(*s, fn, {.reply = reply, .mutation = true, .repeat_unobserved = true});
            guest::Cpu c(*out);
            const bool ok = mode == Result::transfer;
            require(c.r(3) == ok && c.u8(running) == ok && c.u16(controller + 2) == 0xadfe, "Year result or padding");
            require(c.u16(controller) == ((ok || write) ? std::uint16_t(value) : 0xdede), "Published partial year");
            if (write && ok) require(c.u32(member) == std::uint16_t(value), "Saved year word");
            if (value == 2001 && mode != Result::excess)
                for (unsigned n = 1; n <= (ok ? 3u : mode == Result::missing ? 5u : 6u); ++n)
                    suite.compare(*s, fn, {.reply = reply, .stop_at = n});
        }
    auto s = initial(entry);
    guest::Cpu(*s).set(3, invalid);
    suite.compare(*s, fn, {.reply = Year{write, Result::transfer, 0}, .fault = true, .repeat_unobserved = true});
    const auto change = [](State& s, Effects& e, Word at, unsigned) {
        if (!e.mutated && at == stack - 0xa0 + 0x3c) {
            e.mutated = true;
            guest::Cpu(s).set_cr(0, 2);
        }
    };
    auto live = initial(entry);
    suite.compare(*live, fn, {.reply = Year{write, Result::missing, 0}, .on_write = change});
    suite.report(entry, write ? 81 : 84,
                 {open_member, write ? write_member : read_member, close_member, split, language, format, dialog});
}
} // namespace
void check_storage() {
    construct();
    years(false);
    years(true);
}
} // namespace cm::checks::squads
