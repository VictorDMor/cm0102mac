#include "fixture.hpp"
#include "compat/linked_text/lifetime.hpp"

namespace cm::checks::linked_text {
namespace {
Word fields(State& state, Word target, unsigned) {
    guest::Cpu c(state);
    switch (target) {
    case assign:
        require(c.r(3) == object && c.r(4) == label && !c.u32(object) && !c.u32(object + 4), "Uninitialized text");
        c.put32(object, text);
        return 0;
    case next: {
        require(c.r(3) == list, "Source list");
        const auto value = c.u32(list + 12);
        c.put32(list + 12, 0);
        return value;
    }
    case link:
        require(c.r(3) == object && c.r(4) == row && c.r(5) == 0x12345678 && c.r(6) == 0x87654321, "Copied link");
        c.put32(object + 4, list + 0x40);
        return 0;
    case 0x10773610:
        require(c.r(3) == text, "Released text");
        return 0;
    case 0x10738c20:
        require(c.r(3) == list && c.r(4) == 1, "Released list");
        return 0;
    case 0x107735a0:
        require(c.r(3) == object, "Released document");
        return 0;
    default:
        throw std::runtime_error("Unexpected lifetime service " + hex_address(target));
    }
}

void constructors() {
    for (Word seed : {0u, label}) {
        auto s = input(0x1074b6e0, object, seed);
        auto result = check_calls(suite, *s, owner::construct, fields);
        guest::Cpu c(*result);
        require(c.r(3) == object && c.u32(object) == (seed ? text : 0) && !c.u32(object + 4), "Text constructor");
    }
    for (Word mask = 0; mask < 6; ++mask) {
        auto s = input(0x1074b730, object, mask == 4 ? 0 : mask == 5 ? object : source);
        guest::Cpu c(*s);
        c.put32(source, mask & 1 ? label : 0);
        c.put32(source + 4, mask & 2 ? list : 0);
        auto result = check_calls(suite, *s, owner::duplicate, fields);
        guest::Cpu copy(*result);
        require(copy.r(3) == object && copy.u32(object) == (mask < 4 && (mask & 1) ? text : 0) &&
                    copy.u32(object + 4) == (mask < 4 && (mask & 2) ? list + 0x40 : 0),
                "Independent copy");
    }
    suite.compare(*input(0x1074b6e0), owner::construct, {.reply = fields, .change = replace(stack + 8, stack - 4, 8)});
    auto s = input(0x1074b730, object, source);
    suite.compare(*s, owner::duplicate, {.reply = fields, .change = replace(source, source + 4, list)});
    suite.compare(*input(0x1074b6e0, invalid), owner::construct, {.fault = true});
    suite.compare(*input(0x1074b730, object, invalid), owner::duplicate, {.fault = true});
}

void dispose() {
    check_calls(suite, *input(0x1074b7c0, 0, 1), owner::destroy);
    for (Word mask = 0; mask < 4; ++mask) {
        auto s = input(0x1074c570);
        guest::Cpu c(*s);
        c.put32(object, mask & 1 ? text : 0);
        c.put32(object + 4, mask & 2 ? list : 0);
        auto empty = check_calls(suite, *s, owner::clear, fields);
        guest::Cpu cleared(*empty);
        require(cleared.r(3) == 1 && !cleared.u32(object) && !cleared.u32(object + 4), "Clear publishes nulls");
        s->pc = 0x1074b7c0;
        for (Word mode : {0u, 1u, 0x18000u, 0xf00d0001u}) {
            c.set(4, mode);
            auto result = check_calls(suite, *s, owner::destroy, fields);
            guest::Cpu done(*result);
            require(done.r(3) == object && done.u32(object) == c.u32(object) &&
                        done.u32(object + 4) == c.u32(object + 4), "Destruction preserves fields");
        }
    }
    for (auto [entry, op] : {std::pair{0x1074b7c0u, &owner::destroy}, std::pair{0x1074c570u, &owner::clear}}) {
        suite.compare(*input(entry), op, {.reply = fields, .change = replace(object, object + 4, 0)});
        suite.compare(*input(entry, invalid), op, {.fault = true});
    }
}
} // namespace

void check_lifetime() {
    constructors();
    dispose();
}
} // namespace cm::checks::linked_text
