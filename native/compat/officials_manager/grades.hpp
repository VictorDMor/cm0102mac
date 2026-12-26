#pragma once
#include "call.hpp"

namespace cm::aot::officials_manager {
// The match thread submits an eight-byte grade. Each subsequent write can
// change either the source id or the manager's current record array.
class GradeBook {
    guest::Cpu& c;
    Manager manager;
    MatchGrade match;
public:
    explicit GradeBook(guest::Cpu& cpu) : c(cpu), manager{c.r(3)}, match{c.r(4)} {}
    Record row(unsigned base, unsigned result) const {
        const Word id = c.u32(match.id());
        c.set(0, id);
        c.set(base, c.u32(manager.grades()));
        const Word offset = id * Record::bytes;
        c.set(0, offset);
        c.set(result, c.r(base) + offset);
        return {c.r(result)};
    }
    void accumulate(Word source, Word (Record::*field)() const) const {
        const Word id = c.u32(match.id());
        c.set(5, id);
        const auto value = c.i8(source);
        c.set({{0, std::uint8_t(value)}, {5, id * Record::bytes}});
        const Record record{c.u32(manager.grades()) + c.r(5)};
        c.set({{0, Word(value)}, {6, record.at}});
        const Word destination = (record.*field)();
        const Signed prior = c.i16(destination);
        c.set({{5, Word(prior)}, {0, Word(prior + value)}});
        c.put16(destination, c.r(0));
    }
};

inline void update_average(guest::Cpu& c, Record record, Word count) {
    // Rebuild the two signed conversion operands in their original
    // scratch slots. The second load must see the low word just written.
    guest::Fpu fp(c);
    const Word total = c.i16(record.total());
    constexpr Word exponent = 0x43300000, sign_bit = 0x80000000;
    c.set({{4, total}, {3, exponent}, {0, count ^ sign_bit}});
    c.set(5, c.toc(slot::constants));
    c.set(4, total ^ sign_bit);
    c.put32(c.sp() - 8, exponent);
    c.set_f(2, c.f64(c.r(5) + 8));
    c.put32(c.sp() - 4, c.r(4));
    c.set_f(0, c.f64(c.sp() - 8));
    c.put32(c.sp() - 12, c.r(0));
    c.set_f(1, fp.fsubs(c.f(0), c.f(2)));
    c.put32(c.sp() - 16, exponent);
    c.set_f(0, c.f64(c.sp() - 16));
    const auto matches = fp.fsubs(c.f(0), c.f(2));
    c.set_f(0, fp.fdivs(c.f(1), matches));
    c.put_f32(record.average(), float(c.f(0)));
}

inline void post_grade(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::post_grade, dispatch);
    auto& c = call.cpu;
    const Manager manager{c.r(3)};
    const MatchGrade grade{c.r(4)};
    c.set(7, c.u32(manager.grades()));
    if (!call.present(c.r(7)) || !call.present(grade.at)) return c.finish();
    const Signed id = c.i32(grade.id());
    c.set(6, id);
    c.compare(0, id, 0);
    if (id < 0) return c.finish();
    c.set(5, c.toc(slot::count));
    c.set(0, c.u32(c.r(5)));
    c.compare(0, id, Signed(c.r(0)));
    if (id >= Signed(c.r(0))) return c.finish();

    const GradeBook book(c);
    c.set(5, Word(id) * Record::bytes);
    c.set(0, c.u8(grade.flags()));
    const Record first{c.r(7) + c.r(5)};
    c.set(6, first.at);
    c.set(5, c.u8(first.flags()));
    c.set(0, c.r(5) + c.r(0));
    c.put8(first.flags(), c.r(0));
    book.accumulate(grade.points(), &Record::points);
    book.accumulate(grade.grade(), &Record::total);

    const auto last = book.row(5, 5);
    c.set(6, c.u8(grade.grade()));
    c.put8(last.last(), c.r(6));
    const auto played = book.row(5, 6);
    c.set(5, c.i16(played.matches()));
    c.set(0, c.r(5) + 1);
    c.put16(played.matches(), c.r(0));

    const auto final = book.row(3, 6);
    const Signed count = c.i16(final.matches());
    c.set({{5, Word(count)}, {0, Word(count)}});
    call.record(count);
    if (count) update_average(c, final, count);
    c.finish();
}

inline void reset_grades(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::reset_grades, dispatch);
    auto& c = call.cpu;
    if (!call.present(c.r(4))) return c.finish();
    const GradeBook book(c);
    c.set(0, c.u32(Official{c.r(4)}.id()));
    c.set(7, 0);
    c.set(5, c.toc(slot::defaults));
    c.set(0, c.r(0) * Record::bytes);
    c.set(6, c.u32(Manager{c.r(3)}.grades()));
    c.set_f(0, c.f32(c.r(5)));
    c.set(5, c.r(6) + c.r(0));
    c.put8(Record{c.r(5)}.flags(), 0);
    c.put16(book.row(5, 5).points(), 0);
    c.put16(book.row(5, 5).total(), 0);
    c.put16(book.row(5, 5).matches(), 0);
    c.put_f32(book.row(3, 3).average(), float(c.f(0)));
    c.finish();
}

inline void last_grade(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::last_grade, dispatch);
    auto& c = call.cpu;
    if (!call.present(c.r(4))) {
        c.set(3, rules::missing_official_grade);
    } else {
        c.set(0, c.u32(Official{c.r(4)}.id()));
        c.set(4, 7);
        c.set(3, c.u32(Manager{c.r(3)}.grades()));
        c.set(0, c.r(0) * Record::bytes);
        const Record record{c.r(3) + c.r(0)};
        c.set(3, record.at);
        const auto stored = c.u8(record.last());
        c.set(0, std::int8_t(stored));
        c.compare(0, Signed(c.r(0)), -1);
        const Word value = rules::last_grade(stored);
        c.set({{4, value}, {3, value}});
    }
    c.finish();
}

inline void average_grade(State& s, SemanticDependencyDispatch* dispatch) {
    Call call(s, entry::average_grade, dispatch);
    auto& c = call.cpu;
    if (call.present(c.r(4))) GradeBook(c).row(3, 3);
    else c.set(3, c.toc(slot::defaults));
    c.set_f(1, c.f32(Record{c.r(3)}.average()));
    c.finish();
}
} // namespace cm::aot::officials_manager
