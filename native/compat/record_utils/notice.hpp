#pragma once
#include "call.hpp"
#include "layout.hpp"
#include "date_adapter.hpp"
#include "compat/news/word.hpp"

// A news item carries each field as one word. Its cursor is a byte in
// the caller. Every call publishes the next index before accessing the
// record. NEWS owns validation of each previous index, including wrap.
namespace cm::aot::record_utils::notice {
struct Returns {
    Word write, read;
};
struct DateReturns {
    Returns day, year;
    Word construct, temporary;
    bool last;
};
struct Stream {
    Call& call;
    Word item, cursor;
    void advance() const {
        auto& c = call.cpu;
        c.set(0, c.r(4) + 1);
        c.put8(cursor, c.r(0));
    }
};

struct Writer : Stream {
    void put(Word back, auto value) const {
        auto& c = call.cpu;
        c.set(4, c.u8(cursor));
        c.set(3, item);
        advance();
        c.set(5, Word(value(c)));
        news::PayloadWord::write(call, back);
    }
    void word(Word field, Returns pc) const {
        put(pc.write, [=](guest::Cpu& c) { return c.u32(field); });
    }
    void number(Word field, Returns pc) const {
        put(pc.write, [=](guest::Cpu& c) { return c.i16(field); });
    }
    void small(Word field, Returns pc) const {
        put(pc.write, [=](guest::Cpu& c) { return c.i8(field); });
    }
    void date(Word field, DateReturns pc) const {
        number(field, pc.day);
        put(pc.year.write, [=](guest::Cpu& c) { return c.u16(field + 2); });
    }
};
struct Reader : Stream {
    void get(Word back) const {
        call.cpu.set(4, call.cpu.u8(cursor));
        advance();
        news::PayloadWord::read(call, back);
    }
    void take(Word back, auto store) const {
        auto& c = call.cpu;
        get(back);
        store(c, c.r(3));
        c.set(3, item);
    }
    void word(Word field, Returns pc) const {
        take(pc.read, [=](guest::Cpu& c, Word value) { c.put32(field, value); });
    }
    void number(Word field, Returns pc) const {
        take(pc.read, [=](guest::Cpu& c, Word value) { c.put16(field, value); });
    }
    void small(Word field, Returns pc) const {
        take(pc.read, [=](guest::Cpu& c, Word value) { c.put8(field, value); });
    }
    void date(Word field, DateReturns pc) const {
        auto& c = call.cpu;
        get(pc.day.read);
        c.set(4, c.u8(cursor));
        c.set(26, std::uint16_t(c.r(3)));
        c.set(3, item);
        advance();
        news::PayloadWord::read(call, pc.year.read);
        const Word date = c.sp() + pc.temporary;
        c.set({{5, std::uint16_t(c.r(3))}, {3, date}, {4, Word(std::int16_t(c.r(26)))}});
        call.owned<try_modern_date>(0x107156b0, pc.construct);
        DateField{field}.copy(c, date, [&] { c.set(3, pc.last ? 1u : item); });
    }
};

// One order for both directions. The date flag is reconstructed by
// DATE from the two stored words. Padding never enters the message.
inline void transfer(const auto& io, MatchRecord row) {
    io.date(row.at + row.date, {{0x1030ddcc, 0x1030dfd4}, {0x1030dde4, 0x1030dfec}, 0x1030dffc, 0x38, false});
    io.word(row.at + row.competition, {0x1030ddfc, 0x1030e028});
    io.number(row.at + row.number, {0x1030de14, 0x1030e040});
    io.number(row.at + row.round, {0x1030de2c, 0x1030e058});
    io.small(row.at + row.venue, {0x1030de48, 0x1030e070});
    io.word(row.at + row.club, {0x1030de60, 0x1030e088});
    io.word(row.at + row.opponent, {0x1030de78, 0x1030e0a0});
    io.small(row.at + row.scored, {0x1030de94, 0x1030e0b8});
    io.small(row.at + row.conceded, {0x1030deb0, 0x1030e0d0});
    io.word(row.at + row.stadium, {0x1030dec8, 0x1030e0e8});
}
inline void transfer(const auto& io, PersonRecord row) {
    io.word(row.at + row.first, {0x1030e20c, 0x1030e394});
    io.word(row.at + row.last, {0x1030e224, 0x1030e3ac});
    io.word(row.at + row.common, {0x1030e23c, 0x1030e3c4});
    io.word(row.at + row.id, {0x1030e254, 0x1030e3dc});
    io.date(row.at + row.born, {{0x1030e26c, 0x1030e3f4}, {0x1030e284, 0x1030e40c}, 0x1030e41c, 0x38, true});
}
inline void transfer(const auto& io, DatedTotal row) {
    io.word(row.at + row.total, {0x1030e54c, 0x1030e6c4});
    io.date(row.at + row.from, {{0x1030e564, 0x1030e6dc}, {0x1030e57c, 0x1030e6f4}, 0x1030e704, 0x40, false});
    io.date(row.at + row.until, {{0x1030e594, 0x1030e730}, {0x1030e5ac, 0x1030e748}, 0x1030e758, 0x38, true});
}
} // namespace cm::aot::record_utils::notice
