#include <stdlib.h>
#include <unistd.h>
#include "langlib_adapter.hpp"
#include "compat/langlib/forms.hpp"
#include "match_replay.hpp"
#include "platform.hpp"
#include "support/family_trace.hpp"
#include "support/return_comparison.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::language {
using namespace cm::checks::isolated;

struct World {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    World(State& initial, bool original, bool watch)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()), observed(watch) {
        auto& language = langlib_diagnostics(*state);
        language.original = original;
        if (watch) language.observer = &trace;
        state->budget = state->executed+50000000;
    }
    void invoke(Word entry, std::initializer_list<Word> args) {
        guest::Cpu c(*state);
        const Word stackTop = c.sp();
        unsigned i = 3;
        for (Word value : args) c.set(i++, value);
        c.set_lr(return_sentinel);
        state->pc = entry;
        if (observed) run_until(*state, return_sentinel);
        else run_owner_until(*state, return_sentinel);
        require(state->pc == return_sentinel && c.sp() == stackTop && c.r(2) == toc &&
                !state->dispatch_scope && !state->native_scope, "Unbalanced language return " + hex_address(entry));
    }

    void compare(const World& actual, const std::string& phase) const {
        const auto& a = *state;
        const auto& b = *actual.state;
        compare_family(langlib_diagnostics(a), langlib_diagnostics(b), phase);
        if (actual.observed) {
            const auto& calls = actual.trace.events;
            require(!calls.empty() && calls.size() == trace.events.size(), phase + " trace size");
            for (unsigned i = 0; i < calls.size(); ++i) {
                const auto& ref = trace.events[i];
                const auto& got = calls[i];
                require(ref.entry == got.entry && ref.enter == got.enter && ref.pc == got.pc, phase + " trace order");
                abi(ref.registers, got.registers, ref.entry, ref.enter, phase + " " + hex_address(ref.entry));
            }
        }
        require(a.rng_calls == b.rng_calls && b.rng_calls == decltype(b.rng_calls){} &&
                a.rng_original_calls == b.rng_original_calls && b.rng_original_calls == decltype(b.rng_original_calls){},
                phase + " unexpected random draw");
        memory(a, b, phase);
    }
};

struct Scratch {
    std::filesystem::path path;
    Scratch() {
        auto pattern = (std::filesystem::temp_directory_path() / "cm-language-XXXXXX").string();
        require(mkdtemp(pattern.data()), "Temporary directory");
        path = pattern;
    }
    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(path, ignored);
    }
};

void exercise(State& initial) {
    Scratch scratch;
    std::filesystem::create_directory(scratch.path / "game");
    constexpr Word root = world_scratch, name = root+0x100, prefix = name+0x400, suffix = prefix+0x400;
    map_world_scratch(initial, root, 0x2000);
    guest::Cpu c(initial);
    c.set(2, toc);
    c.put32(name, 0x41746c61);
    c.put32(name+4, 0x73000000);
    c.put32(root, name);
    c.put32(root+4, prefix);
    World original(initial, true, true), observed(initial, false, true), production(initial, false, false);
    for (auto* world : {&original, &observed, &production}) {
        world->state->platform = std::make_shared<NativePlatform>(scratch.path / "game", scratch.path / "user",
                                                                  AudioMode::offline, EventMode::isolated);
    }
    unsigned calls = 0;
    auto invoke = [&](Word entry, std::initializer_list<Word> args) {
        ++calls;
        original.invoke(entry, args);
        for (auto* target : {&observed, &production}) {
            target->invoke(entry, args);
            abi(original.state->registers, target->state->registers, entry, false,
                hex_address(entry) + " #" + std::to_string(calls));
        }
    };
    auto compare = [&](const char* phase) {
        original.compare(observed, phase);
        original.compare(production, phase);
    };
    invoke(0x10726c20, {});
    invoke(0x10738840, {root, root+4});
    for (Word i = 0; i < 3; ++i) {
        const Word first = c.u32(c.toc(-0x3f7c - int(i*4)));
        for (Word code : {0, 1, 2, 3, 255}) {
            for (auto* world : {&original, &observed, &production}) {
                guest::Cpu cpu(*world->state);
                for (Word j = 0; j < 256; ++j) {
                    cpu.put8(root+8+j, cpu.u8(first+j));
                    if (!cpu.u8(first+j)) break;
                }
            }
            invoke(langlib::entries[4+i], {root+8, code});
        }
    }
    compare("Dictionaries");
    auto phrase = [&](Word lang, Word before, Word after, Word code) {
        for (auto* world : {&original, &observed, &production}) {
            guest::Cpu cpu(*world->state);
            cpu.put8(toc-0x35ac, lang);
            auto marker = [&](Word dest, Word offset) {
                for (Word j = 0; j < 256; ++j) {
                    const auto ch = offset ? cpu.u8(cpu.toc(-0x3e98) + offset + j) : 0;
                    cpu.put8(dest+j, ch);
                    if (!ch) return;
                }
                throw std::runtime_error("Invalid phrase marker");
            };
            marker(prefix, before);
            marker(suffix, after);
        }
        invoke(0x10728ac0, {name, prefix, suffix, code, code});
        guest::Cpu ref(*original.state);
        for (auto* state : {observed.state.get(), production.state.get()}) {
            guest::Cpu got(*state);
            const Word out = ref.toc(-0x3eb4);
            for (Word i = 0; i < 550; ++i) {
                require(ref.u8(out+i) == got.u8(out+i), "Composed text #" + std::to_string(calls));
                if (!ref.u8(out+i)) break;
            }
            const Word frame = ref.sp() - 0xb40;
            require(original.state->memory.copy_out(frame, 0xb40) == state->memory.copy_out(frame, 0xb40),
                    "Phrase frame #" + std::to_string(calls));
        }
    };
    for (Word lang = 0; lang <= 11; ++lang) {
        phrase(lang, 0, 0, 0);
        phrase(lang, 0x37d, 0x383, 1);
        phrase(lang, 0x3a0, 0x385, 2);
        phrase(lang, 0, 0x383, 100);
    }
    for (Word key : {0x38c, 0x396}) phrase(0, key, 0, 0);
    for (Word key : {0x43b, 0x44e, 0x461, 0x471, 0x482, 0x48e, 0x4b6}) phrase(2, key, 0, 0);
    for (Word key : {0x3b9, 0x3c5, 0x3d1, 0x3d7}) {
        phrase(8, key, 0, 0);
        phrase(10, key, 0, 0);
    }
    for (Word key : {0xf35, 0xf40, 0xf4b, 0xf56, 0xf5b, 0xf60}) phrase(3, key, 0, 0);
    compare("Articles and inflection");
    constexpr Word languages[]{2, 2, 4, 4, 3, 3, 3, 9, 9, 5, 5, 5};
    for (unsigned group = 0; group < std::size(languages); ++group) {
        const bool leading = group == 0 || group == 2 || group == 4 || group == 7 || group == 9;
        for (const auto& row : langlib::forms[group]) {
            const Word key = row.marker.offset;
            phrase(languages[group], leading ? key : 0, leading ? 0 : key, 0);
            phrase(languages[group], leading ? key : 0, leading ? 0 : key, 4);
        }
    }
    compare("Phrase tables");
    // Startup has no previous catalogue to free. The captured week does.
    for (auto* world : {&original, &observed, &production}) {
        guest::Cpu cpu(*world->state);
        cpu.put32(toc-0x3590, 0);
        cpu.put8(toc-0x3550, 1); // During startup an error prints before the window exists.
    }
    invoke(0x10726be0, {name, 1});
    compare("Missing language file");
    std::cout << calls << " language calls per route, all bytes equal\n";
    guest::Cpu(*production.state).put8(name, 1);
    try { original.compare(production, "Corrupt"); }
    catch (const std::runtime_error& e) {
        if (std::string(e.what()) == "Corrupt memory at " + hex_address(name)) return;
        throw;
    }
    throw std::runtime_error("Missed name mutation");
}
} // namespace cm::checks::language

int main(int argc, char** argv) try {
    using namespace cm::checks::language;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
