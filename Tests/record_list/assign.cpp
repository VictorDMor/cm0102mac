#include "fixture.hpp"
#include "compat/record_list/assign.hpp"

namespace cm::checks::lists {
namespace {
Reply transfer(unsigned old, unsigned rejected) {
    return [=](State& s, Word target, unsigned n) -> Word {
        guest::Cpu c(s);
        if (n <= old) {
            require(target == destroy && c.r(3) == node(n - 1) && c.r(4) == 1, "Release old list first");
            c.put32(c.r(3) + 8, invalid);
            return 0;
        }
        const auto index = 7 + n - old;
        require(target == append && c.r(3) == list && c.r(4) == data(index) && c.r(5) == Word(c.i16(node(index) + 4)),
                "Copy from saved source node");
        require(c.u32(source + 12) == c.u32(node(index) + 8), "Cursor after source read");
        if (n - old == rejected) return 0;
        c.put16(list, c.u16(list) + 1);
        return node(index);
    };
}

void copies() {
    auto initial = input(assign);
    guest::Cpu c(*initial);
    c.set(4, source);
    for (unsigned old : {0u, 1u, 3u}) {
        chain(c, list, 0, old, old ? node(old - 1) : invalid);
        for (unsigned length = 0; length <= 4; ++length)
            for (unsigned stop = 0; stop <= length; ++stop)
                for (unsigned rejected : {0u, 1u, 2u}) {
                    chain(c, source, 8, length, invalid);
                    if (length >= 2) c.put16(node(9) + 4, 0x8001);
                    if (stop < length) c.put32(node(8 + stop), 0);
                    const auto reply = transfer(old, rejected);
                    auto result = suite.compare(*initial, owner::assign,
                                                {.reply = reply, .mutation = rejected != 0, .repeat_unobserved = true});
                    guest::Cpu a(*result);
                    require(a.r(3) == 0 && a.u16(list) == stop - (rejected && rejected <= stop) &&
                                a.u16(list + 2) == 0xbefe && a.u32(list + 12) == 0 &&
                                a.u32(source + 12) == (stop + 1 < length ? node(9 + stop) : 0),
                            "Copy termination or skipped allocation");
                    if (!rejected) stop_calls(*initial, owner::assign, reply, old + stop);
                }
        c.set(4, list);
        auto result = suite.compare(*initial, owner::assign, {.reply = transfer(old, 0), .repeat_unobserved = true});
        guest::Cpu a(*result);
        require(!a.u16(list) && !a.u32(list + 4) && !a.u32(list + 8) && !a.u32(list + 12), "Self-assignment");
        c.set(4, source);
    }
}

void live_copy() {
    auto initial = input(assign);
    guest::Cpu c(*initial);
    c.set(4, source);
    chain(c, list, 0, 0);
    chain(c, source, 8, 3);
    suite.compare(*initial, owner::assign, {.reply = [](State& s, Word target, unsigned n) -> Word {
        require(n == 1 && target == append, "Stale source cursor after append");
        guest::Cpu(s).put32(source + 12, 0);
        return 0;
    }});
    // Change the source cursor between the saved-node and payload
    // reads. Only the decision to stop uses the second node.
    suite.compare(*initial, owner::assign,
                  {.reply = [](State& s, Word target, unsigned n) -> Word {
                       require(n == 1 && target == append && guest::Cpu(s).r(4) == data(8), "Lost saved node");
                       return 0;
                   },
                   .change =
                       [](State& s, Effects& e, Word at, unsigned) {
                           if (at != source + 12 || e.mutated) return;
                           // The observer runs before the load. Change the second read.
                           if (std::count_if(e.log.begin(), e.log.end(), [](auto event) {
                                   return event.kind == 4 && event.address == source + 12;
                               }) != 2)
                               return;
                           e.mutated = true;
                           guest::Cpu(s).put32(source + 12, node(10));
                       }});
    suite.compare(*initial, owner::assign,
                  {.reply = [](State& s, Word target, unsigned n) -> Word {
                       if (n == 1) require(target == append && guest::Cpu(s).r(4) == value, "Stale payload");
                       return 0;
                   },
                   .change =
                       [](State& s, Effects& e, Word at, unsigned) {
                           if (at != node(8) + 8 || e.mutated) return;
                           e.mutated = true;
                           guest::Cpu(s).put32(node(8), value);
                       }});
}

void copy_faults() {
    frame_faults(assign, owner::assign);
    auto initial = input(assign);
    guest::Cpu c(*initial);
    auto fail = [&] {
        suite.compare(*initial, owner::assign, {.reply = transfer(2, 0), .fault = true, .repeat_unobserved = true});
    };
    c.set(3, invalid);
    fail();
    c.set(3, list);
    c.set(4, source);
    chain(c, list, 0, 2);
    c.put32(list + 4, invalid);
    fail();
    chain(c, list, 0, 2);
    for (Word head : {invalid, fixture + 0x1ffc}) {
        c.put32(source + 4, head);
        fail();
    }
    for (Word from : {invalid, fixture + 0x1ff8}) {
        c.set(4, from);
        fail();
    }
}
} // namespace

void check_assign() {
    copies();
    live_copy();
    copy_faults();
    suite.report(assign, 47, {destroy, append});
}
} // namespace cm::checks::lists
