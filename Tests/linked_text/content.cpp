#include "fixture.hpp"
#include "compat/linked_text/content.hpp"

namespace cm::checks::linked_text {
namespace {
constexpr Word append = 0x1074b960, buffer = fixture + 0x2711, kind = 0x12345678, id = 0x87654321;
struct Content {
    Word size = 9;
    bool allocate = true, match = true;
    Alert error{0, 0, 0};
    Word operator()(State& state, Word target, unsigned ordinal) const {
        guest::Cpu c(state);
        switch (target) {
        case assign:
            require(c.r(3) == object && c.r(4) == label, "Empty append");
            return 0x789a;
        case 0x10773610:
            require(c.r(3) == text, "Old value");
            return 0;
        case length:
            return c.r(3) == label ? size : 7;
        case 0x107735f0:
            require(c.r(3) == size + (c.sp() == stack - 0xb0 ? 8 : 1), "String allocation");
            return allocate ? buffer : 0;
        case 0x10773520:
            require(c.r(3) == 16, "List allocation");
            return allocate ? list : 0;
        case 0x10738c00:
            require(c.r(3) == list, "New list");
            c.put32(list + 4, 0);
            return list + 4;
        case next: {
            require(c.r(3) == list && c.u32(object + 4) == list, "List pointer");
            const auto value = c.u32(list + 12);
            c.put32(list + 12, 0);
            return value;
        }
        case 0x1077dc90:
            require(c.r(3) == row && c.r(4) == label, "Label lookup");
            return match ? 0 : 0xffffffffu;
        case copy:
            require(c.r(4) == label, "Copied string");
            c.put8(c.r(3), 0x42);
            c.put8(c.r(3) + 1, 0);
            return c.r(3);
        case 0x10738d10:
            require(c.r(3) == list && c.r(4) == c.sp() + 0xb0 && c.r(5) == 208, "Link row");
            require(c.u16(c.r(4)) == 0x4200 && c.u32(c.r(4) + 200) == kind && c.u32(c.r(4) + 204) == id,
                    "Link payload");
            c.put8(list, 7);
            return 0; // The original ignores insertion failure at this point.
        case format:
            if (c.r(4) == pool + 0x21) {
                require(c.r(3) == buffer && c.r(5) == text && c.r(6) == label, "Append operands");
                c.put8(buffer, 0x71);
                return 0;
            }
            break;
        }
        require(error.line != 0, "Unexpected service " + hex_address(target));
        return error(state, target, ordinal);
    }
};

void alert(Word entry, Rewrite op, Content script, Word value = label) {
    auto s = input(entry, object, value);
    guest::Cpu before(*s);
    before.put32(object + 4, 0);
    before.put8(running + 1, 0x37);
    auto result = check_calls(suite, *s, op, script);
    guest::Cpu c(*result);
    require(!c.r(3) && !c.u8(running) && c.u8(running + 1) == 0x37 && c.u32(message) == script.error.line,
            "Missing flag or error message");
    if (!script.allocate && entry != link) require(!c.u32(object), "Missing failed allocation");
}

void strings() {
    for (bool exists : {false, true}) {
        for (auto [entry, op] : {std::pair{assign, &owner::assign}, std::pair{append, &owner::append}}) {
            auto s = input(entry);
            if (!exists) guest::Cpu(*s).put32(object, 0);
            auto result = check_calls(suite, *s, op, Content{});
            guest::Cpu c(*result);
            if (entry == append && !exists) {
                require(c.r(3) == 0x789a, "Forwarded assignment result");
            } else {
                require(c.r(3) == 1 && c.u32(object) == buffer && c.u8(buffer) == (entry == assign ? 0x42 : 0x71),
                        "Published buffer");
            }
            require(c.u32(object + 4) == list, "Existing links");
        }
    }
    const auto null_alert = [](Word line) { return Content{.error = {line, 0x68, 0x40}}; };
    const auto exhausted = [](Word line) { return Content{.allocate = false, .error = {line, 0x48, 0x38}}; };
    alert(assign, owner::assign, null_alert(139), 0);
    alert(append, owner::append, null_alert(177), 0);
    alert(assign, owner::assign, exhausted(151));
    alert(append, owner::append, exhausted(192));
    for (auto [entry, op] : {std::pair{assign, &owner::assign}, std::pair{append, &owner::append}}) {
        suite.compare(*input(entry), op, {.reply = Content{}, .change = replace(toc - 0x3e20, object, 0)});
        suite.compare(*input(entry, invalid), op, {.fault = true});
        suite.compare(*input(entry), op, {.reply = exhausted(entry == assign ? 151 : 192),
                                         .on_write = replace(object, object, 0)});
    }
}

void links() {
    alert(link, owner::add_link, Content{.error = {227, 0x90, 0x48}}, 0);
    alert(link, owner::add_link, Content{.size = 200, .error = {235, 0x70, 0x40}});
    alert(link, owner::add_link, Content{.allocate = false, .error = {247, 0x50, 0x38}});
    for (unsigned variant = 0; variant < 6; ++variant) {
        auto s = input(link);
        guest::Cpu c(*s);
        c.set({{5, kind}, {6, id}});
        if (variant == 0) c.put32(object + 4, 0);
        if (variant == 1) c.put32(list + 4, 0);
        if (variant == 3) c.put32(row + 200, 0);
        if (variant == 4) c.put32(row + 204, 1);
        const Word slack = stack - 0x1a0 + 0xb0 + 196;
        c.put32(slack, 0xf1f2f3f4);
        auto result = check_calls(suite, *s, owner::add_link, Content{.size = 199, .match = variant != 2});
        guest::Cpu done(*result);
        require(done.r(3) == (variant != 3 && variant != 4), "First destination wins");
        require(done.u8(list) == (variant < 3 ? 7 : 0) && done.u32(slack) == 0xf1f2f3f4, "Whole link row");
    }
    auto s = input(link);
    guest::Cpu(*s).set({{5, kind}, {6, id}});
    suite.compare(*s, owner::add_link, {.reply = Content{}, .change = replace(row + 200, row + 204, 0)});
    suite.compare(*input(link, invalid), owner::add_link, {.reply = Content{}, .fault = true});
}
} // namespace

void check_content() {
    strings();
    links();
}
} // namespace cm::checks::linked_text
