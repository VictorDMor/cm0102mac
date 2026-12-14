#pragma once
#include "catalog.hpp"
#include <span>

namespace cm::engine::match::commentary {

// The archive uses the same alphabet. Its numeric token always uses
// the localized form and its two colour changes produce no text.
enum class Token {
    unknown, player, team, competition, stage, decimal, number, localized_number,
    reference, alternate_reference, opponent, neutral, ignored
};

constexpr Token substitution(LineText context, int letter) {
    const bool live = context == LineText::playback;
    switch (letter) {
    case 'C': case 'c': return Token::competition;
    case 'D': case 'd': return Token::decimal;
    case 'F': case 'f': return Token::stage;
    case 'N': return live ? Token::number : Token::localized_number;
    case 'n': return Token::localized_number;
    case 'O': case 'o': return live ? Token::opponent : Token::ignored;
    case 'P': case 'p': return Token::player;
    case 'R': return Token::reference;
    case 'r': return Token::alternate_reference;
    case 'T': case 't': return Token::team;
    case 'Y': case 'y': return live ? Token::neutral : Token::ignored;
    default: return Token::unknown;
    }
}

constexpr bool known_token(int letter) { return substitution(LineText::playback, letter) != Token::unknown; }
constexpr bool opens_qualifier(int ch) { return ch == '{' || ch == '['; }
constexpr bool closes_qualifier(int ch) { return ch == '}' || ch == ']'; }
constexpr bool literal(int ch) { return ch && ch != '|' && ch != '<' && !opens_qualifier(ch); }

// Copy a bounded run without consuming the next token or separator.
constexpr std::size_t copy_literals(std::span<const std::uint8_t> from, std::span<std::uint8_t> to) {
    std::size_t n = 0;
    while (n < from.size() && n < to.size() && literal(from[n])) {
        to[n] = from[n];
        ++n;
    }
    return n;
}

constexpr bool capitalize(int ch) { return ch == 'C' || ch == 'c'; }
constexpr bool allow_name_variation(std::int16_t width) { return width < 300; }
constexpr bool away_club(bool away, bool second) { return away != second; }
constexpr bool play_sample(std::int8_t part, std::uint32_t speed) { return part <= 0 && speed >= 101; }
constexpr unsigned sound_side(std::int8_t mode, bool away) {
    if (!mode) return unsigned(away);
    if (mode == 2) return unsigned(!away);
    return 2;
}
constexpr std::int16_t duration(std::uint8_t speed, std::int16_t pace) {
    return std::int16_t((int(speed) * pace) / 100);
}

// The long form first removes single bytes until it fits and only then
// looks for a word boundary, re-reading the final space before trimming.
template<class Text> constexpr void shorten(Text& text) {
    do {
        text.remove();
    } while (text.too_wide() && text.remaining());
    text.seek_word();
    while (text.remaining() && !text.ends_in_space()) text.erase();
    if (text.remaining() && text.still_ends_in_space()) text.remove_space();
    text.ellipsis();
}

// A positive part request counts vertical bars, with a signed byte
// countdown even for the report's wider request. A trailing bar has
// no following part. A zero request still renders an empty first part.
template<class Source> constexpr bool select_part(Source& text) {
    if (!text.requested()) return true;
    while (const auto ch = text.peek()) {
        if (ch == '|' && text.pass() <= 0) {
            text.next();
            break;
        }
        text.next();
    }
    return text.present();
}

enum class Position { body, tag, qualifier };

// Names can consult the surrounding bracketed text. Skip it in the
// main pass. After each substitution the destination is a live C
// string, including when the substitution emitted no characters.
template<class Line> constexpr void expand(Line& line) {
    line.begin();
    while (const auto ch = line.read(Position::body)) {
        if (ch == '|') break;
        if (ch == '<') {
            line.replace(line.token());
            for (;;) {
                const auto tag = line.read(Position::tag);
                if (tag == '>') break;
                if (!tag) {
                    line.retreat();
                    break;
                }
                line.advance();
            }
            line.end_tag();
        } else if (opens_qualifier(ch)) {
            while (const auto byte = line.read(Position::qualifier)) {
                if (closes_qualifier(byte)) break;
                line.advance();
            }
        } else {
            line.append(ch);
        }
        line.advance();
    }
    line.terminate();
}
} // namespace cm::engine::match::commentary
