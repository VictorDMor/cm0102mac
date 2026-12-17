#include "generation.hpp"

namespace cm::checks::virtuals {
namespace {
using namespace generation;
constexpr Word seed = toc - 0x34c4;

auto search_input(Word role, unsigned good) {
    auto state = player_input(role);
    guest::Cpu c(*state);
    c.set({{18, 0}, {19, 0}, {20, role}, {23, 2}, {24, source}, {27, 0xffffa500 | role}});
    c.put32(seed, 0);
    for (unsigned n = 0; n < 2; ++n)
        for (Word field = 15; field <= 25; ++field) c.put8(templates + 72 * n + field, n == good ? 20 : 0xff);
    state->budget = 2000;
    return state;
}

void choose(State& s) {
    owner::Call call(s, root, nullptr);
    owner::TemplateSearch search{{call, call.cpu}};
    require(search.choose(return_sentinel), "Unexpected search transfer");
}

void compare_search(State& initial, unsigned attempts, Word index, bool matched) {
    auto old = clone(initial), watched = clone(initial), plain = clone(initial);
    old->budget = 500000;
    old->rng_original = old->rng_trace = watched->rng_trace = true;
    choose(*old);
    choose(*watched);
    {
        owner::Call call(*plain, root, nullptr);
        owner::TemplateSearch search{{call, call.cpu}};
        require(search.try_search(), "Expected a fully mapped search");
    }
    const Image reference(*old);
    reference.compare(*watched, "Original draws");
    reference.compare(*plain, "Unobserved draws");
    require(old->rng_ordered_digest == watched->rng_ordered_digest && !old->rng_original_resume &&
                old->rng_original_calls[0] == attempts && !old->rng_calls[0] && plain->rng_calls[0] == attempts &&
                watched->rng_calls == plain->rng_calls && plain->executed == 2 * attempts &&
                plain->executed == watched->executed,
            "Search RNG routing or budget");
    guest::Cpu c(*plain);
    require(c.r(18) == attempts && c.r(0) == index && c.r(19) == matched, "Template result");
}

void final_attempt() {
    // With this seed, draw 999 selects 20824. The next draw is the
    // first visit to 17714. Change just that player's rating.
    for (bool match : {false, true}) {
        auto s = search_input(0, 2);
        constexpr Word pool = fixture + 0x100000, size = 30000, last = 17714;
        s->memory.map(pool, size * 72);
        guest::Cpu c(*s);
        c.put32(source, pool);
        c.set(23, size);
        c.put8(pool + last * 72 + 15, match ? 20 : 19);
        compare_search(*s, 1000, last, match);
    }
}

void limits() {
    for (Word budget : {0u, 1u, 2u, 3u, 1998u, 1999u}) {
        auto base = search_input(2, 2);
        base->budget = budget;
        auto other = clone(*base);
        base->rng_trace = true;
        for (auto* s : {base.get(), other.get()}) {
            bool stopped = false;
            try {
                choose(*s);
            } catch (const std::runtime_error& e) {
                if (std::string_view(e.what()) != "Native instruction budget exhausted") throw;
                stopped = true;
            }
            require(stopped && s->executed == budget + 1 && s->pc == (budget % 2 ? draw : 0x10431864) &&
                        s->rng_calls[0] == (budget + 1) / 2,
                    "Missing partial draw stop");
        }
        Image(*base).compare(*other, "Stopped template attempt");
    }
}

struct UnexpectedDraw final : RngBoundaryObserver {
    void enter(const State&, Word, bool) override { throw std::logic_error("Unexpected RNG entry"); }
    void leave(State&, Word, bool) override { throw std::logic_error("Unexpected RNG return"); }
};
void decline(State& s) {
    owner::Call call(s, root, nullptr);
    owner::TemplateSearch search{{call, call.cpu}};
    const Image before(s);
    const auto marker = s.rng_original_resume;
    const auto count = s.executed;
    require(!search.try_search() && !s.rng_calls[0] && !s.rng_original_calls[0] && s.executed == count &&
                s.rng_original_resume == marker,
            "Search should have declined");
    before.compare(s, "Search decline");
}

void declines() {
    auto s = search_input(0, 1);
    for (auto* selector : {&s->rng_original, &s->rng_entry_original[0], &s->rng_trace}) {
        *selector = true;
        decline(*s);
        *selector = false;
    }
    s->rng_original_resume = draw;
    decline(*s);
    s->rng_original_resume = 0;
    s->executed = s->budget + 1;
    decline(*s);
    s->executed = 0;
    const auto change = [&](void (*setup)(guest::Cpu)) {
        auto mixed = clone(*s);
        setup(guest::Cpu(*mixed));
        decline(*mixed);
    };
    change([](guest::Cpu c) { c.put32(table, labels[7]); });
    change([](guest::Cpu c) { c.put32(toc - 0x4ab8, seed - 1); });
    change([](guest::Cpu c) { c.set(24, seed + 2); });
    change([](guest::Cpu c) { c.put32(source, seed - 70); });
    change([](guest::Cpu c) { c.put32(source, fixture + 0x3000 - 143); });
    change([](guest::Cpu c) { c.set(23, 0); });
    change([](guest::Cpu c) { c.set(23, 30001); });
    change([](guest::Cpu c) { c.set(20, 8); });
    change([](guest::Cpu c) { c.set(2, invalid); });
    {
        UnexpectedDraw observer;
        Scope<RngBoundaryObserver> installed(s->rng_observer, &observer);
        decline(*s);
    }
    {
        std::vector<std::pair<Word, unsigned>> reads;
        Scope installed(s->memory.read_trace, &reads);
        decline(*s);
        require(reads.empty(), "Read on search decline");
    }
    Effects effects;
    effects.state = s.get();
    {
        Scope<MemoryObserver> inspect(s->memory.date_observer, &effects);
        decline(*s);
    }
    Scope<MemoryObserver> observe(s->memory.observer, &effects);
    decline(*s);
    require(effects.log.empty(), "Probed on decline");
    choose(*s);
    require(effects.log.size() == 2 && effects.log.front().address == seed && effects.log.front().value == 12345 &&
                effects.log.back().address == seed && effects.log.back().value == guest::Cpu(*s).u32(seed),
            "Missing seed write");
}
} // namespace
void check_template_search() {
    // From seed zero the first two samples select indices 0 then 1.
    for (Word role = 0; role < 8; ++role)
        for (unsigned good : {0u, 1u, 2u}) {
            auto s = search_input(role, good);
            if (good == 2) guest::Cpu(*s).put32(seed, 2); // Distinct indices on draws 999 and 1000.
            compare_search(*s, good < 2 ? good + 1 : 1000, good == 0 ? 0 : 1, good < 2);
        }
    final_attempt();
    limits();
    declines();
    std::cout << "Compared eight template roles with original draws, budget stops and guard controls\n";
}
} // namespace cm::checks::virtuals
