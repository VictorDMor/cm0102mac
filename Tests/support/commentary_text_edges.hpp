#pragma once
#include "commentary_text_cases.hpp"

namespace cm::checks::commentary::expansion {

inline void literal_observers(bool live) {
    const auto source = prepare(live, std::string(128, 'a'));
    source->wr<4>(32, 4096);
    const auto output = live ? line_buffer : buffer;
    for (bool read : {false, true}) {
        auto original = clone(*source), modern = clone(*source);
        const auto observe = [&](State& state, Rewrite rewrite) {
            std::vector<std::pair<Word, unsigned>> trace;
            Plan plan{.reply = ReplyText{}};
            if (read) state.memory.read_trace = &trace;
            else plan.on_write = [&](State&, Effects&, Word at, unsigned size) {
                if (at >= output && at <= output + 128) trace.emplace_back(at, size);
            };
            Services services(plan);
            Effects log;
            const auto failure = suite.run(state, services, log, rewrite, false);
            state.memory.read_trace = nullptr;
            require(failure.empty(), "Literal observer " + failure);
            if (read) std::erase_if(trace, [](auto access) {
                return access.first < text || access.first > text + 128;
            });
            return trace;
        };
        const auto expected = observe(*original, nullptr);
        const auto actual = observe(*modern, expander(live));
        require(expected.size() == 129 && actual == expected, "Literal observations expected=" +
                std::to_string(expected.size()) + " actual=" + std::to_string(actual.size()));
        Image(*original).compare(*modern, "Literal observer");
    }
}

inline void literal_runs(bool live) {
    literal_observers(live);
    const auto owner = expander(live);
    const auto slot = weights + (live ? 0x104 : 0x108);
    const auto output = live ? line_buffer : buffer;
    constexpr Word end = fixture + 0x90000;
    for (unsigned length : {1, 2, 15, 62, 63, 64, 65, 66, 127, 128, 129, 199}) {
        std::string prefix(length, 'K');
        prefix[0] = char(0x81);
        for (auto tail : {"", "|end", "<D>", "{abc}<T>", "[x]<C>"}) {
            auto s = prepare(live, prefix + tail);
            compare(*s, owner, {.reply = ReplyText{}, .mutation = true, .repeat_unobserved = true});
        }
        // Aliases, adjacent allocations and the tail of a mapped page
        // must retain byte-at-a-time semantics when a span cannot be used.
        for (const Word source : {output, output + 1, output + 63, output + 64, end - length - 1}) {
            auto s = prepare(live, "");
            s->wr<4>(32, 4096);
            s->memory.write<4>(slot, source);
            string(s->memory, source, prefix);
            auto actual = compare(*s, owner, {.reply = ReplyText{}, .mutation = true, .repeat_unobserved = true});
            require(contents(actual->memory, output) == prefix, "Literal overlap");
        }
        auto s = prepare(live, "");
        s->memory.write<4>(slot, end - length);
        for (unsigned i = 0; i < length; ++i) s->memory.write<1>(end - length + i, 'K');
        compare(*s, owner, {.reply = ReplyText{}, .fault = true, .repeat_unobserved = true});
        if (!live) {
            s = prepare(false, prefix);
            s->memory.write<4>(toc - 0x52ac, end - length);
            compare(*s, owner, {.reply = ReplyText{}, .fault = true, .repeat_unobserved = true});
        }
    }
    // A long qualifier positions the first output byte just below the
    // signed cursor boundary without filling the destination first.
    auto s = prepare(live, "");
    constexpr auto source = fixture + 0x70000;
    s->memory.write<4>(slot, source);
    string(s->memory, source, "{" + std::string(32764, 'x') + "}a");
    auto at_limit = compare(*s, owner, {.reply = ReplyText{}, .mutation = true, .repeat_unobserved = true});
    require(contents(at_limit->memory, output) == "a", "Lost literal at the source boundary");
    s = prepare(live, "<D>a");
    const auto long_result = [](State& state, Word target, unsigned number) {
        if (target == 0x1077dbd0) return Word(0x7fff);
        return ReplyText{}(state, target, number);
    };
    compare(*s, owner, {.reply = long_result, .fault = live, .mutation = true, .repeat_unobserved = true});
}

inline void changing_inputs(bool live) {
    // The player number is loaded again after the width call. The case
    // marker is not read until after the localization callback.
    auto s = prepare(live, "<P1x>");
    const auto player = [](State& state, Word target, unsigned count) {
        if (target == 0x10206470) {
            state.memory.write<1>(packet + 5, 7);
            state.memory.write<1>(packet + 6, 0);
        }
        if (target == 0x10728ac0) state.memory.write<1>(text + 3, 'c');
        return ReplyText{}(state, target, count);
    };
    auto result = compare(*s, expander(live), {.reply = player, .mutation = true});
    require(contents(result->memory, buffer) == (live ? "LEE" : "ALEX"), "Cached player or case marker");

    s = prepare(live, "one");
    auto& m = s->memory;
    string(m, text + 100, "other");
    m.write<4>(weights + 0x10c + (live ? 0x104 : 0x108), text + 100);
    s->memory.write<2>(packet + 2, live ? 0 : 9);
    Plan plan{.reply = ReplyText{}};
    if (live) plan.change = [](State& state, Effects& log, Word at, unsigned size) {
        if (at == match + 4 && size == 4) {
            state.memory.write<2>(packet + 2, 1);
            log.mutated = true;
        }
    };
    // Only the report receives the store observer. Avoid re-entering
    // the same notification while the slot is being replaced.
    if (!live) plan.on_write = [](State& state, Effects& log, Word at, unsigned size) {
        if (at == packet + 2 && size == 2 && !log.mutated) {
            log.mutated = true;
            state.memory.write<2>(packet + 2, 0);
        }
    };
    result = compare(*s, expander(live), plan);
    require(contents(result->memory, buffer) == (live ? "other" : "one"), "Cached variant");
}

inline void rotating_channels() {
    auto s = prepare(true, "One");
    auto& m = s->memory;
    m.write<1>(queue + 0x23, 7);
    m.write<1>(queue + 0x24, 3);
    m.write<1>(catalog + 6, 1);
    m.write<1>(weights + 4, 's');
    const auto rotate = [](State& state, Word target, unsigned count) {
        auto& m = state.memory;
        if (target == 0x10742b00) m.write<2>(audio + 0x2c58, 4);
        if (target == 0x10742b80) m.write<2>(audio + 0x2c58, 5);
        if (target == 0x10740620) m.write<2>(audio + 0x2c58, 6);
        if (target == 0x10746a30) {
            m.write<2>(audio + 0x2c58, 7);
            m.write<1>(queue + 0x4070, 90);
            m.write<2>(weights + 2, -300);
        }
        return ReplyText{}(state, target, count);
    };
    auto a = compare(*s, expander(true), {.reply = rotate, .mutation = true});
    require(a->memory.read<1>(queue + 0x25) == 8 && a->memory.read<1>(queue + 0x16) == 8 &&
            a->memory.read<4>(queue + 0x4044) == 0xfffffeda && a->memory.read<4>(queue + 0x406c) == Word(-270),
            "Cached sound channel, speed or pace");
}

inline void text_faults(bool live) {
    const auto owner = expander(live);
    frame_faults(live ? live_entry : report_entry, owner);
    constexpr Word end = fixture + 0x90000;
    const auto fault = [=](auto prepare_fault) {
        auto s = prepare(live, "<T>");
        prepare_fault(*s);
        compare(*s, owner, {.reply = ReplyText{}, .fault = true});
    };
    fault([](State& s) { s.wr<4>(8, 0); });
    fault([](State& s) { s.wr<4>(16, end - 1); });
    fault([](State& s) { s.wr<4>(20, end); });
    fault([](State& s) { s.memory.write<4>(toc - 0x5298, end); });
    fault([](State& s) { s.memory.write<4>(catalog + 8, end - 4); });
    fault([=](State& s) { s.memory.write<4>(weights + (live ? 0x104 : 0x108), end); });
    fault([=](State& s) { s.memory.write<4>(toc - (live ? 0x52a8 : 0x52b0), 0); });
    // A fault on the next load exposes the condition set by the
    // preceding delimiter test, even for an ordinary literal.
    for (auto ch : {'K', '[', '{', '<', 'x'}) fault([=](State& s) {
        s.memory.write<4>(weights + (live ? 0x104 : 0x108), end - 1);
        s.memory.write<1>(end - 1, ch);
    });
    if (live) {
        fault([](State& s) { s.memory.write<4>(toc - 0x7bb0, end); });
        fault([](State& s) { s.wr<4>(12, end - 0x20); });
        fault([](State& s) { s.wr<4>(12, end - 0x406e); });
    } else {
        fault([](State& s) { string(s.memory, text, "long"); s.memory.write<4>(toc - 0x52ac, end - 2); });
    }
    // Force a partial fourth-to-eighth byte store in each unrolled copy.
    // Initial bytes still have to land, with the exact register residue.
    for (char tag : {'T', 'C', 'F'}) for (unsigned offset : {1, 3, 5, 7}) {
        auto s = prepare(live, std::string("{abcdefghijklmnop}<") + tag + ">");
        const auto prefix = live ? stack - 0x20d0 + 0x10cc : stack - 0x18f0 + 0x10c8;
        const unsigned out = tag == 'T' ? (live ? 18 : 19) : live ? 16 : tag == 'F' ? 20 : 17;
        const auto redirect = [=](State& state, Effects& log, Word at, unsigned size) {
            if (at == prefix && size == 1 && state.r<4>(out * 4) == prefix && !log.mutated) {
                log.mutated = true;
                state.wr<4>(out * 4, end - offset);
            }
        };
        auto partial = compare(*s, owner, {.reply = ReplyText{}, .fault = true, .on_write = redirect});
        require(partial->memory.read<1>(prefix) == 'a', "Lost first qualifier byte");
    }
}

inline void interruptions(bool live) {
    const auto owner = expander(live);
    std::set<Word> covered;
    for (const auto message : {"<P1C> <P2C> <TC> <C> <F> <N> <n> <D1> <D> <Rf> <rf> <O> <Y> <X>",
                                "<P1> <P2> <T> <R> <r> extra", "A long phrase", "word", "no <Rf> or <rf>"}) {
        auto s = prepare(live, message);
        s->wr<4>(32, 48);
        s->wr<4>(36, message[0] == 'A');
        s->memory.write<1>(catalog + 3, message[0] == 'A');
        s->memory.write<1>(queue + 0x23, 5);
        s->memory.write<1>(weights + 4, 'a');
        if (message[0] == 'n') s->memory.write<4>(match + 0x40, UINT32_MAX);
        std::vector<unsigned> stops;
        const auto index = [&](State& state, Word target, unsigned count) {
            if (covered.insert(state.r<4>(4128)).second) stops.push_back(count);
            return ReplyText{}(state, target, count);
        };
        compare(*s, owner, {.reply = index});
        for (auto stop : stops) compare(*s, owner, {.reply = ReplyText{}, .stop_at = stop});
    }
    require(covered.size() == (live ? 57 : 32), "Uninterrupted commentary call site");
}

} // namespace cm::checks::commentary::expansion
