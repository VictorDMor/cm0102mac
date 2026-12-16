#include "compat/zipdir/names.hpp"
#include "fixture.hpp"

namespace cm::checks::zip {
namespace {
constexpr Word lower = 0x10746780, find_dot = 0x1077dd10;
constexpr Word mask = fixture + 0xb76;

void store(guest::Cpu& c, Word at, std::string_view s) {
    for (unsigned char byte : s) c.put8(at++, byte);
    c.put8(at, 0);
}

Word compare(State& s, Word target, unsigned) {
    guest::Cpu c(s);
    auto a = c.r(3), b = c.r(4);
    if (target == equal) {
        for (;; ++a, ++b) {
            const auto first = c.u8(a), second = c.u8(b);
            if (first != second) return Word(first) - second;
            if (!first) return 0;
        }
    }
    if (target == find_dot) {
        require(b == '.', "Find the last extension");
        while (c.u8(a)) {
            if (c.u8(a) == '.') return a;
            ++a;
        }
        return 0;
    }
    require(target == lower && a <= 255, "Case mapping takes an unsigned byte");
    if (a == 0xc7) return 0xe7;
    return (a >= 'A' && a <= 'Z') ? a + 32 : a;
}

void patterns() {
    auto state = input(matches);
    auto& s = *state;
    guest::Cpu c(s);
    c.set({{3, mask}, {4, name}});
    store(c, strings + 0x64, "{unused!}");
    struct Case {
        std::string_view pattern, filename;
        bool result;
    };
    constexpr Case cases[]{
        {"*", "{unused!}", false},
        {"{unused!}", "{unused!}", false},
        {"", "", true},
        {"", "a", true},
        {"abc", "abc", true},
        {"abc", "abcd", true},
        {"abc", "AB", false},
        {"abc", "AbCd", true},
        {"*", "", true},
        {"*", "a.z", true},
        {"a*b", "ab", false},
        {"a*b", "a*b", true},
        {"**", "ab", false},
        {"a*", "ab", true},
        {"a*.txt", "a.b.TXTz", true},
        {"*.txt", "file.dat", false},
        {"*.txt", "no-dot", false},
        {"*.", "file.", true},
        {"*.", "file..extra", true},
        {"*.*", "file", false},
        {"*.*", "a.b.c", true},
        {"*.a", "a.a.b", false},
        {"*.b", "a.a.b", true},
        {"?", "x", false},
        {"\xc7", "\xe7", true},
        {"*.\xc7", "\xff.\xe7", true},
        {"data*.ok", "DATA.1.2.Ok", true},
        {"a*B", "a", false},
    };
    for (const auto& item : cases) {
        store(c, mask, item.pattern);
        store(c, name, item.filename);
        const auto result =
            suite.compare(s, owner::matches, {.reply = compare, .mutation = true, .repeat_unobserved = true});
        require(result->r<4>(12) == item.result,
                "Mask " + std::string(item.pattern) + " vs " + std::string(item.filename));
    }
    store(c, mask, "a*.b");
    store(c, name, "A.1.b");
    for (unsigned i = 1; i <= 8; ++i) suite.compare(s, owner::matches, {.reply = compare, .stop_at = i});
    auto changed = suite.compare(s, owner::matches, {.reply = [](State& s, Word target, unsigned n) -> Word {
                                     if (target == lower && n == 3) s.memory.write<1>(mask, 'z');
                                     return compare(s, target, n);
                                 }});
    require(!changed->r<4>(12), "Reload the pattern after folding the filename");
    store(c, mask, "*a");
    auto last =
        suite.compare(s, owner::matches, {.reply = compare, .change = [](State& s, Effects& e, Word at, unsigned) {
                                              if (at == mask + 1 && !e.mutated) {
                                                  e.mutated = true;
                                                  s.memory.write<1>(mask + 1, 0);
                                              }
                                          }});
    require(last->r<4>(12) == 1, "Trailing star checks the following byte again");
}

void faults() {
    auto state = input(matches);
    auto& s = *state;
    guest::Cpu c(s);
    c.set({{3, fixture + 0x1fff}, {4, name}});
    c.put8(c.r(3), '*');
    suite.compare(s, owner::matches, {.reply = reply, .fault = true});
    c.set({{3, mask}, {4, fixture - 8}});
    for (auto pattern : {"x", "*."}) {
        store(c, mask, pattern);
        suite.compare(s, owner::matches, {.reply = reply, .fault = true});
    }
    c.set(2, fixture);
    suite.compare(s, owner::matches, {.fault = true});
    c.set(1, stack - 0x1000 + 16);
    suite.compare(s, owner::matches, {.fault = true});
}
} // namespace
void check_names() {
    patterns();
    faults();
    suite.report(matches, 81, {equal, find_dot, lower});
}
} // namespace cm::checks::zip
