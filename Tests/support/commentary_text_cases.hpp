#pragma once
#include "commentary_expansion.hpp"
#include "compat/match/commentary_live.hpp"
#include "compat/match/commentary_report.hpp"

namespace cm::checks::commentary::expansion {

inline Rewrite expander(bool live) {
    return live ? match_event::native::expand_live : match_event::native::expand_report;
}
inline auto check(State& source, ReplyText reply = {}, Change change = {}) {
    return compare(source, expander(source.pc == live_entry), {.reply = reply, .change = change, .mutation = true});
}

inline void substitutions(bool live) {
    const auto line = [live](std::string_view input) {
        auto s = prepare(live, input);
        auto actual = check(*s);
        return contents(actual->memory, buffer);
    };
    require(line("Hi <P1>, <P2c>!") == "Hi Alex, LEE!", "Player names or case conversion");
    require(line("<T> <T2> <TC> <C> <F>") == "Away Home AWAY Cup Final", "Club or competition selection");
    require(line("{pre}<T>{post}") == "preAwaypost", "Name prefix or suffix");
    require(line("<D>/<D1> <N> <n>") == (live ? "23/24 23 number" : "23/24 number number"), "Number format");
    require(line("<Rf>/<rf>") == "official/referee", "Reference labels");
    require(line("A|B") == "A" && line("A<D") == "A23", "Missing terminator or part");
    // Qualifiers share bracket openers. The suffix scanner stops only
    // at a closing brace, even when it started at a square bracket.
    require(line("[a]<T>[b]") == "aAwayb]", "Square bracket suffix");
    for (unsigned letter = 0; letter < 256; ++letter) {
        auto s = prepare(live, std::string("x<") + char(letter) + "1>y");
        check(*s);
    }
    for (auto token : {"<P1C>", "<P2c>", "<T>", "<TC>", "<T2>", "<C>", "<F>"}) {
        for (unsigned n : {0, 1, 2, 7, 8, 9, 10, 16, 17, 18, 32, 65}) {
            const auto prefix = std::string(n, 'b');
            const auto value = "[" + prefix + "]" + token + "{abc}";
            const auto out = line(value);
            const std::size_t copied = token[1] == 'P' ? 0 : n;
            require(out.size() >= copied + 3, "Dropped name qualifier");
        }
        for (auto text : {"a]", "qrs}", "{}", "{a]", "[", "}", "X"}) line(std::string(text) + token);
    }
    for (auto value : {"", "{open", "[oops", "{}", "[]", "<", "<P", "<P1", "<T", "<F", "<C", "<P2>{",
                       "a<X>b<\x7f>c", "<D>d{a|b}e", "x<C>[q}t", "abc|def|", "<Y><O><R><r>"}) line(value);
    for (unsigned mask = 0; mask < 32; ++mask) {
        auto s = prepare(live, "prefix <P1> <P2> <T> <T2> <C> <F> <Rf> <rf> <D1> <D> <O><Y>");
        auto& m = s->memory;
        s->wr<4>(24, mask & 1 ? UINT32_MAX : 1);
        m.write<1>(packet + 5, mask & 2 ? 255 : 4);
        m.write<1>(packet + 7, mask & 4 ? 255 : 7);
        m.write<1>(packet + 6, (mask >> 3) & 1);
        m.write<4>(match + 0x40, mask & 16 ? UINT32_MAX : 0);
        m.write<4>(packet + 12, UINT32_MAX - mask);
        check(*s, {.width = 290 + mask});
    }
}

inline void parts(bool live) {
    for (const auto request : {0u, 1u, 2u, 3u, 4u, 127u, 128u, 129u, 255u, 256u, 257u, 32767u, 32768u, UINT32_MAX}) {
        auto s = prepare(live, "one||three|");
        if (live) s->memory.write<1>(packet + 16, request);
        else s->wr<4>(28, request);
        const auto out = check(*s);
        if (request == 2) require(contents(out->memory, buffer) == "three", "Selected the wrong part");
        if (request == 3) require((live ? !out->memory.read<4>(queue + 0x406c) : !out->r<4>(12)),
                                  "Empty trailing part should return early");
    }
    for (unsigned reg : {4, 5, 7}) {
        auto s = prepare(live, "<N>");
        s->wr<4>(reg * 4, reg == 7 ? UINT32_MAX : 0);
        check(*s);
    }
    for (unsigned missing : {8, 0x104, 0x108}) {
        auto s = prepare(live, "<T>");
        s->memory.write<4>((missing == 8 ? catalog : weights) + missing, 0);
        check(*s);
    }
    for (int value : {-2, -1, 0, 1, 2, 32767}) {
        auto s = prepare(live, "<N>");
        if (live && value > 1) continue;
        if (value < 0) {
            const Word at = weights + Word(value) * 0x10c;
            s->memory.write<4>(at + 0x104, text);
            s->memory.write<4>(at + 0x108, text);
        }
        s->memory.write<2>(packet + 2, value);
        const auto out = check(*s);
        require(out->memory.read<2>(packet + 2) == std::uint16_t(std::min(value, 1)), "Variant change");
    }
}

inline void checkpoints() {
    // Record registers at memory boundaries, before a following instruction
    // can overwrite them. Change the index after the row's stack store.
    auto s = prepare(true, "visible");
    s->memory.write<1>(catalog + 21, 1);
    const auto flags = [](State& state, Effects&, Word at, unsigned size) {
        if (at == packet && size == 2) state.wr<1>(2304, 0xa5);
    };
    const auto row = [](State& state, Effects& log, Word at, unsigned size) {
        if (at == stack - 0x64 && size == 2) {
            log.number(state.r<1>(2304), 1);
            state.wr<4>(16, 1);
            log.mutated = true;
        }
    };
    auto hidden = compare(*s, expander(true), {.reply = ReplyText{}, .change = flags, .on_write = row});
    require(contents(hidden->memory, buffer).empty(), "Caption used the index before the store");

    for (bool live : {false, true}) {
        auto empty = prepare(live, "ignored");
        empty->wr<4>(16, 0);
        const auto change = [live](State& state, Effects& log, Word at, unsigned size) {
            if (at == stack + 8 && size == 4) {
                state.wr<4>((live ? 24 : 27) * 4, packet);
                log.mutated = true;
            }
        };
        compare(*empty, expander(live), {.reply = ReplyText{}, .on_write = change});
    }

    for (unsigned mode : {0, 2}) for (unsigned side : {0, 1, 0x80}) {
        auto sample = prepare(true, "sound");
        sample->memory.write<1>(weights + 4, 'x');
        sample->memory.write<1>(catalog + 5, mode);
        sample->memory.write<1>(packet + 6, side);
        sample->memory.write<1>(catalog + 1, 1);
        check(*sample, {}, [variants = 0u](State& state, Effects& log, Word at, unsigned size) mutable {
            if (at == packet + 2 && size == 2 && ++variants == 2) {
                log.number(state.r<4>(0), 4);
                log.number(state.r<4>(12), 4);
                log.number(state.r<4>(52), 4);
                log.mutated = true;
            }
        });
    }
}
} // namespace cm::checks::commentary::expansion
