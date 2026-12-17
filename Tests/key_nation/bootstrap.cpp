#include "fixture.hpp"
#include "engine_initialization.hpp"
namespace cm::checks::nations {
namespace {
constexpr Word bootstrap = 0x101935b0;
constexpr auto root = 6;
static_assert(engine_initialization::entries[root] == bootstrap);

// Exercise the existing startup owner against the same isolated reference
// as the rest of this source unit. There must be only one production hook.
struct Bridge final : engine_initialization::DependencyDispatch {
    SemanticDependencyDispatch& services;
    explicit Bridge(SemanticDependencyDispatch& services) : services(services) {}
    void call(State& s, Word target, Word back) override { services.call(s, target, back); }
};
void invoke(State& s, SemanticDependencyDispatch* services) {
    Bridge port(*services);
    engine_initialization::invoke(s, root, &port);
}
} // namespace
void check_bootstrap() {
    auto s = input(bootstrap);
    guest::Cpu c(*s);
    for (Word descriptor : {0u, cells, invalid}) {
        c.put32(toc - 0x64cc, descriptor);
        const auto answer = [=](State& s, Word t, unsigned step) {
            guest::Cpu c(s);
            require(t == 0x10773320 && step == 1 && c.r(3) == table && c.r(4) == descriptor && c.r(5) == 0 &&
                        c.r(6) == 76 && c.r(7) == 34,
                    "Startup constructor and extent");
            c.put32(row(33) + 0x3c, c.r(4));
            return table;
        };
        suite.compare(*s, invoke, {.reply = answer, .mutation = true, .repeat_unobserved = true});
        suite.compare(*s, invoke, {.stop_at = 1});
    }
    auto changed = suite.compare(*s, invoke,
                                 {.reply = [](State& s, Word, unsigned) { return guest::Cpu(s).r(4); },
                                  .on_write = replace_at(stack + 8, toc - 0x64cc, 0x654321)});
    require(changed->r<4>(12) == 0x654321, "Live startup descriptor");
    c.set(2, invalid);
    suite.compare(*s, invoke, {.fault = true});
}
} // namespace cm::checks::nations
