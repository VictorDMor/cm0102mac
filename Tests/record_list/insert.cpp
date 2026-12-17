#include "fixture.hpp"
#include "compat/record_list/append.hpp"

namespace cm::checks::lists {
namespace {
Reply storage(Word address, Word payload = data(8)) {
    return [=](State& s, Word target, unsigned index) -> Word {
        guest::Cpu c(s);
        if (index == 1) {
            require(target == allocate && c.r(3) == 16, "Node allocation size");
            return address;
        }
        require(index == 2 && target == construct && c.r(3) == address && c.r(4) == value, "Node constructor");
        c.put32(address, payload);
        c.put16(address + 4, c.r(5));
        c.put32(address + 8, 0);
        c.put32(address + 12, 0);
        return address ^ 1; // The allocated address, not the constructor result, must be linked.
    };
}

void insertions() {
    auto initial = input(append);
    guest::Cpu c(*initial);
    for (Word n : {0u, 1u, 3u, 0x7fffu, 0x8000u, 0xffffu}) {
        for (Word length : {0u, 1u, 0x7fffu, 0xffff8000u, 0xfffeu, 0x43210006u}) {
            for (Word address : {0u, fresh}) {
                chain(c, list, 0, n ? 2 : 0, node(0));
                c.set(5, length);
                c.put16(list, n);
                c.put32(list + 4, n ? node(0) : invalid);
                c.put32(node(1) + 8, invalid);
                for (Word payload : {0u, data(8)}) {
                    const auto reply = storage(address, payload);
                    auto result = suite.compare(*initial, owner::append,
                                                {.reply = reply, .mutation = !address, .repeat_unobserved = true});
                    guest::Cpu a(*result);
                    require(a.r(3) == (address ? payload : 0) && a.u16(list) == std::uint16_t(n + bool(address)) &&
                                a.u16(list + 2) == 0xbefe && a.u32(list + 12) == node(0),
                            "Append result, count or cursor");
                    require(a.u32(n ? node(1) + 8 : list + 4) == address, "Published node");
                    if (address)
                        require(a.u32(list + 8) == address && a.u32(address + 12) == (n ? node(1) : 0) &&
                                    a.u16(address + 4) == std::uint16_t(length),
                                "Tail links or record length");
                    if (length == 1 && payload) stop_calls(*initial, owner::append, reply, address ? 2 : 1);
                }
            }
        }
    }
}

void live_insertions() {
    auto initial = input(append);
    guest::Cpu c(*initial);
    for (unsigned n : {0u, 1u}) {
        chain(c, list, 0, n);
        const auto link = n ? node(0) + 8 : list + 4;
        suite.compare(*initial, owner::append,
                      {.reply = storage(fresh), .on_write = [=](State& s, Effects& e, Word at, unsigned) {
                           if (at != link || e.mutated) return;
                           e.mutated = true;
                           guest::Cpu(s).put32(link, 0);
                       }});
        suite.compare(*initial, owner::append,
                      {.reply = storage(0), .on_write = [=](State& s, Effects& e, Word at, unsigned) {
                           if (at != link || e.mutated) return;
                           e.mutated = true;
                           guest::Cpu(s).put32(link, fresh);
                       }});
        suite.compare(*initial, owner::append,
                      {.reply = storage(fresh), .on_write = [](State& s, Effects& e, Word at, unsigned) {
                           if (at != list + 8 || e.mutated) return;
                           e.mutated = true;
                           guest::Cpu(s).put16(list, 0x7fff);
                       }});
        suite.compare(*initial, owner::append, {.reply = storage(node(0)), .repeat_unobserved = true});
    }
    // The new tail aliases the old successor's reverse link.
    chain(c, list, 0, 1);
    suite.compare(*initial, owner::append, {.reply = storage(node(0) - 4), .repeat_unobserved = true});
}

void insert_faults() {
    frame_faults(append, owner::append);
    auto initial = input(append);
    guest::Cpu c(*initial);
    for (Word base : {invalid, fixture + 0x1ffc, fixture + 0x1ff8}) {
        c.set(3, base);
        suite.compare(*initial, owner::append, {.reply = storage(fresh), .fault = true, .repeat_unobserved = true});
    }
    c.set(3, list);
    chain(c, list, 0, 2);
    c.put32(list + 8, invalid);
    suite.compare(*initial, owner::append, {.reply = storage(fresh), .fault = true, .repeat_unobserved = true});
    chain(c, list, 0, 2);
    suite.compare(*initial, owner::append, {.reply = storage(invalid), .fault = true});
    for (auto n : {0u, 2u}) {
        chain(c, list, 0, n);
        suite.compare(*initial, owner::append,
                      {.reply = storage(fresh), .fault = true, .on_write = [](State& s, Effects& e, Word at, unsigned) {
                           if (at != list || e.mutated) return;
                           e.mutated = true;
                           guest::Cpu(s).put32(list + 8, invalid);
                       }});
    }
}
} // namespace

void check_append() {
    insertions();
    live_insertions();
    insert_faults();
    suite.report(append, 60, {allocate, construct});
}
} // namespace cm::checks::lists
