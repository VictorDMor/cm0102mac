// Splitting a checker's run across processes (decided 2026-12-11; CMake: cm_add_sharded_test).
//
// A sharded checker runs the units of work (cases, scenarios) whose key hashes to `shard` modulo `shards` (Options::runs). For the
// shards together to be the whole run, nothing a unit does may depend on the units before it: its random stream,
// its sampling (traced, mutated) and any fill pattern come from the unit itself (case_random), never from a stream
// or counter shared by the run. A shard writes the entries it compared (--reached FILE); one more run checks that
// the files cover every entry in production (--require-reached DIR).
#pragma once

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>

namespace cm::aot::check_shards {

struct Options {
    unsigned shard = 0, shards = 1;
    std::filesystem::path reached_file, require_reached;
    bool sharded() const { return shards > 1; }
    // A unit's shard comes from a hash of its key, not the key modulo N: work that recurs with the key's period (every
    // 64th case is traced and mutated) would otherwise fall on the same few shards. Every unit still runs in exactly one.
    bool runs(std::uint64_t key) const { return shards <= 1 || mix(key) % shards == shard; }
    static std::uint64_t mix(std::uint64_t key) {  // splitmix64's finaliser
        key = (key ^ (key >> 30)) * 0xbf58476d1ce4e5b9ull;
        key = (key ^ (key >> 27)) * 0x94d049bb133111ebull;
        return key ^ (key >> 31);
    }
};
// The key of a routine's case: its entry and its ordinal among that routine's cases.
inline std::uint64_t case_key(std::uint32_t entry, std::uint32_t ordinal) { return std::uint64_t(entry) << 32 | ordinal; }

// Takes --shard i/N, --reached FILE and --require-reached DIR; `value` returns the option's argument. False for any
// other option.
template <class Value>
bool parse(Options& options, std::string_view option, Value&& value) {
    if (option == "--shard") {
        const std::string text = value();
        const auto slash = text.find('/');
        if (slash == std::string::npos) throw std::runtime_error("--shard wants i/N");
        options.shard = unsigned(std::stoul(text.substr(0, slash)));
        options.shards = unsigned(std::stoul(text.substr(slash + 1)));
        if (options.shards == 0 || options.shard >= options.shards) throw std::runtime_error("--shard wants i/N with i < N");
        return true;
    }
    if (option == "--reached") { options.reached_file = std::string(value()); return true; }
    if (option == "--require-reached") { options.require_reached = std::string(value()); return true; }
    return false;
}
inline constexpr std::string_view usage = " [--shard i/N] [--reached FILE] [--require-reached DIR]";

// A unit's own random stream: the same in any shard, under any filter.
inline std::mt19937 case_random(std::uint32_t seed, std::uint32_t entry, std::uint32_t ordinal, std::uint32_t round = 0) {
    std::seed_seq seeds{seed, entry, ordinal, round};
    return std::mt19937(seeds);
}

inline std::string hex(std::uint32_t value) {
    char text[16];
    std::snprintf(text, sizeof text, "0x%08x", value);
    return text;
}

// --reached: the entries this shard compared, one per line.
template <class Entries>
void write_reached(const Options& options, const Entries& reached) {
    if (options.reached_file.empty()) return;
    if (options.reached_file.has_parent_path()) std::filesystem::create_directories(options.reached_file.parent_path());
    std::ofstream out(options.reached_file);
    for (const std::uint32_t entry : reached) out << hex(entry) << '\n';
    if (!out) throw std::runtime_error("Cannot write " + options.reached_file.string());
}

// --require-reached: the shards' files together cover every entry in production. Returns the exit status.
template <class Entries>
int require_reached(const std::filesystem::path& directory, const Entries& production) {
    std::set<std::uint32_t> reached;
    unsigned files = 0;
    if (std::filesystem::is_directory(directory))
        for (const auto& file : std::filesystem::directory_iterator(directory)) {
            if (file.path().extension() != ".reached") continue;
            ++files;
            std::ifstream in(file.path());
            for (std::string line; std::getline(in, line);)
                if (!line.empty()) reached.insert(std::uint32_t(std::stoul(line, nullptr, 16)));
        }
    if (!files) { std::cerr << "No .reached file in " << directory << '\n'; return 1; }
    bool complete = true;
    for (const std::uint32_t entry : production)
        if (!reached.count(entry)) { std::cerr << "No shard compared " << hex(entry) << '\n'; complete = false; }
    std::cout << "shards=" << files << " entries_compared=" << reached.size() << '\n';
    return complete ? 0 : 1;
}

}  // namespace cm::aot::check_shards
