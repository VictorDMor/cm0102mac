#include "archive/directory.hpp"
#include "archive/names.hpp"
#include "archive/position.hpp"
#include "archive/runs.hpp"
#include "archive/transfer.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace cm::engine::archive;
using Byte = std::uint8_t;
using Word = std::uint32_t;

void require(bool result, const char* message) {
    if (!result) throw std::runtime_error(message);
}

struct Header {
    Byte format;
    bool header = true, table = true;
    Word rows = 0;
    bool signature() const { return header; }
    bool version_is(Byte v) const { return format == v; }
    void set_version(Byte v) { format = v; }
    bool entries(Word n) {
        rows = n;
        return table;
    }
};

void directory_rules() {
    static_assert(signature_size == 8 && entry_size == 264 && directory_size == 264008 && name_size == 256);
    static_assert(can_append(998) && !can_append(999) && !can_append(1000) && can_append(UINT32_MAX));
    for (Word version = 0; version < 256; ++version) {
        for (bool available : {false, true})
            for (bool complete : {false, true}) {
                Header h{Byte(version), available, complete};
                require(read_directory(h) == (available && complete), "Directory transfer status");
                const bool legacy = available && (version == 1 || version == 2);
                require(h.format == (legacy ? version + 2 : version) && h.rows == (!available ? 0u
                                                                                   : legacy   ? 250u
                                                                                              : 1000u),
                        "Only versions 1 and 2 use the original short directory");
                require(supported(h.format) == (h.format == 3 || h.format == 4), "Supported format");
            }
    }
    struct Search {
        Word n, index, comparisons = 0;
        Word count(Word) const { return n; }
        bool same_name(Word i) {
            ++comparisons;
            return i == index;
        }
    };
    for (Word n : {0u, 1u, 998u, 999u, 1000u, UINT32_MAX})
        for (Word index : {0u, 1u, 998u, 999u, 1000u}) {
            Search search{n, index};
            const auto hit = locate(search);
            const auto used = n == UINT32_MAX ? 0u : n;
            require(hit.index == std::min(used, index) && hit.found == (index < used) &&
                        search.comparisons == hit.index + hit.found,
                    "First matching name");
        }
}

void runs() {
    static_assert(buffer_size == 200000 && longest_run == 127);
    std::array<Byte, 131> out{};
    for (Word i = 0; i < 256; ++i) {
        const Byte value = Byte(i);
        require(is_literal(value) == (i <= 128), "Literal threshold");
        for (Word n = 1; n <= 127; ++n) {
            require(can_extend(n) == (n < 127) && marker(n) == 128 + n && repetitions(marker(n)) == n, "Run boundary");
            require(needs_marker(n, value) == (n != 1 || i > 128), "High byte must be escaped");
            const std::array<Byte, 4> source{0x80, Byte(128 + n), value, 0x01};
            for (Word space : {0u, 1u, 2u, n, n + 1, n + 2, n + 3}) {
                out.fill(0xab);
                auto r = decode(source, std::span(out).first(space));
                const Word used = space < 2 ? 0u : std::min(n, space - 1);
                const Word expected = std::min(space, n + 2);
                require(r.consumed == (!space           ? 0u
                                       : space == 1     ? 1u
                                       : space <= n + 1 ? 3u
                                                        : 4u) &&
                            r.produced == expected,
                        "Complete tokens and bounded output");
                require(r.pending_length == (used && space <= n + 1 ? n : 0u) && r.last_used == used &&
                            r.value == (used ? value : 0),
                        "State at the end of a run");
                require((!space || out[0] == 128) &&
                            (!used || std::all_of(out.begin() + 1, out.begin() + 1 + used,
                                                  [value](Byte byte) { return byte == value; })) &&
                            (space <= n + 1 || out[n + 1] == 1) && out[expected] == 0xab,
                        "Decoded output and end guard");
            }
        }
    }
    constexpr std::array<Byte, 3> short_token{0xff, 0xb1, 0x81};
    auto r = decode(short_token, out);
    require(r.produced == 127 && r.consumed == 2 && !r.pending_length && r.last_used == 127,
            "A partial marker needs another input window");
    require(!decode({}, out).consumed && !decode(short_token, {}).produced, "Empty spans");
}

struct Names {
    std::string_view pattern, name;
    bool reserved() const { return name == "{unused!}"; }
    bool equal() const { return name == pattern; }
    void advance(Word, Word) const {}
    Byte token(Word i) const { return i < pattern.size() ? Byte(pattern[i]) : 0; }
    bool followed_by_dot(Word i) const { return token(i + 1) == '.'; }
    bool trailing(Word i) const { return token(i + 1) == 0; }
    bool dot(Word i) const { return present(i) && name[i] == '.'; }
    bool another_dot(Word i) const { return name.find('.', i + 1) != name.npos; }
    bool present(Word i) const { return i < name.size(); }
    bool same_letter(Word p, Word i) const {
        const auto fold = [](char c) { return c >= 'A' && c <= 'Z' ? c + 32 : int(c); };
        return present(i) && fold(pattern[p]) == fold(name[i]);
    }
};

void names() {
    auto test = [](std::string_view mask, std::string_view filename) {
        Names n{mask, filename};
        return matches(n);
    };
    require(test("", "team") && test("a", "ABC") && test("a*", "abc") && !test("a*b", "abc") && test("a*b", "a*b") &&
                !test("*", "{unused!}"),
            "Prefix, exact matches and placeholder");
    require(test("*.sav", "A.b.SAV2") && !test("*.sav", "a.sav.b") && test("*.", "a.") && !test("*.", "a") &&
                test("a*.b", "A.b") && !test("a*.b", "b.b"),
            "Final extension");
}

struct Position {
    Extent extent{100, 7};
    bool compressed = false;
    Word at = 0, discards = 0;
    Word start() const { return extent.start; }
    Word current() const { return start() + 3; }
    Word end() const { return extent.end(); }
    Extent bounds(Word) const { return extent; }
    bool select(Word offset) {
        at = offset;
        return compressed;
    }
    Word move(Word target) const { return target; }
    void rewind() { discards = 0; }
    Word position(Word) const { return at; }
    void discard() {
        if (++discards == 1) ++at;
    }
};

void positions() {
    static_assert(Extent{10, 2}.contains(10) && !Extent{10, 2}.contains(12) && !Extent{10, 0}.contains(10));
    static_assert(Extent{0xfffffffd, 5}.contains(0) && !Extent{0x7ffffffe, 4}.contains(0x7ffffffe));
    Position p;
    require(seek(p, 0, 0) == 100 && seek(p, 1, 3) == 106 && seek(p, 2, UINT32_MAX) == 106 &&
                seek(p, 2, 0) == seek_failure && seek(p, 0, UINT32_MAX) == seek_failure &&
                seek(p, 5, 1) == seek_failure,
            "Seek origins and signed range");
    p.extent.start = 0;
    require(seek(p, 5, 1) == 0 && !p.at, "Unknown origin selects absolute zero");
    p.compressed = true;
    require(seek(p, 0, 2) == 0 && p.discards == 3, "Reload a moving target after a byte read");
}

struct Files {
    std::string log;
    Word current = 0, transfers = 0;
    bool open = true, create = true;
    bool first() {
        log += 'F';
        return true;
    }
    bool next() {
        log += 'N';
        return ++current == 1;
    }
    bool open_source() {
        log += 'S';
        return open;
    }
    bool source_failed() {
        log += '!';
        return false;
    }
    bool add_member() {
        log += 'A';
        return create;
    }
    bool member_failed() {
        log += '?';
        return false;
    }
    void finish_search() { log += 'E'; }
    bool list() {
        log += 'L';
        return true;
    }
    bool selected(Word i) const { return i == 0 || i == 999; }
    bool open_member() {
        log += 'M';
        return open;
    }
    bool open_destination() {
        log += 'D';
        return create;
    }
    bool failed() {
        log += 'X';
        return false;
    }
    void advance(Word i) { current = i; }
    void release_names() { log += 'R'; }
    Word read() {
        log += 'r';
        return ++transfers % 2 ? 0x30d40 : UINT32_MAX;
    }
    Word write(Word n) {
        require(n == 200000, "Buffer size");
        log += 'w';
        return 0;
    }
    void close() { log += 'C'; }
};

void files() {
    Files a;
    require(pack(a) && a.log == "FSArwrCNSArwrCNE", "Continue after a short write");
    Files b;
    require(unpack(b) && b.current == 1000 && b.log == "LMDrwrCMDrwrCR", "First and last selected");
    Files c;
    c.open = false;
    require(!unpack(c) && c.log == "LMMR", "Skip members that cannot open");
    Files d;
    d.create = false;
    require(!unpack(d) && d.log == "LMDX", "Abort on failed destination");
    Files e;
    e.create = false;
    require(!pack(e) && e.log == "FSA?", "Member creation failure");
    Files f;
    f.open = false;
    require(!pack(f) && f.log == "FS!", "Source failure");
}
} // namespace

int main() try {
    directory_rules();
    runs();
    names();
    positions();
    files();
    std::cout << "Archive headers, masks, positions, transfers and all 32,512 run/value pairs passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
