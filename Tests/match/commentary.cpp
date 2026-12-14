#include "archive.hpp"
#include "catalog.hpp"
#include "commentary.hpp"
#include "mentions.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <string>

namespace {
using namespace cm::engine::match::commentary;
void require(bool ok, const char* reason) {
    if (!ok) throw std::runtime_error(reason);
}

struct Pair {
    using File = cm::engine::match::archive::File;
    using Mode = cm::engine::match::archive::Mode;
    std::array<std::int32_t, 2> serials{23, 17};
    std::array<std::int32_t, 2> used{2500, 2500};
    std::array<bool, 2> exists{true, true};
    unsigned slot = 0, known = 17, version = 1, transferred = 2;
    bool allow_create = true;
    std::string events;
    bool open(File file, Mode mode) {
        slot = unsigned(file);
        events += slot ? 'b' : 'a';
        if (mode != Mode::create) return exists[slot];
        events += '+';
        return allow_create;
    }
    unsigned header(File) const { return version; }
    void invalid(File) { events += '!'; }
    void close_invalid(File) { events += 'x'; }
    void cannot_create() { events += '?'; }
    void selected() { events += '='; }
    std::int32_t matches() const { return used[slot]; }
    void close(File) { events += '-'; }
    std::int32_t serial(File file) const { return exists[unsigned(file)] ? serials[unsigned(file)] : -1; }
    void initialize() { events += 'i'; }
    void publish_location() { events += 'p'; }
    unsigned write_packets() { events += 'w'; return transferred; }
    void update_count(bool result) {
        require(result == bool(transferred), "Lost short write status");
        events += 'c';
    }
    bool same_serial() const { return unsigned(serials[slot]) == known; }
    unsigned read_packets() { events += 'r'; return transferred; }
    void restore_count(bool result) {
        require(result == bool(transferred), "Lost short read status");
        events += 'n';
    }
    void finish() { events += '.'; }
};

void history() {
    using namespace cm::engine::match::archive;
    static_assert(packet_bytes == 20 && format == 1 && capacity == 2500);
    Pair files;
    require(append(files) && files.events == "a-b-b+ipwc.", "Did not truncate oldest file");
    files = Pair{};
    files.serials[1] = 23;
    files.transferred = 0;
    require(!append(files) && files.events == "a-b-a+ipwc.", "Tie or failed write count");
    files = Pair{};
    files.used = {2499, -1};
    require(append(files) && files.events == "a=pwc.", "Premature rollover");
    files.events.clear();
    files.exists[0] = false;
    require(append(files) && files.events == "ab=pwc.", "Negative count is available");
    files = Pair{};
    files.exists = {false, false};
    files.allow_create = false;
    require(!append(files) && files.events == "aba+?", "Create failure");
    files = Pair{};
    files.version = 2;
    require(!append(files) && files.events == "a!x", "Invalid update did not close");
    files.events.clear();
    require(!load(files) && files.events == "a!", "Invalid read closed a file");
    files = Pair{};
    require(load(files) && files.events == "a-brn.", "Serial lookup or short read");
    files.events.clear();
    files.transferred = 0;
    require(!load(files) && files.events == "a-brn.", "Failed read did not restore count");
    files.events.clear();
    files.known = 42;
    require(!load(files) && files.events == "a-b-", "Wrong serial accepted");
}

struct Catalog {
    int rows = 0, tables = 0, limit = 2;
    bool reset_done = false;
    std::string texts;
    bool owns_lines(int row) {
        require(rows++ == row, "Catalog row order");
        return row == 0 || row == catalog_size - 1;
    }
    int count(int variant) {
        require(variant == 0 || variant == 1, "Stale catalog variant count");
        return tables ? -1 : limit;
    }
    void release(int, LineText text) {
        texts += text == LineText::playback ? 'p' : 'h';
        limit = 0;
    }
    void release_table() { ++tables; }
    void reset() {
        require(rows == 677 && tables == 2 && texts == "ph", "Borrowed table released or stale count");
        reset_done = true;
    }
};
void catalog_release() {
    Catalog catalog;
    clear_catalog(catalog);
    require(catalog.reset_done, "Catalog flags survived cleanup");
}

struct Channel {
    bool wait, busy;
    int id;
    std::string calls{};
    bool enabled(unsigned i) { return i == 15; }
    bool elapsed(unsigned i) {
        require(i == 15, "Disabled channel checked");
        calls += 't';
        return !wait;
    }
    int handle(unsigned, bool expired) {
        require(expired == !wait, "Lost timer state");
        return id;
    }
    bool playing() { calls += 'p'; return busy; }
    void release() { calls += 'r'; }
};

void waits() {
    static_assert(!outside_wait(120, 100, 20) && outside_wait(121, 100, 20));
    static_assert(!outside_wait(100, 100, 0) && outside_wait(99, 100, 0));
    static_assert(outside_wait(0xffffffff, 0xfffffff0, 32) && outside_wait(0, 0xfffffff0, 32));
    for (bool wait : {false, true}) {
        for (bool busy : {false, true}) {
            for (int id = -128; id < 128; ++id) {
                Channel channel{wait, busy, id};
                const auto result = ready(channel);
                const bool real = id != -1 && id != -2;
                require(result == (!wait && (id == -1 || (real && !busy))), "Timer and sound barrier");
                require(channel.calls == (!real ? "t" : busy ? "tp" : "tpr"), "Sound release sequence");
            }
        }
    }
}

struct Text {
    std::string_view bytes;
    std::int8_t marker = -1;
    bool tagged = false;
    bool before_end(unsigned pos, Scan, unsigned) const { return pos < bytes.size(); }
    bool separator(unsigned pos) const { return bytes.at(pos) == '|'; }
    void mark_first() { marker = 0; }
    void pass_separator(unsigned) {}
    void mark_continuation(unsigned) { tagged = true; ++marker; }
    bool has_line() const { return marker != -1; }
};

void passages() {
    for (std::string_view value : {"", "a", "abc", "|", "a|b", "a|", "||", "|a|b", "first||last", "a|b|c|d"}) {
        Text text{value};
        std::size_t parts = 1;
        for (char ch : value) parts += ch == '|';
        for (std::size_t part = 0; part < parts; ++part) {
            const auto last = last_line(text, std::uint8_t(text.marker));
            require(last == (part + 1 == parts), "Incorrect continuation line count");
            require(text.tagged == (part > 0), "High bit marker belongs to continuation");
        }
    }
}

struct Names {
    unsigned duplicate, subject, list_number = 2, candidate = 0, lists = 0, short_forms = 0, usual = 0, fallback = 0;
    bool early;
    Names(unsigned duplicate, unsigned subject, bool early) : duplicate(duplicate), subject(subject), early(early) {}
    bool choose_short() const { return early; }
    void short_name() { ++short_forms; }
    void usual_name() { ++usual; }
    void list(unsigned side) { require(lists++ == side, "Team order"); list_number = side; }
    bool has_member(unsigned index) { candidate = list_number * 100 + index; return true; }
    bool same_identity() const { return candidate == subject; }
    bool same_text() const { require(candidate != subject, "Compared player against self"); return candidate == duplicate; }
    void disambiguate() { ++fallback; }
    void end_list(unsigned side) { require(side == list_number, "Wrong team at end of list"); }
};

void names() {
    using enum Mention;
    static_assert(wording(3, 0, true) == full && wording(4, 0, true) == short_name);
    static_assert(wording(3, 2, false) == short_name && wording(4, 3, false) == second_label);
    static_assert(wording(4, -1, true) == first_label);
    for (bool vary : {false, true}) {
        for (bool early : {false, true}) {
            for (unsigned i = 0; i <= 200; ++i) {
                Names names(i, 44, early);
                describe_player(names, vary);
                const bool first = vary && early;
                const bool duplicate = !first && i < 200 && i != 44;
                require(names.short_forms == first && names.usual == !first && names.fallback == duplicate,
                        "Name resolution");
                require(names.lists == (first ? 0u : duplicate && i < 100 ? 1u : 2u), "Late club lookup");
            }
        }
    }
}
} // namespace

int main() try {
    history();
    catalog_release();
    waits();
    passages();
    names();
    std::cout << "Commentary history, cleanup, waits, continuations and names passed\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
