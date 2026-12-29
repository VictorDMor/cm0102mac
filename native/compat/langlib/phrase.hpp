#pragma once
#include "compat/langlib/records.hpp"
#include "engine/localization/inflection.hpp"

namespace cm::aot::langlib {
namespace grammar = cm::engine::localization;
struct Phrase : LanguageCall {
    guest::Cpu& c = cpu;
    const Word caller = c.lr();
    bool directResult = false;
    bool emptyPossessive = false;
    explicit Phrase(State& s, Port* port) : LanguageCall(s, 0x10728ac0, port) {}
    Word prefix() const { return c.sp() + 0x8d8; }
    Word suffix() const { return c.sp() + 0x260; }
    Word name() const { return c.sp() + 0x488; }
    Word stem() const { return c.sp() + 0x6b0; }
    Word output() const { return c.r(18); }
    Word pool(Word offset) const { return c.r(30) + offset; }
    Word language() const { return c.u8(c.r(2) - 0x35ac); }
    int gender() const { return std::int8_t(c.r(27)); }
    int ending() const { return std::int8_t(c.r(25)); }
    bool before(Word key, Word back) { return equal(c.r(28), pool(key), back); }
    bool after(Word key, Word back) { return equal(c.r(24), pool(key), back); }
    Word find(Word source, Word key, Word back) {
        c.set({{3, source}, {4, pool(key)}});
        return string<0x1077dda0>(back);
    }
    Word length(Word source, Word back) {
        c.set(3, source);
        return string<0x1077dbd0>(back);
    }
    void format(Word dest, Word key, Word back, std::initializer_list<Word> args = {}) {
        c.set({{3, dest}, {4, pool(key)}});
        unsigned i = 5;
        for (Word arg : args) c.set(i++, arg);
        auto& s = c.s;
        service<0x1077b720, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }
    void convert(Word at, Word table) {
        const Word ch = c.u8(at);
        c.put8(at, ch == 0xff ? ch : c.u8(table + ch));
    }
    void capitalize() { convert(name(), c.r(19)); }
    void lower() {
        c.set(31, 0);
        while (c.u8(name() + c.r(31))) {
            convert(name() + c.r(31), c.r(26));
            c.set(31, c.r(31) + 1);
        }
    }
    bool caseMarker(Word first, Word all, bool nordic = false) {
        if (before(0x37d, first)) {
            capitalize();
            return true;
        }
        if (!before(0x3a0, all)) return false;
        if (nordic && (equal(name(), pool(0x3a6), all + 20) || equal(name(), pool(0x3ab), all + 40)
                       || equal(name(), pool(0x3b0), all + 60))) return false;
        lower();
        return true;
    }
    bool decline(Word owner, Word first, std::span<const Word> keys) {
        const Word columns = Word(keys.size() / 2);
        Word back = first;
        for (Word i = 0; i < keys.size(); ++i) {
            const bool upper = i < columns;
            if (before(keys[i], back)) {
                c.set({{3, name()}, {4, 1 + i % columns}});
                owned<try_modern_langlib>(owner, back + 20);
                if (upper) capitalize();
                return true;
            }
            back += upper ? 0x48 : 0x24;
        }
        return false;
    }
    bool hasName() {
        c.set(31, 0);
        while (c.u8(name() + c.r(31))) c.set(31, c.r(31) + 1);
        c.compare(0, int(c.r(31)), 0);
        return c.r(31) != 0;
    }
    bool possessive(Word first) { return after(0x383, first) || after(0x385, first + 20); }
    bool endsInS() const { return grammar::endsInS(c.u8(name() + c.r(31) - 1)); }
    void clearUnknown(Word marker, Word back) {
        if (c.u8(marker)) copy(marker, pool(0x2a1), back);
    }

    // Dispatch through the live tables. If a table has been redirected out
    // of this selection, let the continuation return through the saved frame.
    struct Resumed {};
    [[noreturn]] void redirect(Word target) {
        resume(target, caller);
        throw Resumed{};
    }
    bool letter(Word at, Word low, Word range, int slot, Word yes, Word no) {
        const Word ch = Word(std::int8_t(c.u8(at)));
        const Word index = ch - low;
        c.set(3, ch);
        c.compare_logical(0, index, range);
        if (index > range) return false;
        const Word target = jump(slot, index);
        if (target == yes) return true;
        if (target == no) return false;
        redirect(target);
    }
    void article(int slot, Word low, Word range, Word first, Word a, Word b) {
        const bool useFirst = letter(name(), low, range, slot, first, first + 16);
        format(prefix(), useFirst ? a : b, first + (useFirst ? 12 : 28));
    }
    bool britishOrDutch(bool dutch);
    bool nordic(Word lang);
    bool nordicPossessive(Word table, Word base, int slot, bool danish);
    bool frenchPrefix();
    void contract();
    void select(const Form&, Forms, bool);
    bool apply(Forms group, bool isPrefix);
    bool localized(Word lang);
    Word compose();
};
} // namespace cm::aot::langlib
