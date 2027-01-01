#pragma once
#include "assignment.hpp"
#include "history.hpp"

namespace cm::aot::player_search {
struct Book {
    Word base;
    static constexpr Word bytes = 4 + 50 * History::size;
    Word row(Word index) const { return base + 4 + index * History::size; }
    void attach(Search& f, Word back) const {
        f.load(3, -0x6324);
        f.c.set({{4, base}, {5, 4}});
        f.invoke<0x10738d10>(back);
    }
};

struct Storage : Setup {
    using Setup::Setup;

    // BlockMoveData has a TOC restore at its continuation.
    void move(Word back, Word source, Word dest, Word size) {
        invoke<0x1077fc28>(back, {source, dest, size});
        c.set(2, c.u32(c.sp() + 20));
    }
    void dropResults(Assignment assignment, Word back) {
        if (present(keep(3, c.u32(assignment.results())))) {
            invoke<0x10775170>(back);
            c.put32(assignment.results(), keep(0, 0));
        }
    }
    void dropBook(Assignment assignment, Word back) {
        c.set(4, 1);
        invoke<0x102fe360>(back);
        c.put32(assignment.history(), keep(0, 0));
    }
    void terminate() {
        const Word running = load(4, -0x7bac);
        c.set({{0, 0}, {3, Word(-1)}});
        c.put8(running, 0);
    }
};

inline void copyBook(State& s, Port* port) {
    Storage f(s, 0x102fe0a0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Book book{f.keep(31, c.r(3))};
    const Word source = f.keep(3, c.r(4));
    f.save_link();
    c.set({{5, Book::bytes}, {4, book.base}});
    f.allocate_frame(0x40);
    f.move(0x102fe0c4, source, book.base, Book::bytes);
    book.attach(f, 0x102fe0d8);
    f.restore<31>(0x40, book.base);
}

inline void newBook(State& s, Port* port) {
    Search f(s, 0x102fe0f0, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Book book{f.keep(31, c.r(3))};
    c.set(6, 0);
    f.push(0x40);
    c.put32(book.base, c.r(4));
    c.set({{4, 0}, {3, Word(-1)}});
    // Six groups of eight, then two. Only the staff ID is initialized.
    for (Word i = 0; i <= 48; i += 8) {
        c.compare(0, f.keep(0, i), 42);
        if (i == 48) break;
        const Word first = book.row(i);
        c.set({{4, (i + 8) * History::size}, {5, first}, {6, i + 8}});
        for (Word j = 0; j < 8; ++j) c.put32(first + j * History::size, -1);
    }
    c.set(4, 48 * History::size);
    for (Word i = 48; ; ++i) {
        c.compare(0, f.keep(0, i), 50);
        if (i == 50) break;
        const Word offset = f.keep(0, 4 + i * History::size);
        c.set(6, i + 1);
        c.put32(book.base + offset, -1);
        c.set(4, (i + 1) * History::size);
    }
    book.attach(f, 0x102fe18c);
    f.restore<31>(0x40, book.base);
}

inline void changeClub(State& s, Port* port) {
    Storage f(s, 0x102f2e00, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word club = f.keep(31, c.r(4));
    f.spill(30);
    const Assignment assignment{f.keep(30, c.r(3))};
    const Word field = assignment.base + 0x194;
    f.push(0x40);
    if (f.present(f.keep(3, c.u32(assignment.history())))) {
        const Word previous = f.keep(0, c.u32(field));
        c.compare(0, Int(club), Int(previous));
        if (club != previous) f.dropBook(assignment, 0x102f2e3c);
    }
    c.put32(field, club);
    const Int id = f.keep(0, c.u32(field));
    c.compare(0, id, -1);
    if (id >= 0 && !f.present(f.keep(0, c.u32(assignment.history())))) {
        const Word book = f.keep(31, f.invoke<0x10773520>(0x102f2e68, {Book::bytes}));
        f.record(book);
        if (book) f.invoke<0x102fe0f0>(0x102f2e78, {book, c.u32(field)});
        c.put32(assignment.history(), book);
    }
    f.restore<30>(0x40);
}

inline void resetResults(State& s, Port* port) {
    Storage f(s, 0x102efc10, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    const Word release = f.keep(31, c.r(4));
    f.spill(30);
    const Assignment assignment{f.keep(30, c.r(3))};
    f.push(0x40);
    f.dropResults(assignment, 0x102efc3c);
    c.put32(assignment.base + 0x1f8, f.keep(0, 0));
    c.put32(assignment.base + 0x1fc, 0);
    c.put8(assignment.base + 0x2ac, 0);
    const Int club = f.keep(0, c.u32(assignment.base + 0x194));
    c.compare(0, club, -1);
    if (club >= 0 && f.flag(release) && f.present(f.keep(0, c.u32(assignment.history())))) {
        c.set({{0, Word(-1)}, {4, 1}});
        c.put32(assignment.base + 0x194, -1);
        c.set(3, c.u32(assignment.history()));
        f.dropBook(assignment, 0x102efc88);
    }
    f.restore<30>(0x40, 1);
}

inline void copyAssignment(State& s, Port* port) {
    Storage f(s, 0x102f7550, port);
    auto& c = f.c;
    f.save<32>();
    f.spill(31);
    f.load(31, -0x5078);
    f.spill(30);
    f.load(30, -0x7ba8);
    f.spill(29);
    const Assignment from{f.keep(29, c.r(4))};
    f.spill(28);
    const Assignment to{f.keep(28, c.r(3))};
    f.push(0x70);
    f.dropResults(to, 0x102f758c);
    if (f.present(f.keep(3, c.u32(to.history())))) f.dropBook(to, 0x102f75a8);
    f.move(0x102f75c0, from.base, to.base, 688);
    const Int capacity = f.keep(0, c.u32(to.base + 0x1f8));
    c.compare(0, capacity, 0);
    if (capacity > 0) {
        c.put32(to.results(), f.invoke<0x10775130>(0x102f75d8, {Word(capacity) * 48}));
        if (!f.present(f.keep(0, c.u32(to.results())))) {
            f.alert(0x1255, 0x102f7600);
            f.terminate();
            f.invoke<0x1076f7d0>(0x102f7644);
        }
        const Int used = f.keep(0, c.u32(to.base + 0x1fc));
        c.compare(0, used, 0);
        if (used > 0) {
            const Word bytes = f.keep(5, Word(used) * 48);
            const Word source = f.keep(3, c.u32(from.results()));
            f.move(0x102f7660, source, c.u32(to.results()), bytes);
        }
    }
    if (f.present(f.keep(0, c.u32(to.history())))) {
        const Word book = f.keep(30, f.invoke<0x10773520>(0x102f7678, {Book::bytes}));
        f.record(book);
        if (book) f.invoke<0x102fe0a0>(0x102f7688, {book, c.u32(from.history())});
        c.put32(to.history(), book);
    }
    f.restore<28>(0x70);
}
} // namespace cm::aot::player_search
