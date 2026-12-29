#include <fstream>
#include <stdlib.h>
#include <unistd.h>
#include "actor_attributes_io_checks.hpp"
#include "code_fragment_adapter.hpp"
#include "langlib_adapter.hpp"
#include "localization_catalog_adapter.hpp"
#include "localization_format_adapter.hpp"
#include "localization_lookup_adapter.hpp"
#include "compat/langlib/forms.hpp"
#include "match_replay.hpp"
#include "platform.hpp"
#include "support/family_trace.hpp"
#include "support/return_comparison.hpp"
#include "support/world_scratch.hpp"

namespace cm::checks::language {
using namespace cm::checks::isolated;

// Carbon allocates native fork numbers across the process. Give each
// run the same guest numbers at the import, before it touches the stack.
struct Files final : CodeFragmentBoundaryObserver {
    semantic_io_checks::ActorAttributesForkInputs inputs;
    std::vector<std::string> imports;
    void enter(const State&, Word, bool) override {}
    void leave(State&, Word, bool) override {}
    bool import_fixture(State& s, const char* name) override {
        imports.emplace_back(name);
        return inputs.dispatch(s, name, s.platform->game_directory());
    }
};

struct World {
    Files files;
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    World(State& initial, bool original, bool watch)
        : state(clone(initial)), trace(original || match_pc_profile_enabled()), observed(watch) {
        auto& language = langlib_diagnostics(*state);
        language.original = original;
        localization_catalog_diagnostics(*state).original = original;
        localization_format_diagnostics(*state).original = original;
        localization_lookup_diagnostics(*state).original = original;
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
        auto service = [&](const auto& ref, const auto& got) {
            constexpr auto zero = decltype(got.calls){};
            const bool profile = match_pc_profile_enabled();
            require(ref.original && !got.original && !ref.original_body && !got.original_body &&
                    !ref.dispatch_escapes && !got.dispatch_escapes && ref.calls == zero &&
                    ref.original_calls == (profile ? got.profile_original_calls : got.calls) &&
                    got.calls == got.returns && got.original_calls == zero &&
                    (profile ? got.calls : got.profile_original_calls) == zero,
                    phase + " language service selection");
        };
        service(localization_lookup_diagnostics(a), localization_lookup_diagnostics(b));
        service(localization_format_diagnostics(a), localization_format_diagnostics(b));
        service(localization_catalog_diagnostics(a), localization_catalog_diagnostics(b));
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

// A little-endian v2 file. The English columns have IDs 0 and 1.
// Reverse the keys so the cached path has to sort the actual records.
void write_catalogue(const std::filesystem::path& path) {
    std::ofstream file(path, std::ios::binary);
    auto word = [&](Word value) {
        for (unsigned i = 0; i < 4; ++i) file.put(char(value >> (i*8)));
    };
    auto field = [&](std::string value, unsigned width) {
        value.resize(width);
        file.write(value.data(), width);
    };
    for (Word n : {2, 2, 3, 0, 1, 2}) word(n);
    for (bool last : {false, true}) {
        field(last ? "Atlas" : "Zulu", 550);
        field("%s", 30);
        for (bool translated : {false, true}) {
            field(translated ? (last ? "Ola" : "Fim") : "English", 550);
            for (Word n = 0; n < 10; ++n) word(n);
        }
    }
    file.close();
    require(bool(file), "Write language fixture");
}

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
    // Use a one-row catalogue with a real comparator, heap and formatter.
    constexpr Word row = root+0xd00, record = row+0x40, index = record+0x40;
    constexpr Word translation = row+0x100, format = translation+0x100, output = root+0x1100;
    constexpr Word seed = 0x10728400;
    for (auto* world : {&original, &observed, &production}) {
        guest::Cpu cpu(*world->state);
        cpu.put32(toc-0x3590, row);
        cpu.put32(toc-0x3594, 1);
        cpu.put8(toc-0x359c, 1);
        cpu.put32(toc-0x35a8, 0);
        cpu.put8(toc-0x35ac, 2);
        cpu.put32(row, name);
        cpu.put32(row+4, format);
        cpu.put32(row+8, translation);
        cpu.put32(format, 0x25730000);      // %s
        cpu.put32(translation, 0x4f6c6100); // Ola
        cpu.put32(index, ~Word{});
        for (Word i = 0; i < 10; ++i) {
            cpu.put32(row+12+4*i, (seed + 7*i) % 10);
            cpu.put32(record+12+4*i, ~i);
        }
    }
    invoke(0x10726da0, {2});
    invoke(0x10727880, {});
    invoke(0x10727860, {record});
    invoke(0x10728400, {record, name, index});
    guest::Cpu live(*production.state);
    require(live.r(3) == 1 && !live.u32(index) && live.u32(live.u32(record+8)) == 0x4f6c6100,
            "Cached translation");
    for (Word i = 0; i < 10; ++i)
        require(live.u32(record+12+4*i) == live.u32(row+12+4*i), "Copied argument " + std::to_string(i));
    invoke(0x10726d10, {record, 0});
    invoke(0x10727890, {output, name, name});
    require(live.u32(output) == 0x4f6c6100, "Translated phrase");
    compare("Cached lookup and formatting");
    for (auto* world : {&original, &observed, &production}) guest::Cpu(*world->state).put8(toc-0x35ac, 0);
    invoke(0x10727890, {output, format, name});
    require(live.u32(output) == live.u32(name) && live.u8(output+4) == 's' && !live.u8(output+5),
            "Formatted source");
    compare("Fallback formatting");
    // Startup has no previous catalogue to free. The captured week does.
    for (auto* world : {&original, &observed, &production}) {
        guest::Cpu cpu(*world->state);
        cpu.put32(toc-0x3590, 0);
        cpu.put8(toc-0x3550, 1); // During startup an error prints before the window exists.
    }
    invoke(0x10726cc0, {});
    invoke(0x10726be0, {name, 1});
    compare("Missing language file");
    write_catalogue(scratch.path / "game" / "Atlas");
    for (auto* world : {&original, &observed, &production})
        world->state->code_fragment_observer = &world->files;
    for (Word cache : {0, 1}) {
        for (auto* world : {&original, &observed, &production}) {
            guest::Cpu cpu(*world->state);
            cpu.put8(toc-0x359c, cache);
            cpu.put8(toc-0x35ac, 2);
        }
        invoke(0x10726e90, {2, 0});
        require(live.r(3) && live.toc(-0x35a0) == 2 && live.toc(-0x35a4) == 1, "Version 2 columns");
        invoke(0x10727860, {record});
        invoke(0x10728400, {record, name, index});
        require(live.r(3) && live.u32(live.u32(record+8)) == 0x4f6c6100 && live.u32(record+48) == 9,
                "Translation and last argument");
        invoke(0x10726d10, {record, 0});
        invoke(0x10726cc0, {});
        for (auto* world : {&original, &observed, &production}) {
            const auto& files = world->files;
            require(files.inputs.references.empty() && files.inputs.next == (cache ? 124 : 123) &&
                    files.imports == original.files.imports, "Language file imports and close");
        }
        compare(cache ? "Sorted language file" : "Sequential language file");
    }
    auto covered = [](const auto& diagnostics) {
        const auto& counts = match_pc_profile_enabled() ? diagnostics.profile_original_calls : diagnostics.calls;
        for (auto count : counts) require(count != 0, "Unexercised language entry");
    };
    covered(langlib_diagnostics(*production.state));
    covered(localization_catalog_diagnostics(*production.state));
    covered(localization_lookup_diagnostics(*production.state));
    covered(localization_format_diagnostics(*production.state));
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
