#include "file_open_adapter.hpp"
#include "qsort4x_adapter.hpp"
#include "compat/langlib/catalogue.hpp"

namespace cm::aot::localization_catalog {
using namespace langlib;

void release_catalog(State& s, Port* port, Observer* observer) {
    CatalogueCall call(s, release_catalog_entry, port, observer);
    auto& c = call.c;
    call.save<32>();
    call.push(0x40);
    const Word records = c.toc(-0x3590);
    c.compare_logical(0, records, 0);
    if (records) {
        c.set(3, c.toc(-0x3590));
        c.set(4, c.toc(-0x5bc8));
        call.storage<0x107734a0>(0x10726ce4);
        c.put32(call.global(-0x3590), 0);
    }
    c.put8(call.global(-0x35ac), 0xff);
    call.restore<32>(0x40);
}

void destroy_record(State& s, Port* port, Observer* observer) {
    CatalogueCall call(s, destroy_record_entry, port, observer);
    auto& c = call.c;
    const Record record{c.r(3)};
    const auto disposal = std::int16_t(c.r(4));
    call.save<32>();
    call.spill(31);
    c.set(31, c.r(4));
    call.spill(30);
    c.set(30, record.at);
    call.record(record.at);
    call.push(0x40);
    if (record.at) {
        call.release(record.key(), 0x10726d44);
        call.release(record.pattern(), 0x10726d58);
        call.release(record.translation(), 0x10726d6c);
        call.record(Word(disposal));
        if (disposal > 0) {
            c.set(3, record.at);
            call.storage<0x107735a0>(0x10726d7c);
        }
    }
    call.restore<30>(0x40, record.at);
}

void language_availability(State& s, Port* port, Observer* observer) {
    CatalogueCall call(s, language_availability_entry, port, observer);
    auto& c = call.c;
    const auto requested = std::int8_t(c.r(3));
    call.save<32>();
    call.spill(31);
    const Word ids = c.toc(-0x3e9c);
    c.set(5, ids);
    call.spill(30);
    const Word message = c.toc(-0x7ba8);
    c.set(30, message);
    call.save_link();
    const Word pool = c.toc(-0x3e98);
    c.set(31, pool);
    call.allocate_frame(0x70);
    bool available = false;
    if (call.language() == 0xff) {
        compat::source_alert(call, pool, message, {0x183, 0x40, 0x38, 0x10726de8}, {0x92, 0x9e, 0xab});
        c.set(5, c.toc(-0x7bac));
        c.set(3, c.toc(-0x3e8c));
        c.put8(c.r(5), 0);
        call.copy(c.r(3), pool + 0xb1, 0x10726e30);
    } else {
        for (Word i = 0;; ++i) {
            c.set(6, i);
            const auto count = Signed(c.toc(-0x35a4));
            c.compare(0, Signed(i), count);
            if (Signed(i) >= count) break;
            const auto id = std::int8_t(c.u8(ids+i));
            c.set(4, Word(id));
            c.compare(0, id, requested);
            if (id == requested) {
                available = true;
                break;
            }
        }
    }
    call.restore<30>(0x70, available);
}

namespace {
struct Reader : CatalogueCall {
    const Word requested = c.r(3), showProgress = c.r(4);
    Word buffer, progress, ids, flag, message, pool, destructor, error, stream = 0;
    bool swap = false;

    Reader(State& state, Port* port, Observer* observer)
        : CatalogueCall(state, initialize_catalog_entry, port, observer) {
        save<18>();
        c.set(29, buffer = c.toc(-0x3ea0));
        c.set(27, requested);
        c.set(21, progress = c.toc(-0x7bb0));
        c.set(24, showProgress);
        c.set(26, ids = c.toc(-0x3e9c));
        c.set(18, flag = c.toc(-0x7bac));
        c.set(22, message = c.toc(-0x7ba8));
        c.set(25, pool = c.toc(-0x3e98));
        c.set(20, destructor = c.toc(-0x5bc8));
        c.set(19, error = c.toc(-0x3e8c));
        push(0x1e0);
    }

    void discard(Word back) {
        if (!c.toc(-0x3590)) return;
        args({c.toc(-0x3590), destructor});
        storage<0x107734a0>(back);
        c.put32(global(-0x3590), 0);
    }
    void report(compat::AlertSite site, Word detail) {
        compat::source_alert(*this, pool, message, site, {0x92, 0x9e, 0xab});
        c.put8(flag, 0);
        copy(error, pool + detail, site.split_return + 0x44);
    }
    void readWord(Word at, Word back) {
        read(stream, at, 4, 1, back);
        if (!swap) return;
        const Word second = c.u32(at);
        c.set(3, c.u32(at));
        c.set(4, c.u32(at));
        c.set(5, c.u32(at));
        c.put32(at, reverse(second, c.r(3), c.r(4), c.r(5)));
    }
    // Four distinct reads, in the order observed by the file reader.
    static Word reverse(Word second, Word first, Word third, Word last) {
        return (first << 24) | ((second << 8) & 0xff0000) | ((third >> 8) & 0xff00) | (last >> 24);
    }
    void readCounts() {
        read(stream, global(-0x3594), 4, 1, 0x107270f4);
        read(stream, global(-0x3598), 4, 1, 0x10727108);
        if (!swap) return;
        const Word rows = rowCount(), cols = languages();
        c.set(7, rowCount());
        c.set(3, languages());
        c.set(8, rowCount());
        c.set(4, languages());
        c.set(9, rowCount());
        c.set(5, languages());
        c.set(6, reverse(rows, c.r(7), c.r(8), c.r(9)));
        c.put32(global(-0x3594), c.r(6));
        c.put32(global(-0x3598), reverse(cols, c.r(3), c.r(4), c.r(5)));
    }
    void replaceText(Word field, Word back) {
        release(field, back);
        c.set(3, buffer);
        const Word length = string<0x1077dbd0>(back + 8);
        c.set(3, length + 1);
        c.put32(field, storage<0x107735f0>(back + 20));
        copy(c.u32(field), buffer, back + 36);
    }
    void loadText(Word index, Word fieldOffset, Word size, Word back) {
        read(stream, buffer, 1, size, back);
        const Record dest = row(index);
        c.set(18, dest.at);
        replaceText(dest.at + fieldOffset, back + 32);
    }
    void skip(Word back) {
        read(stream, buffer, 1, Record::textSize, back);
        read(stream, buffer, 4, Record::arguments, back+20);
    }
    void report_catalog_progress(Word done, Word back) {
        args({progress, local(0xe0), done, rowCount(), ~Word{}});
        external(0x10743120, back);
    }
};

// A v2 file can advertise the two English columns even though the
// chooser hides them. Keep the physical index of the last matching ID.
void read_language_ids(Reader& q) {
    auto& c = q.c;
    q.readCounts();
    const Word count = q.global(-0x35a4);
    c.put32(q.global(-0x35a0), ~Word{});
    c.put32(count, 0);
    for (Word i = 0;; ++i) {
        c.set(31, i);
        if (Signed(i) >= Signed(q.languages())) break;
        q.readWord(q.local(0x38), 0x10727184);
        const Word version = c.u32(q.local(0x3c));
        c.set(4, c.u32(q.local(0x38)));
        c.put8(q.ids + c.u32(count), c.r(4));
        if (version == 2 && (!c.u32(q.local(0x38)) || c.u32(q.local(0x38)) == 1)) continue;
        const Word id = c.u8(q.ids + c.u32(count));
        if (id == std::uint8_t(q.requested)) c.put32(q.global(-0x35a0), i);
        c.put32(count, c.u32(count) + 1);
    }
}

void remove_key_braces(Reader& q, Word index) {
    auto& c = q.c;
    const auto key = [&] { return c.u32(q.row(index).key()); };
    Word written = 0;
    for (Word i = 0; c.u8(key()+i); ++i) {
        if (c.u8(key()+i) == '{' || c.u8(key()+i) == '}') continue;
        // The two row pointers are sampled before the read, even if
        // compaction writes to the same address.
        const Record src = q.row(index);
        const Record dest = q.row(index);
        c.set(8, src.at - index * Record::size);
        c.set(6, dest.at - index * Record::size);
        c.set(7, c.u8(c.u32(src.key()) + i));
        c.put8(c.u32(dest.key()) + written++, c.r(7));
    }
    c.put8(key() + written, 0);
}

void normalize_catalog_key(Reader& q, Word index) {
    auto& c = q.c;
    Word i = 0, written = 0;
    auto at = [&] { return c.u32(q.row(index).key()) + half(i); };
    while (c.u8(at())) {
        if (c.u8(at()) != ' ') {
            if (c.u8(at()) == '\\' && c.u8(at()+1) == 'n') {
                c.put8(q.buffer + written++, '\n');
                ++i;
            } else {
                const Word base = c.toc(-0x3590);
                c.set(5, base);
                c.put8(q.buffer + written++, c.u8(c.u32(base + index * Record::size) + half(i)));
            }
        }
        ++i;
    }
    c.set(19, i);
    const Record dest = q.row(index);
    c.set(4, 0);
    c.put8(q.buffer + written, 0);
    c.set(18, dest.at);
    q.replaceText(dest.key(), 0x107277e8);
}

void readArguments(Reader& q, Word index) {
    auto& c = q.c;
    for (Word i = 0; i < Record::arguments; ++i) {
        c.set(19, i);
        q.read(q.stream, q.row(index).argument(i), 4, 1, 0x107275b0);
        if (!q.swap) continue;
        // Progress callbacks and reads can change the live catalogue.
        const Record a = q.row(index), b = q.row(index);
        c.set(18, c.toc(-0x3590));
        const Record d = q.row(index);
        c.set(5, c.toc(-0x3590));
        c.set(9, c.u32(a.argument(i)));
        const Word second = c.u32(b.argument(i));
        c.set(8, d.at);
        c.set(10, index * Record::size);
        const Word third = c.u32(Record{c.r(18) + index * Record::size}.argument(i));
        c.set(7, c.u32(d.argument(i)));
        c.set(6, Reader::reverse(second, c.r(9), third, c.r(7)));
        c.set(4, i);
        c.put32(Record{c.r(5) + index * Record::size}.argument(i), c.r(6));
    }
    c.set(19, Record::arguments);
}

void read_catalog_row(Reader& q, Word index) {
    auto& c = q.c;
    q.loadText(index, 0, Record::textSize, 0x107273a4);
    q.loadText(index, 4, Record::patternSize, 0x107273fc);
    remove_key_braces(q, index);
    Word column = 1;
    while (Signed(column) < Signed(q.column())) {
        c.set(18, column++);
        q.skip(0x10727500);
    }
    c.set(18, column);
    q.loadText(index, 8, Record::textSize, 0x10727538);
    readArguments(q, index);
    column = q.column()+1;
    while (Signed(column) < Signed(q.languages())) {
        c.set(18, column++);
        q.skip(0x10727684);
    }
    c.set(18, column);
    if (byte(q.showProgress) && (index % 250 == 0 || index == q.rowCount() - 1))
        q.report_catalog_progress(index+1, 0x107276fc);
    normalize_catalog_key(q, index);
}

bool cache(Reader& q) {
    auto& c = q.c;
    const Word rows = q.rowCount();
    c.set({{26, rows}, {27, 0}, {3, rows * Record::size + 16}});
    Word records = q.storage<0x107735f0>(0x10727290);
    c.set(23, records);
    if (records) {
        c.set(27, 1);
        q.args({records, c.toc(-0x5bcc), q.destructor, Record::size, rows});
        records = q.storage<0x10773150>(0x107272b4);
        c.set(23, records);
    }
    c.put32(q.global(-0x3590), records);
    if (!c.toc(-0x3590)) {
        q.report({0x20e, 0x60, 0x40, 0x107272ec}, 0x13d);
        q.discard(0x10727348);
        c.put8(q.global(-0x35ac), 0xff);
        return false;
    }
    if (byte(q.showProgress)) q.report_catalog_progress(0, 0x10727388);
    for (Word i = 0;; ++i) {
        c.set(31, i);
        if (Signed(i) >= Signed(q.rowCount())) break;
        read_catalog_row(q, i);
    }
    q.args({c.toc(-0x3590), q.rowCount(), Record::size, c.toc(-0x3ea4)});
    if (q.observer) q.observer->before_dependency(c.s, 0x1072782c, 0x10768300);
    q.owned<try_modern_qsort4x>(0x10768300, 0x10727830);
    return true;
}

Word load_catalog(Reader& q) {
    auto& c = q.c;
    if (q.language() == 0xff) {
        q.report({0x1a7, 0xc0, 0x58, 0x10726ef0}, 0xb1);
        return 0;
    }
    if (byte(q.showProgress)) {
        q.args({q.local(0xe0), q.pool+0xc6});
        q.owned<try_modern_localization_format>(0x10727890, 0x10726f50);
    } else c.put8(q.local(0xe0), 0);
    q.discard(0x10726f74);
    c.set(3, c.toc(-0x3e90));
    c.put8(q.global(-0x35ac), 0xff);
    c.set(4, q.pool+0xd8);
    q.owned<try_modern_file_open>(0x10739de0, 0x10726f90);
    q.stream = c.r(3);
    c.set(30, q.stream);
    if (!q.stream) {
        q.report({0x1b8, 0xa0, 0x50, 0x10726fb0}, 0xdb);
        return 0;
    }
    q.external(0x107464d0, 0x10727004);
    q.swap = c.r(3) != 0xf1fffff1;
    c.set(28, !q.swap);
    q.readWord(q.local(0x3c), 0x10727030);
    if (c.u32(q.local(0x3c)) != 1 && c.u32(q.local(0x3c)) != 2) {
        q.report({0x1c8, 0x80, 0x48, 0x1072708c}, 0xf8);
        q.close(q.stream, 0x107270d8);
        return 0;
    }
    read_language_ids(q);
    if (q.column() == ~Word{}) {
        q.copy(q.error, q.pool+0x114, 0x10727230);
        q.close(q.stream, 0x10727238);
        const auto available = c.toc(-0x35a4);
        c.compare(0, Signed(available), 0);
        if (!available) return 0;
        const Word first = c.u8(q.ids);
        q.args({c.u8(q.ids), q.showProgress});
        c.put8(q.global(-0x35ac), first);
        q.owned<try_modern_localization_catalog>(initialize_catalog_entry, 0x10727258);
        return c.r(3);
    }
    const bool preload = c.u8(q.global(-0x359c)) == 1;
    c.put8(q.global(-0x35ac), q.requested);
    const bool success = !preload || !byte(q.requested) || cache(q);
    q.close(q.stream, success ? 0x10727838 : 0x10727360);
    if (success) q.external(0x1076fa20, 0x1072783c);
    return success;
}
} // namespace

void initialize_catalog(State& s, Port* port, Observer* observer) {
    Reader reader(s, port, observer);
    reader.finish<18>(0x1e0, load_catalog(reader));
}
} // namespace cm::aot::localization_catalog
