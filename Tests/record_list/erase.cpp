#include "fixture.hpp"
#include "compat/record_list/erase.hpp"

namespace cm::checks::lists {
namespace {
Reply match(unsigned position) {
    return [=](State& s, Word target, unsigned i) -> Word {
        guest::Cpu c(s);
        if (target == compare) {
            require(c.r(4) == value && c.r(3) == data(i - 1), "Comparison order");
            require(c.r(5) == Word(c.i16(node(i - 1) + 4)), "Signed comparison width");
            return i >= position ? 0 : (i & 1 ? 1 : UINT32_MAX);
        }
        require(target == destroy && c.r(3) == node(position - 1) && c.r(4) == 1, "Release matched node");
        c.put32(c.r(3) + 8, invalid);
        return 73;
    };
}

void removals(Word entry, Rewrite remove) {
    auto initial = input(entry);
    guest::Cpu c(*initial);
    const bool search = entry == remove_value;
    for (unsigned length = 0; length <= 5; ++length) {
        for (unsigned selected = 0; selected < length + search; ++selected) {
            for (unsigned at = 0; at <= length; ++at) {
                const bool found = selected < length;
                const Word cursor = at == length ? 0 : node(at);
                chain(c, list, 0, length, cursor);
                c.set(4, search ? value : node(selected));
                if (search && at == length && length) c.put16(node(0) + 4, 0x8001);
                const auto reply = match(selected + 1);
                auto result =
                    suite.compare(*initial, remove, {.reply = reply, .mutation = at != 0, .repeat_unobserved = true});
                guest::Cpu a(*result);
                const auto successor = selected + 1 < length ? node(selected + 1) : 0;
                const auto previous = selected ? node(selected - 1) : 0;
                require(a.r(3) == found && a.u16(list) == length - found && a.u16(list + 2) == 0xbefe &&
                            a.u32(list + 12) == (found && at == selected ? successor : cursor),
                        "Removal count or cursor");
                if (found)
                    require(a.u32(previous ? previous + 8 : list + 4) == successor &&
                                a.u32(successor ? successor + 12 : list + 8) == previous,
                            "Broken list links");
                if (at == selected || at == length)
                    stop_calls(*initial, remove, reply, search ? selected + 2 * found : 1);
            }
        }
    }
    for (Word count : {0u, 0x7fffu, 0x8000u, 0xffffu}) {
        chain(c, list, 0, 1, node(0));
        c.set(4, search ? value : node(0));
        c.put16(list, count);
        auto result = suite.compare(*initial, remove, {.reply = match(1), .repeat_unobserved = true});
        require(guest::Cpu(*result).u16(list) == std::uint16_t(count - 1), "Wrapped count");
    }
}

void live_removals(Word entry, Rewrite remove) {
    auto initial = input(entry);
    guest::Cpu c(*initial);
    chain(c, list, 0, 3);
    if (entry == remove_node) c.set(4, node(1));
    suite.compare(*initial, remove, {.reply = match(2), .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                         if (at != node(0) + 8 || e.mutated) return;
                                         e.mutated = true;
                                         guest::Cpu(s).put32(list + 8, node(1));
                                     }});
    suite.compare(*initial, remove, {.reply = match(2), .on_write = [](State& s, Effects& e, Word at, unsigned) {
                                         if (at != list || e.mutated) return;
                                         e.mutated = true;
                                         guest::Cpu c(s);
                                         c.put32(list + 12, node(1));
                                         c.put32(node(1) + 8, fresh);
                                     }});
    // A corrupt pair of links can alias the next read. Keep both stores.
    c.put32(node(1) + 12, node(1));
    suite.compare(*initial, remove, {.reply = match(2), .repeat_unobserved = true});
    if (entry == remove_value) {
        // A callee moves the next link after the first comparison.
        suite.compare(*initial, remove, {.reply = [](State& s, Word target, unsigned n) -> Word {
            guest::Cpu c(s);
            if (n == 1) c.put32(node(0) + 8, node(2));
            if (n == 2) require(target == compare && c.r(3) == data(2), "Stale next link");
            return n == 1;
        }});
    }
}

void erase_faults(Word entry, Rewrite remove) {
    frame_faults(entry, remove);
    auto initial = input(entry);
    guest::Cpu c(*initial);
    auto fail = [&] { suite.compare(*initial, remove, {.reply = match(2), .fault = true, .repeat_unobserved = true}); };
    c.set(3, invalid);
    fail();
    if (entry == remove_node) c.set(4, node(1));
    for (Word field : {8u, 12u}) {
        c.set(3, list);
        chain(c, list, 0, 3, node(1));
        c.put32(node(1) + field, invalid);
        fail();
    }
    c.set(3, fixture + 0x1ff4);
    c.put16(c.r(3), 3);
    c.put32(c.r(3) + 4, node(0));
    c.put32(c.r(3) + 8, node(2));
    chain(c, list, 0, 3);
    fail();
    c.set(3, list);
    if (entry == remove_node) {
        c.set(4, 0);
        fail();
    } else {
        c.put32(list + 4, invalid);
        fail();
        c.put32(list + 4, fixture + 0x1ffc);
        fail();
    }
}
} // namespace

void check_erase() {
    for (auto [entry, remove] :
         {std::pair{remove_value, owner::erase_first}, std::pair{remove_node, owner::erase_node}}) {
        removals(entry, remove);
        live_removals(entry, remove);
        erase_faults(entry, remove);
    }
    suite.report(remove_value, 58, {compare, destroy});
    suite.report(remove_node, 37, {destroy});
}
} // namespace cm::checks::lists
