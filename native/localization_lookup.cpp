#include "compat/langlib/catalogue.hpp"
#include "file_open_adapter.hpp"
#include "stdlib_core_adapter.hpp"

namespace cm::aot::localization_lookup {
using namespace langlib;
namespace {
struct Query : CatalogueCall {
    const Record destination{c.r(3)};
    const Word source = c.r(4), indexOut = c.r(5);
    Query(State& state, Port* port, Observer* observer) : CatalogueCall(state, lookup_entry, port, observer) {}
    Word normalized() const { return local(0x2bc); }
    Word buffer() const { return c.r(30); }

    // Source and destination can alias. The old field is freed before
    // allocation and its pointer is reloaded after the allocation.
    void duplicate(Word field, Word text, Word lengthBack) {
        c.set(3, text);
        const Word size = string<0x1077dbd0>(lengthBack);
        c.set(3, size + 1);
        c.put32(field, storage<0x107735f0>(lengthBack + 12));
        copy(c.u32(field), text, lengthBack + 28);
    }
    void readText(Word stream, Word field, Word lengthBack, Word width = Record::textSize) {
        read(stream, buffer(), 1, width, lengthBack - 28);
        release(field, lengthBack - 8);
        duplicate(field, buffer(), lengthBack);
    }
    void skipColumn(Word stream, Word back) {
        read(stream, buffer(), 1, Record::textSize, back);
        read(stream, buffer(), 4, Record::arguments, back + 20);
    }
};

void normalize_key(Query& q) {
    auto& c = q.c;
    const Word dest = q.normalized();
    Word written = 0, cursor = 0;
    while (c.u8(q.source + cursor)) {
        const Word at = q.source + cursor++;
        if (c.u8(at) == '{' || c.u8(at) == '}' || c.u8(at) == ' ') continue;
        Word ch;
        if (c.u8(at) == '\\' && c.u8(at + 1) == 'n') {
            ch = '\n';
            ++cursor;
        } else if (c.u8(at) == '\\' && c.u8(at + 1) == '"') {
            ch = '"';
            ++cursor;
        } else ch = c.u8(at);
        c.set(5, ch);
        c.put8(dest + written++, ch);
    }
    c.set(29, cursor);
    c.put8(dest + written, 0);
    // The trailing-space test reads one byte before an empty key.
    for (Word last = written - 1;; --last) {
        c.set(24, last);
        q.checkpoint(0x10728524);
        if (c.u8(dest + last) != ' ' || Signed(last) < 0) break;
        c.put8(dest + last, 0);
    }
}

bool find_cached_record(Query& q) {
    auto& c = q.c;
    const Record probe{q.local(0x60)};
    c.put32(probe.key(), 0);
    q.checkpoint(0x1072855c);
    const bool occupied = c.u32(probe.key()) != 0;
    c.put32(probe.pattern(), 0);
    c.put32(probe.translation(), 0);
    c.set(4, 0);
    if (occupied) {
        c.set(3, c.u32(probe.key()));
        q.storage<0x10773610>(0x10728578);
    }
    q.duplicate(probe.key(), q.normalized(), 0x10728580);
    const Word base = c.toc(-0x3590);
    const Word count = q.rowCount();
    q.args({probe.at, base, count, Record::size, c.toc(-0x3ea4)});
    q.owned<try_modern_stdlib_core>(0x10775600, 0x107285b4);
    const Record found{c.r(3)};
    c.set(25, found.at);
    if (found.at) {
        for (Word offset : {0, 4, 8}) {
            const Word dest = q.destination.at + offset;
            const Word previous = c.u32(dest);
            const Word text = c.u32(found.at + offset);
            c.set(24, text);
            const Word back = 0x107285d4 + offset * 15;
            if (previous) {
                c.set(3, c.u32(dest));
                q.storage<0x10773610>(back);
            }
            q.duplicate(dest, text, back + 8);
        }
        for (Word i = 0; i < Record::arguments; ++i) {
            c.set(4, c.u32(found.argument(i)));
            c.put32(q.destination.argument(i), c.r(4));
        }
        c.set(24, Record::arguments);
        if (q.indexOut) c.put32(q.indexOut, (found.at - c.toc(-0x3590)) / Record::size);
        c.set(27, 1);
    }
    q.release(probe.key(), 0x107286d8);
    q.checkpoint(0x107286d8);
    q.release(probe.pattern(), 0x107286ec);
    q.checkpoint(0x107286ec);
    q.release(probe.translation(), 0x10728700);
    return found.at != 0;
}

// A disk key has different escaping rules from the search key. Keep
// the repeated field loads and the signed 16-bit source cursor.
bool matches(Query& q) {
    auto& c = q.c;
    Word written = 0, cursor = 0;
    const auto at = [&] { return c.u32(q.destination.key()) + half(cursor); };
    while (c.u8(at())) {
        if (c.u8(at()) != ' ') {
            if (c.u8(at()) == '\\' && c.u8(at() + 1) == 'n') {
                c.put8(q.local(0x94) + written++, '\n');
                ++cursor;
            } else {
                c.set(5, c.u32(q.destination.key()));
                c.put8(q.local(0x94) + written++, c.u8(c.r(5) + half(cursor)));
            }
        }
        ++cursor;
    }
    c.set({{24, written}, {25, cursor}});
    c.put8(q.local(0x94) + written, 0);
    return q.equal(q.local(0x94), q.normalized(), 0x107288a8);
}

void readTranslation(Query& q, Word stream) {
    auto& c = q.c;
    q.readText(stream, q.destination.pattern(), 0x107288e0, Record::patternSize);
    Word column = 1;
    while (Signed(column) < Signed(q.column())) {
        c.set(24, column++);
        q.skipColumn(stream, 0x10728918);
    }
    c.set(24, column);
    q.readText(stream, q.destination.translation(), 0x1072896c);
    for (Word i = 0; i < Record::arguments; ++i) {
        const Word field = q.destination.argument(i);
        c.set(25, i);
        q.read(stream, field, 4, 1, 0x107289b0);
        // The four loads are independent, including on a short read.
        c.set(5, c.u32(field));
        const Word second = c.u32(field);
        c.set(7, c.u32(field));
        c.set(6, c.u32(field));
        c.set(4, (c.r(5) << 24) | ((second << 8) & 0xff0000) |
                       ((c.r(6) >> 8) & 0xff00) | (c.r(7) >> 24));
        c.put32(field, c.r(4));
    }
    c.set(25, Record::arguments);
    column = q.column() + 1;
    while (Signed(column) < Signed(q.languages())) {
        c.set(24, column++);
        q.skipColumn(stream, 0x10728a40);
    }
    c.set(24, column);
}

bool find_file_record(Query& q) {
    auto& c = q.c;
    const Word pool = c.r(26);
    q.args({c.toc(-0x3e90), pool + 0xd8});
    q.owned<try_modern_file_open>(0x10739de0, 0x10728710);
    const Word stream = c.r(3);
    c.set(28, stream);
    if (!stream) {
        compat::source_alert(q, pool, c.r(25), {0xd62, 0x40, 0x38, 0x10728730}, {0x92, 0x9e, 0xab});
        c.set(5, c.toc(-0x7bac));
        c.set(3, c.toc(-0x3e8c));
        c.put8(c.r(5), 0);
        q.copy(c.r(3), pool + 0xdb, 0x10728778);
        return false;
    }
    q.seek(stream, 12 + 4 * q.languages(), 0x10728798, 0);
    bool found = false;
    for (Word i = 0;; ++i) {
        c.set(29, i);
        if (Signed(i) >= Signed(q.rowCount()) || found) break;
        q.readText(stream, q.destination.key(), 0x107287d0);
        if (matches(q)) {
            readTranslation(q, stream);
            c.set(27, 1);
            found = true;
        } else q.seek(stream, Record::patternSize + (q.languages() - 1) * Record::columnSize, 0x10728a88);
    }
    q.close(stream, 0x10728aa8);
    return found;
}
} // namespace

void initialize_record(State& s, Port* port, Observer* observer) {
    CatalogueCall call(s, initialize_record_entry, port, observer);
    auto& c = call.c;
    const Record record{c.r(3)};
    c.set(4, 0);
    c.put32(record.key(), 0);
    c.put32(record.pattern(), 0);
    c.put32(record.translation(), 0);
    c.finish();
}

void current_language(State& s, Port* port, Observer* observer) {
    CatalogueCall call(s, current_language_entry, port, observer);
    call.c.set(3, call.language());
    call.c.finish();
}

void lookup(State& s, Port* port, Observer* observer) {
    Query q(s, port, observer);
    auto& c = q.c;
    q.save<24>();
    c.set(30, c.toc(-0x3ea0));
    c.set(31, q.destination.at);
    c.set(25, c.toc(-0x7ba8));
    c.set(28, q.indexOut);
    c.set(26, c.toc(-0x3e98));
    c.set({{27, 0}, {24, 0}, {29, 0}});
    q.push(0x510);
    normalize_key(q);
    const bool cached = c.u8(q.global(-0x359c)) == 1;
    q.finish<24>(0x510, cached ? find_cached_record(q) : find_file_record(q));
}
} // namespace cm::aot::localization_lookup
