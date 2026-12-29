#include "compat/langlib/catalogue.hpp"

namespace cm::aot::localization_format {
using namespace langlib;
namespace {
struct Formatter : CatalogueCall {
    Word pool, suffix, prefix, parts, scratch;
    Word argument = 0, input, fallback = 1, inside = 0, list;
    Word length = 0, written = 0, position = 0, previous = ' ', output;

    Formatter(State& state, Port* port, Observer* observer)
        : CatalogueCall(state, format_phrase_entry, port, observer), list(c.r(22)) {
        save<17>();
        suffix = c.toc(-0x3eb0);
        prefix = c.toc(-0x3eac);
        parts = c.toc(-0x3ea8);
        scratch = c.toc(-0x3ea0);
        pool = c.toc(-0x3e98);
        push(0x5e0);
        // Publish the variadic arguments in the caller's parameter area.
        for (unsigned reg = 4; reg <= 10; ++reg) c.put32(local(0x5fc + 4 * (reg-4)), c.r(reg));
        c.set(4, 0);
        c.put32(record().key(), 0);
        c.put32(record().pattern(), 0);
        c.put32(record().translation(), 0);
        for (;;) {
            c.set(4, c.u32(local(0x5fc)));
            if (c.u8(c.r(4)+position) != ' ') break;
            c.put8(c.r(3)+position++, ' ');
        }
        const auto selected = language();
        output = c.r(3)+position;
        input = c.u32(local(0x5fc))+position;
        if (selected != 0xff && language()) {
            publish();
            args({record().at, input, 0});
            owned<try_modern_localization_lookup>(0x10728400, 0x10727960);
            if (byte(c.r(3)) && c.u8(c.u32(record().translation()))) fallback = 0;
        }
    }
    Record record() const { return {local(0x4c)}; }
    bool placeholders() const { return c.toc(-0x35a8) != 0; }
    Word modifier(Word index) const { return local(0x38)+2*index; }
    Word binding() const { return c.u32(record().argument(argument)); }
    Word translation() const { return c.u32(record().translation()) + position; }
    Word source() const { return input + position; }
    Word next() {
        const auto value = c.u32(list);
        list += 4;
        return value;
    }
    void publish() {
        c.set({{17, pool}, {18, argument}, {19, input}, {20, fallback}, {21, inside}, {22, list},
               {23, length}, {24, written}, {25, position}, {26, suffix}, {27, prefix}, {28, parts},
               {29, scratch}, {30, previous}, {31, output}});
    }
    void variadic(Word dest, Word pattern, Word back) {
        publish();
        args({dest, pattern, list});
        auto& s = c.s;
        service<0x1077b6f0, try_modern_formatted_output, formatted_output_entries>(
            back, s.formatted_output_original, s.formatted_output_entry_original,
            s.formatted_output_original_resume, s.formatted_output_observer);
    }
    Word substitute(Word back) {
        publish();
        owned<try_modern_langlib>(0x10728ac0, back);
        return c.r(3);
    }
    void complete() {
        pool = output;
        publish();
        release(record().key(), 0x107283b8);
        release(record().pattern(), 0x107283cc);
        release(record().translation(), 0x107283e0);
        finish<17>(0x5e0, output);
    }
};

void collect_bindings(Formatter& f) {
    auto& c = f.c;
    if (!f.placeholders()) f.list = f.local(0x600);
    for (Word i = 0; i < Record::arguments; ++i) {
        c.put8(f.modifier(i), 0xff);
        c.put8(f.modifier(i)+1, 0xff);
    }
    c.set({{4, ~Word{}}, {5, ~Word{}}});
    for (f.position = 0; c.u8(f.source()); ++f.position) {
        if (c.u8(f.source()) == '<') ++f.argument;
        if (c.u8(f.source()) != '{' && c.u8(f.source()) != '[') continue;
        const bool trailing = f.position && c.u8(f.source()-1) == '>' && Signed(f.argument) > 0;
        c.set(4, f.placeholders() ? 0 : f.next());
        c.put8(f.modifier(f.argument) - Word(trailing), c.r(4));
    }
    if (f.placeholders()) {
        for (Word i = 0; i < Record::arguments; ++i) {
            c.put8(f.scratch + i*2, ' ');
            c.put8(f.scratch + i*2+1, '~');
        }
        c.put8(f.scratch+20, 0);
    } else f.variadic(f.scratch, c.u32(f.record().pattern()), 0x10727af8);
}

void split_arguments(Formatter& f) {
    auto& c = f.c;
    c.put32(f.parts, f.scratch);
    Word count = 1;
    for (Word i = 0; c.u8(f.scratch+i); ++i) {
        if (c.u8(f.scratch+i) != '~') continue;
        c.set(4, 0);
        c.put8(f.scratch+i, 0);
        c.put32(f.parts + 4*count++, f.scratch+i+1);
    }
    f.argument = 0;
    f.position = 0;
    c.put8(f.prefix, 0);
}

// A translation indexes the split strings in display order. Its optional
// affixes and the original argument's two modifiers are independent.
Word translated_argument(Formatter& f) {
    auto& c = f.c;
    if (c.u8(f.modifier(f.binding())) == 0xff && c.u8(f.modifier(f.binding())+1) == 0xff)
        return c.u32(f.parts + 4*f.binding());

    const Word marker = f.translation();
    c.put8(f.suffix, 0);
    if (c.u8(marker+1) == '{') {
        f.position += 2;
        Word size = 0;
        while (c.u8(f.translation()) != '}' && c.u8(f.translation())) {
            c.put8(f.suffix+size++, c.u8(f.translation()));
            ++f.position;
        }
        c.put8(f.suffix+size, 0);
    }
    const Word part = f.binding(), first = f.binding(), second = f.binding();
    f.args({c.u32(f.parts+4*part), f.prefix, f.suffix,
            c.u8(f.modifier(first)), c.u8(f.modifier(second)+1)});
    return f.substitute(0x10727d10);
}

void render_translation(Formatter& f) {
    auto& c = f.c;
    for (; c.u8(f.translation()); ++f.position) {
        if (c.u8(f.translation()) == ' ') c.put8(f.prefix, 0);
        if (c.u8(f.translation()) == '{') {
            f.length = 0;
            ++f.position;
            while (c.u8(f.translation()) != '}' && c.u8(f.translation())) {
                c.put8(f.prefix+f.length++, c.u8(f.translation()));
                ++f.position;
            }
            ++f.position;
            c.put8(f.prefix+f.length, 0);
        }
        if (c.u8(f.translation()) == '\b') {
            const Word value = translated_argument(f);
            for (f.length = 0; c.u8(value+f.length); ++f.length) {
                c.set(4, c.u8(value+f.length));
                c.put8(f.output+f.written++, c.r(4));
            }
            ++f.position;
            ++f.argument;
            if (c.u8(f.translation()) == ' ') c.put8(f.prefix, 0);
        }
        if (!c.u8(f.translation())) break;
        if (c.u8(f.translation()) == '%' && byte(f.previous) == '%') {
            f.previous = ' ';
        } else {
            c.set(4, c.u32(f.record().translation()));
            const Word at = f.translation();
            f.previous = c.u8(c.r(4)+f.position);
            c.put8(f.output+f.written++, c.u8(at));
        }
    }
    c.put8(f.output+f.written, 0);
}

bool empty_marker(Formatter& f, bool afterField) {
    auto& c = f.c;
    const Word at = f.source();
    if (c.u8(at) == '{' || c.u8(at) == '[') {
        if (!f.placeholders()) c.put8(f.modifier(0), f.next());
        else if (!afterField) c.put8(f.modifier(0), 0);
        if (c.u8(at+1) == '}' || c.u8(at+1) == ']') return true;
    }
    return (c.u8(at) == '}' || c.u8(at) == ']') &&
           (!f.position || c.u8(at-1) == '{' || c.u8(at-1) == '[');
}

// Strip the label around each conversion, retaining the printf field itself.
bool prepare_fallback(Formatter& f) {
    auto& c = f.c;
    if (!f.placeholders()) f.list = f.local(0x600);
    for (f.position = 0; c.u8(f.source()); ++f.position) {
        if (empty_marker(f, false)) continue;
        if (c.u8(f.source()) == '<') {
            while (c.u8(f.source()) != '%' && c.u8(f.source())) ++f.position;
            f.inside = 1;
        }
        if (c.u8(f.source()) == ' ' && f.inside) {
            while (c.u8(f.source()) != '>' && c.u8(f.source())) ++f.position;
            ++f.position;
            f.inside = 0;
            if (empty_marker(f, true)) continue;
        }
        c.put8(f.scratch+f.length++, c.u8(f.source()));
        if (!c.u8(f.source())) break;
    }
    const bool skip = f.placeholders();
    c.put8(f.scratch+f.length, 0);
    return !skip;
}

void rewrite_fallback_markers(Formatter& f) {
    auto& c = f.c;
    const Word name = f.local(0x80), before = f.local(0x148), after = f.local(0xe4);
    const Word text = f.local(0x1ac);
    auto at = [&] { return c.u8(text+f.position); };
    auto affix = [&](Word dest) {
        // Both opening characters use the same end delimiter in this pass.
        Word n = 0;
        ++f.position;
        while (at() != '}') {
            c.put8(dest+n++, at());
            ++f.position;
        }
        c.put8(dest+n, 0);
        ++f.position;
    };
    f.position = f.written = 0;
    while (at()) {
        if (at() != '{' && at() != '[') {
            c.put8(f.output+f.written++, at());
            ++f.position;
            continue;
        }
        c.put8(before, 0);
        c.put8(after, 0);
        const bool leading = !f.position || c.u8(text+f.position-1) == ' ' ||
                             c.u8(text+f.position-1) == '\n';
        Word n = 0;
        if (leading) {
            affix(before);
            while (at() && at() != ' ' && at() != '{' && at() != '[') {
                c.put8(name+n++, at());
                ++f.position;
            }
            const auto end = at();
            c.put8(name+n, 0);
            if (end == '{' || at() == '[') affix(after);
        } else {
            // Rewind the existing output for a trailing modifier. Keep the
            // original extra decrement, even at the first word of the line.
            Word scan = f.position + 1;
            affix(after);
            while (scan && f.written && c.u8(text+scan) != ' ' && c.u8(text+scan) != '\n') {
                --scan;
                --f.written;
            }
            --scan;
            while (c.u8(text+scan) != '{' && c.u8(text+scan) != '[') {
                c.put8(name+n++, c.u8(text+scan++));
            }
            c.put8(name+n, 0);
        }
        f.args({name, before, after, 100, 100});
        const Word value = f.substitute(leading ? 0x10728204 : 0x10728338);
        for (c.set(4, 0); c.u8(value+c.r(4)); c.set(4, c.r(4)+1)) {
            c.set(5, c.u8(value+c.r(4)));
            c.put8(f.output+f.written++, c.r(5));
        }
    }
    c.put8(f.output+f.written, 0);
}

void render_fallback(Formatter& f) {
    auto& c = f.c;
    if (prepare_fallback(f)) {
        f.variadic(f.output, f.scratch, 0x10728004);
        auto contains = [&](Word offset, Word back) {
            f.args({f.output, f.pool+offset});
            return f.string<0x1077dda0>(back) != 0;
        };
        if (contains(0x1b7, 0x10728010) || contains(0x1b9, 0x10728024)) {
            c.set(3, f.output);
            if (f.string<0x1077dbd0>(0x10728034) < 1000) {
                f.copy(f.local(0x1ac), f.output, 0x10728048);
                rewrite_fallback_markers(f);
            }
        }
    }
    f.language();
}
} // namespace

void format_phrase(State& s, Port* port, Observer* observer) {
    Formatter f(s, port, observer);
    if (f.fallback) {
        render_fallback(f);
    } else {
        collect_bindings(f);
        split_arguments(f);
        render_translation(f);
    }
    f.complete();
}
} // namespace cm::aot::localization_format
