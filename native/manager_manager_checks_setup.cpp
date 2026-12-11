// MANAGER_MANAGER.CPP checker cases for the setup block (manager_manager_setup.hpp): the object's construction
// (0x10193630), destruction (0x10193a20), reader (0x10193b10), writer (0x10194380) and start-of-game pass (0x10194dc0).
//
// The file routines run for real on a stream of the game's own kind, built in scratch memory: the in-memory run-length
// stream (mode 4) of 0x10747a80 and 0x10747cc0. A reader case lays the file's bytes down encoded and cuts the decoded length
// at each read boundary and inside each item, so the reader's every short-read exit is taken by the game's own read; a
// writer case lets the stream's buffer take the bytes (the buffer is in the memory the checker compares, which is where the
// file's bytes show) and makes the stream refuse writes after the n-th encoded byte (the buffer's fill count is set so
// that byte lands on the stream's mode byte), for each n, so every write's failure exit is taken. The open and the close are answered (the
// stream is not the game's heap block), the file-system call of the constructor is the game's own with its import cell
// pointed at a routine returning 0 (or at the year getter for the retry, as in the finance checks).
#include "manager_manager_checks_rematch.hpp"
#include "guest_abi.hpp"
#include <algorithm>
#include <bit>
#include <map>
#include <string>

namespace cm::aot::manager_manager_checks {
namespace {
using rematch::Rng;
namespace entry {
constexpr std::uint32_t create = 0x10193630, destroy = 0x10193a20, load = 0x10193b10, save = 0x10194380, init = 0x10194dc0;
}
namespace routine {
constexpr std::uint32_t open = 0x107475b0, close = 0x10747900, allocate = 0x10775130, make_list = 0x10773520,
                        dialog = 0x10769b60, human = 0x100c7d00, club_ok = 0x100ce250, manager_flag = 0x100d3c40, pending = 0x100c96e0,
                        owner_gate = 0x1014c2e0, answered = 0x100ce320;
}
// Slots of the TOC cells (the cell's own word is the address of the global).
namespace slot {
constexpr int version = -0x7b74, club_count = -0x7b50, people_count = -0x7be4, today = -0x7b80, imports = -0x7de0;
}
using Answers = std::vector<std::pair<std::uint32_t, std::uint32_t>>;
constexpr std::uint32_t stream_base = scratch_base + 0x10000, descriptor = scratch_base + 0x100;
constexpr std::uint32_t stream_buffer = stream_base + 0x40764, stream_limit = stream_base + 0xa21ec, stream_count = stream_base + 0xa21e8;
constexpr std::uint32_t write_mode_slot = 0u - 0x714a0u;  // fill count at which the next encoded byte lands on stream + 4

struct Mem {
    std::vector<Write> writes;
    void put(std::uint32_t at, std::uint32_t value, unsigned size = 4) { writes.push_back({size, at, value}); }
    void bytes(std::uint32_t at, const std::vector<std::uint8_t>& data) {
        for (std::size_t n = 0; n < data.size(); n += 4) {
            std::uint32_t word = 0;
            for (std::size_t k = 0; k < 4; ++k) word = word << 8 | (n + k < data.size() ? data[n + k] : 0);
            put(at + std::uint32_t(n), word);
        }
    }
};

// The decoded bytes of a save file, with the offsets where each of the reader's reads starts and ends.
struct Image {
    std::vector<std::uint8_t> bytes;
    std::vector<std::size_t> marks;
    void word(std::uint32_t value) {
        marks.push_back(bytes.size());
        for (int shift = 24; shift >= 0; shift -= 8) bytes.push_back(std::uint8_t(value >> shift));
    }
    void block(std::size_t size, Rng& r) {
        marks.push_back(bytes.size());
        // Zeros in runs and bytes above 0x80 make the encoder use both of the stream's codes.
        for (std::size_t n = 0; n < size; ++n) bytes.push_back(r.chance(40) ? 0 : r.chance(50) ? std::uint8_t(r.next()) : std::uint8_t(r.below(0x80)));
        marks.push_back(bytes.size() - 1);
    }
    void blocks(std::size_t size, unsigned count, Rng& r) {
        for (unsigned n = 0; n < count; ++n) block(size, r);
    }
};
// The stream's run-length code: a byte up to 0x80 is itself, 0x80 + n then a byte is n copies of it.
std::vector<std::uint8_t> encode(const std::vector<std::uint8_t>& bytes) {
    std::vector<std::uint8_t> out;
    for (std::size_t at = 0; at < bytes.size();) {
        std::size_t run = 1;
        while (at + run < bytes.size() && bytes[at + run] == bytes[at] && run < 0x7f) ++run;
        if (run >= 3) {
            out.push_back(std::uint8_t(0x80 + run));
            out.push_back(bytes[at]);
        } else {
            for (std::size_t k = 0; k < run; ++k) {
                if (bytes[at + k] > 0x80) out.push_back(0x81);
                out.push_back(bytes[at + k]);
            }
        }
        at += run;
    }
    return out;
}
// A stream for reading `image` (its decoded length cut to `limit`) in the scratch stream.
void reading_stream(Mem& m, const Image& image, std::size_t limit, unsigned flag = 0) {
    const auto encoded = encode(image.bytes);
    m.put(stream_base + 4, flag, 1);
    m.put(stream_base + 0x1c, 4, 1);
    m.put(stream_base + 0x28, std::uint32_t(limit));
    m.bytes(stream_buffer, encoded);
    m.put(stream_limit, std::uint32_t(encoded.size()));
}

struct World {
    const Scenario& sc;
    std::uint32_t object() const { return sc.global(-0x79f0); }
    std::uint32_t version_cell() const { return sc.toc(slot::version); }
    std::uint32_t club_count_cell() const { return sc.toc(slot::club_count); }
    std::uint32_t people_count_cell() const { return sc.toc(slot::people_count); }
};

// ---------- the file: rows and five lists, in the layout of a given version ----------
struct Layout {
    std::int32_t version;
    unsigned rows, offers, queue, deals, extras, news;
};
Image make_image(Rng& r, const Layout& layout) {
    Image image;
    const auto version = layout.version < 0 ? -layout.version : layout.version;
    image.word(layout.rows);
    if (layout.rows) image.block((version > 0x3e040 ? 0x4c : 0x44) * layout.rows, r);
    const auto list = [&](unsigned count, std::size_t size) {
        image.word(count);
        image.blocks(size, count, r);
    };
    list(layout.offers, 0x28);
    list(layout.queue, 8);
    list(layout.deals, 0x10);
    if (version > 0x3e033) {
        list(layout.extras, 4);
        list(layout.news, version < 0x3e035 ? 0x18 : 0x20);
    }
    return image;
}
// The cut points of an image: every read's start and end, and one byte after each.
std::vector<std::size_t> cuts(const Image& image) {
    std::vector<std::size_t> found;
    for (const auto at : image.marks) {
        found.push_back(at);
        found.push_back(at + 1);
    }
    found.push_back(image.bytes.size());
    std::erase_if(found, [&](std::size_t at) { return at > image.bytes.size(); });
    std::ranges::sort(found);
    found.erase(std::unique(found.begin(), found.end()), found.end());
    return found;
}
const std::int32_t versions[] = {0x3e046, 0x3e041, 0x3e040, 0x3e036, 0x3e035, 0x3e034, 0x3e033, -0x3e046, 0x3e010};

// ---------- load ----------
void load_cases(const World& w, std::vector<Case>& cases) {
    Rng r{0x5e70};
    const auto add = [&](const std::string& label, std::uint32_t file, const Mem& m, const Answers& answers) {
        cases.push_back({.entry = entry::load, .registers = {{3, w.object()}, {4, file}}, .memory = m.writes, .label = "load " + label,
                         .answers = answers});
    };
    const Answers stream{{routine::open, stream_base}, {routine::close, 1}};
    add("no file", 0, {}, stream);
    add("open fails", 0x1000, {}, {{routine::open, 0}, {routine::close, 1}});
    for (const auto version : versions) {
        const auto image = make_image(r, {version, 2, 2, 1, 1, 2, 2});
        Mem base;
        base.put(w.version_cell(), std::uint32_t(version));
        for (const auto limit : cuts(image)) {
            Mem m = base;
            reading_stream(m, image, limit);
            add("version " + std::to_string(version) + " cut " + std::to_string(limit) + (limit == image.bytes.size() ? " whole" : ""), 0x1000, m, stream);
        }
        Mem m = base;
        reading_stream(m, image, image.bytes.size(), 1);
        add("version " + std::to_string(version) + " stream in write mode", 0x1000, m, stream);
        if (version == 0x3e046 || version == 0x3e040) {
            Mem none = base;
            reading_stream(none, image, image.bytes.size());
            add("version " + std::to_string(version) + " no memory", 0x1000, none, {{routine::open, stream_base}, {routine::close, 1}, {routine::allocate, 0}});
        }
    }
    for (const auto rows : {0u, 1u, 5u}) {
        const auto image = make_image(r, {0x3e046, rows, 0, 0, 0, 0, 0});
        Mem m;
        m.put(w.version_cell(), 0x3e046);
        reading_stream(m, image, image.bytes.size());
        add("rows " + std::to_string(rows) + " and empty lists", 0x1000, m, stream);
    }
    // A row count whose rows' block (76 bytes each, modulo 2^32: 32 bytes) is had and whose older-format block (68 bytes each:
    // 3.8 GB) is not, for the reader's allocation failure of the second block.
    {
        Image huge;
        huge.word(0x35e50d8);
        Mem old;
        old.put(w.version_cell(), 0x3e040);
        reading_stream(old, huge, huge.bytes.size());
        add("older rows block cannot be had", 0x1000, old, stream);
    }
    const auto many = make_image(r, {0x3e046, 3, 9, 4, 4, 4, 6});
    Mem m;
    m.put(w.version_cell(), 0x3e046);
    reading_stream(m, many, many.bytes.size());
    add("longer lists", 0x1000, m, stream);
}

// ---------- save ----------
// The encoder state of 0x10747cc0: a pending run (its count and byte, in the stream's words at +0x14 and +0x18) and the
// bytes it has put in the buffer. Followed here call by call so that a case knows how many bytes each write call has emitted.
struct Encoder {
    std::uint32_t count = 0;
    std::uint8_t value = 0;
    std::vector<std::uint8_t> emitted;
    void emit() {
        if (count == 1 && value <= 0x80) emitted.push_back(value);
        else emitted.insert(emitted.end(), {std::uint8_t(0x80 + count), value});
    }
    void byte(std::uint8_t b) {
        if (count == 0) { count = 1; value = b; }
        else if (b == value && count + 0x80 < 0xff) ++count;
        else { emit(); count = 1; value = b; }
    }
};
struct SaveSetup {
    unsigned clubs = 1;
    unsigned counts[5] = {1, 1, 1, 1, 1};  // offers, queue, deals, extras, news
    int short_list = -1;                  // the list whose last node has no data (a count the nodes do not meet)
    unsigned refuse_call = 0;             // the write call (1 is the rows') the stream refuses: 0 for none
    bool prime = false;                   // the stream starts with a pending run, so the first call emits at once
    unsigned flag = 1;                    // the stream's mode byte (1: writing)
    std::uint32_t file = 0x1000;
    std::uint32_t opened = stream_base;
};
constexpr std::uint32_t save_members[5] = {8, 4, 0xc, 0x10, 0x14};
constexpr std::uint32_t save_sizes[5] = {0x28, 8, 0x10, 4, 0x20};
// The bytes of each write call of the saver for this setup (the club count word, the rows, then for every list the count
// word and each entry) with the entries' contents.
std::vector<std::vector<std::uint8_t>> save_calls(const World& w, const SaveSetup& s, std::vector<std::vector<std::vector<std::uint8_t>>>& entries, Rng r) {
    std::vector<std::vector<std::uint8_t>> calls;
    const auto word = [](std::uint32_t v) { return std::vector<std::uint8_t>{std::uint8_t(v >> 24), std::uint8_t(v >> 16), std::uint8_t(v >> 8), std::uint8_t(v)}; };
    calls.push_back(word(s.clubs));
    std::vector<std::uint8_t> rows;
    for (std::uint32_t at = 0; at < 0x4c * s.clubs; ++at) rows.push_back(std::uint8_t(w.sc.s.memory.read<1>(w.sc.r32(w.object()) + at)));
    calls.push_back(rows);
    entries.assign(5, {});
    for (unsigned k = 0; k < 5; ++k) {
        calls.push_back(word(s.counts[k]));
        for (unsigned n = 0; n < s.counts[k]; ++n) {
            std::vector<std::uint8_t> data;
            for (std::uint32_t at = 0; at < save_sizes[k]; at += 4) {
                const auto v = r.chance(40) ? 0 : r.next();
                for (const auto b : word(v)) data.push_back(b);
            }
            entries[k].push_back(data);
            if (!(s.short_list == int(k) && n + 1 == s.counts[k])) calls.push_back(data);
        }
    }
    return calls;
}
// The emission count at the end of each call, and the bytes emitted.
std::vector<std::size_t> save_emissions(const std::vector<std::vector<std::uint8_t>>& calls, bool prime, std::vector<std::uint8_t>& emitted) {
    Encoder e;
    if (prime) { e.count = 1; e.value = 0x55; }
    std::vector<std::size_t> ends;
    for (const auto& call : calls) {
        for (const auto b : call) e.byte(b);
        ends.push_back(e.emitted.size());
    }
    emitted = e.emitted;
    return ends;
}
void save_case(const World& w, const SaveSetup& s, std::uint64_t seed, const std::string& label, std::vector<Case>& cases) {
    Mem m;
    m.put(w.club_count_cell(), s.clubs);
    std::vector<std::vector<std::vector<std::uint8_t>>> entries;
    const auto calls = save_calls(w, s, entries, Rng{seed});
    for (unsigned k = 0; k < 5; ++k) {
        const auto list = w.sc.r32(w.object() + save_members[k]);
        const auto nodes = scratch_base + 0x2000 + k * 0x400;
        m.put(list, s.counts[k], 2);
        m.put(list + 4, s.counts[k] ? nodes : 0);
        for (unsigned n = 0; n < s.counts[k]; ++n) {
            const auto node = nodes + n * 0x10, data = scratch_base + 0x8000 + k * 0x400 + n * 0x40;
            const bool missing = s.short_list == int(k) && n + 1 == s.counts[k];
            m.put(node, missing ? 0 : data);
            m.put(node + 8, n + 1 < s.counts[k] ? node + 0x10 : 0);
            m.bytes(data, entries[k][n]);
        }
    }
    m.put(stream_base + 4, s.flag, 1);
    m.put(stream_base + 0x1c, 4, 1);
    if (s.prime) {
        m.put(stream_base + 0x14, 1);
        m.put(stream_base + 0x18, 0x55, 1);
    }
    if (s.refuse_call) {
        // The buffer's fill count starts so that the last byte the previous call emits lands on the stream's mode byte (the
        // buffer is addressed from the stream's start): a byte other than 1 there makes every later write fail, as a stream
        // that is not open for writing does. The bytes before it land just below it (the unused handle word and scratch).
        std::vector<std::uint8_t> emitted;
        const auto ends = save_emissions(calls, s.prime, emitted);
        m.put(stream_count, write_mode_slot - std::uint32_t(ends[s.refuse_call - 1] - 1));
    }
    cases.push_back({.entry = entry::save, .registers = {{3, w.object()}, {4, s.file}}, .memory = m.writes, .label = "save " + label,
                     .answers = {{routine::open, s.opened}, {routine::close, 1}}});
}
// Every write call the encoder can refuse: the call after one whose last emitted byte is not 1 (a 1 would leave the mode byte).
void refusing_cases(const World& w, SaveSetup s, std::uint64_t seed, const std::string& label, std::vector<Case>& cases) {
    std::vector<std::vector<std::vector<std::uint8_t>>> entries;
    const auto calls = save_calls(w, s, entries, Rng{seed});
    for (const bool prime : {false, true}) {
        s.prime = prime;
        std::vector<std::uint8_t> emitted;
        const auto ends = save_emissions(calls, prime, emitted);
        for (unsigned call = 1; call < calls.size(); ++call) {
            const auto before = call >= 2 ? ends[call - 2] : 0;
            if (ends[call - 1] == before || emitted[ends[call - 1] - 1] == 1) continue;
            s.refuse_call = call;
            save_case(w, s, seed, label + (prime ? ", primed" : "") + ", write call " + std::to_string(call) + " refused", cases);
        }
    }
}
void save_cases(const World& w, std::vector<Case>& cases) {
    constexpr std::uint64_t seed = 0x5a7e;
    save_case(w, {.file = 0}, seed, "no file", cases);
    save_case(w, {.opened = 0}, seed, "open fails", cases);
    save_case(w, {.flag = 0}, seed, "stream not writable", cases);
    save_case(w, {.clubs = 0}, seed, "no clubs", cases);
    for (const auto clubs : {1u, 2u})
        for (const auto lists : {0u, 1u, 3u}) {
            SaveSetup s{.clubs = clubs, .counts = {lists, lists, lists, lists, lists}};
            save_case(w, s, seed + lists, "whole file, " + std::to_string(clubs) + " clubs, lists of " + std::to_string(lists), cases);
        }
    for (int list = 0; list < 5; ++list)
        save_case(w, {.counts = {2, 2, 2, 2, 2}, .short_list = list}, seed, "list " + std::to_string(list) + " ends early", cases);
    save_case(w, {.counts = {1, 0, 0, 0, 2}}, seed, "empty middle lists", cases);
    for (std::uint64_t k = 0; k < 6; ++k) {
        refusing_cases(w, {.clubs = 1, .counts = {2, 1, 2, 1, 2}}, seed + k, "refusal sweep " + std::to_string(k), cases);
        refusing_cases(w, {.clubs = 2, .counts = {1, 2, 1, 2, 1}}, seed + 0x40 + k, "refusal sweep 2 clubs " + std::to_string(k), cases);
    }
}

// ---------- destroy ----------
void destroy_cases(const World& w, std::vector<Case>& cases) {
    constexpr std::uint32_t members[6] = {0, 4, 8, 0xc, 0x10, 0x14};
    for (unsigned mask = 0; mask < 64; ++mask)
        for (const std::uint32_t flag : {1u, 0u, 0xffffu, 0x10001u, 0x8000u, 0x7fffu, 0x10000u}) {
            if (flag != 1 && mask != 63 && mask != 0 && mask != 5) continue;
            Mem m;
            for (unsigned k = 0; k < 6; ++k)
                if (!(mask >> k & 1)) m.put(w.object() + members[k], 0);
            cases.push_back({.entry = entry::destroy, .registers = {{3, w.object()}, {4, flag}}, .memory = m.writes,
                             .label = "destroy members " + std::to_string(mask) + " flag " + std::to_string(flag)});
        }
    cases.push_back({.entry = entry::destroy, .registers = {{3, 0}, {4, 1}}, .label = "destroy null object"});
}

// ---------- create ----------
// The file-system call's import cell points at a descriptor of a routine that returns `code`'s result.
void file_system(Mem& m, std::uint32_t code) {
    m.put(descriptor, code);
    m.put(descriptor + 4, 0x108bba90);
    m.put(0x108bba90u + std::uint32_t(slot::imports), descriptor);
}
void create_cases(const World& w, std::vector<Case>& cases) {
    Rng r{0xc4ea};
    const auto today = w.sc.toc(slot::today);
    for (const bool retry : {false, true})
        for (const unsigned mode : {0u, 1u, 2u, 3u, 4u})  // new game, saved game, open fails, cut file, saved game without memory
            for (const unsigned clubs : {1u, 2u})
                for (const bool no_lists : {false, true}) {
                    if (no_lists && (mode != 0 || retry)) continue;
                    if (retry && mode == 4) continue;  // the dialog's text needs memory too: the game exits before the poke
                    Mem m;
                    file_system(m, retry ? 0x1048e29c : 0x10002390);
                    m.put(w.club_count_cell(), clubs);
                    m.put(w.people_count_cell(), 20);
                    // The rating pass's questions of other modules are answered "no": a club the world does not know yet.
                    Answers answers{{routine::open, mode == 2 ? 0 : stream_base}, {routine::close, 1}, {routine::human, 0}, {routine::club_ok, 0},
                                    {routine::pending, 0}, {routine::manager_flag, 0}, {routine::answered, 0}};
                    if (mode == 4) answers.emplace_back(routine::allocate, 0);
                    if (no_lists) answers.emplace_back(routine::make_list, 0);
                    if (mode == 1 || mode == 3 || mode == 4) {
                        const auto image = make_image(r, {0x3e046, clubs, 1, 1, 1, 1, 1});
                        reading_stream(m, image, mode == 3 ? 9 : image.bytes.size());
                    }
                    std::vector<Case::Poke> pokes;
                    if (retry) pokes.push_back({routine::dialog, {{2, today + 2, 0}}});
                    cases.push_back({.entry = entry::create, .registers = {{3, w.object()}, {4, mode == 0 ? 0u : 0x1000u}}, .memory = m.writes,
                                     .label = "create mode " + std::to_string(mode) + " clubs " + std::to_string(clubs) + (retry ? " retry" : "")
                                         + (no_lists ? " no list memory" : ""),
                                     .answers = answers, .pokes = pokes});
                }
    // No memory for the rows of a new game: the assertion and the game's exit.
    Mem none;
    file_system(none, 0x10002390);
    none.put(w.club_count_cell(), 2);
    none.put(w.people_count_cell(), 20);
    cases.push_back({.entry = entry::create, .registers = {{3, w.object()}, {4, 0}}, .memory = none.writes,
                     .label = "create new game without memory", .answers = {{routine::allocate, 0}}});
    // The real world's counts, a new game.
    Mem world;
    file_system(world, 0x10002390);
    cases.push_back({.entry = entry::create, .registers = {{3, w.object()}, {4, 0}}, .memory = world.writes, .label = "create new game, the world's counts"});
}

// ---------- init (0x10194dc0) ----------
struct InitSetup {
    const World& w;
    Rng& r;
    Mem m;
    Answers answers;
    std::vector<Case::Poke> pokes;
    std::vector<std::uint32_t> clubs, regions, leagues, posts;
    std::map<std::uint32_t, std::int32_t> caps;

    std::uint32_t any(const std::vector<std::uint32_t>& pool, unsigned null_percent) {
        return pool.empty() || r.chance(null_percent) ? 0 : pool[r.below(unsigned(pool.size()))];
    }
    void pools() {
        for (unsigned k = 0; k < 40; ++k) {
            const auto club = w.sc.club(k), region = w.sc.r32(club + 0x2c), league = w.sc.r32(club + 0x30);
            if (k < 14) clubs.push_back(club);
            if (region && std::ranges::find(regions, region) == regions.end()) regions.push_back(region);
            if (league && std::ranges::find(leagues, league) == leagues.end()) leagues.push_back(league);
        }
        for (unsigned k = 0; k < 4000 && posts.size() < 10; ++k)
            if (w.sc.r32(w.sc.person(k) + 0x14)) posts.push_back(w.sc.r32(w.sc.person(k) + 0x14));
    }
    void draws() {
        const auto first = w.sc.toc(-0x7b8c), last = w.sc.r32(w.sc.toc(-0x7b88));
        const bool wrap = r.chance(25);
        m.put(w.sc.toc(-0x7b84), wrap ? last : first);
        m.put(w.sc.toc(-0x7b90), r.chance(20) ? r.below(0x30000) : 0);
        static const std::uint32_t menu[] = {0, 1, 2, 3, 4, 5, 9, 10, 20, 100, 199, 200, 249, 250, 251, 400, 499, 500, 749, 750, 999, 1000, 1749, 1750, 2499, 2500, 4000};
        for (unsigned n = 0; n < 160; ++n)
            m.put(first + 2 * (n + (wrap ? 0 : 1)), r.chance(60) ? menu[r.below(sizeof menu / sizeof *menu)] : r.below(0x10000), 2);
    }
    void run(unsigned people, unsigned clubs_n, std::vector<Case>& cases, const std::string& label) {
        pools();
        m.put(w.people_count_cell(), people);
        m.put(w.club_count_cell(), clubs_n);
        for (unsigned i = 0; i < people; ++i) {
            const auto p = w.sc.person(i);
            m.put(p + 0x20, any(clubs, 60));
            m.put(p + 0x24, any(clubs, 35));
            m.put(p + 0x14, any(posts, 40));
            m.put(p + 0x60, r.pick<std::uint32_t>({0, 1, 5, 5, 8, 0xb, 0xb, 0xc, 0xd, 0xe, 0xf}), 1);
            m.put(p + 0x62, r.pick<std::uint32_t>({0, 0, 0, 5, 8, 0xb}), 1);
        }
        for (const auto region : regions) {
            caps[region] = r.pick<std::int32_t>({1, 5, 10, 25, 50, 0x7fff}) * 200;
            m.put(region + 0x74, r.chance(80) ? w.sc.r32(region + 0x74) | 1 : 0);
            m.put(region + 0x120, r.below(4), 1);
            m.put(region + 0xac, std::uint32_t(caps[region] / 200), 2);
        }
        // A club the move block and the rematch search are run for has its region (they read it).
        const bool manager_answer = r.chance(60), pending_answer = r.chance(55);
        for (unsigned k = 0; k < clubs_n; ++k) {
            const auto club = w.sc.club(k);
            const auto region = any(regions, manager_answer ? 0 : 15);
            m.put(club + 0x2c, region);
            m.put(club + 0x30, any(leagues, 25));
            const std::int32_t cap = region ? caps[region] : 0;
            m.put(club + 0x1ec, std::uint16_t(r.pick<std::int32_t>({0, 1, 0x1000, 5000, 0x7fff, -1, -5000, -4500, -0x8000, cap - 1, cap, cap + 1, 0x4000, 0x1b58, 0xa00})), 2);
            m.put(club + 0x90, r.chance(55) ? w.sc.person(r.below(people)) : 0);
        }
        draws();
        // The questions and gates of other modules, answered for the case (their real answers read records a scrambled world breaks).
        const auto yes = [&](unsigned percent) { return std::uint32_t(r.chance(percent)); };
        answers.emplace_back(routine::human, yes(30));
        answers.emplace_back(routine::club_ok, yes(50));
        answers.emplace_back(routine::manager_flag, manager_answer);
        // 0x100ce320 answers with a club (callers elsewhere use it as one) or none, and fills the byte at frame + 0x38.
        answers.emplace_back(routine::answered, r.chance(50) ? w.sc.club(0) : 0);
        const auto sp = std::uint32_t(w.sc.s.r<4>(aot::guest::reg::gpr(1)));
        if (r.chance(50)) pokes.push_back({routine::answered, {{1, sp - 0xd0 + 0x38, 1}}});
        answers.emplace_back(routine::owner_gate, yes(50));
        const auto question = scratch_base + 0x7000, record = scratch_base + 0x7100;
        answers.emplace_back(routine::pending, pending_answer ? question : 0);
        // Without a league table (before the leagues exist) only the clubs that reach no other routine are run.
        if (!manager_answer && !pending_answer && r.chance(30)) m.put(w.sc.toc(-0x7b5c), 0);
        m.put(question + 0x1c, r.chance(60) ? record : 0);
        m.put(record + 0x2a, std::uint16_t(r.pick<std::int32_t>({0, 1, 100, 499, 500, 501, 800, 3000, 5000, 9000, -1, 0x7fff})), 2);
        cases.push_back({.entry = entry::init, .registers = {{3, w.object()}}, .memory = m.writes, .label = label, .answers = answers, .pokes = pokes});
    }
};
void init_cases(const World& w, std::vector<Case>& cases) {
    Rng r{0x1417};
    for (unsigned n = 0; n < 400; ++n) {
        InitSetup s{w, r, {}, {}, {}, {}, {}, {}, {}, {}};
        s.run(17 + r.below(6), 1 + r.below(4), cases, "init " + std::to_string(n));
    }
    // The world's people (Part A over all of them) and a short club table.
    Mem m;
    m.put(w.club_count_cell(), 3);
    cases.push_back({.entry = entry::init, .registers = {{3, w.object()}}, .memory = m.writes, .label = "init the world's people, 3 clubs",
                     .answers = {{routine::human, 0}, {routine::club_ok, 0}, {routine::pending, 0}, {routine::manager_flag, 0}, {routine::answered, 0}}});
}
}

MANAGER_MANAGER_CASES("setup") {
    if (scenario.match) return;
    const World w{scenario};
    destroy_cases(w, cases);
    load_cases(w, cases);
    save_cases(w, cases);
    create_cases(w, cases);
    init_cases(w, cases);
}
}
