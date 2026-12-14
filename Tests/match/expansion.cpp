#include "expansion.hpp"
#include <array>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace cm::engine::match::commentary;

void require(bool valid, const char* why) {
    if (!valid) throw std::runtime_error(why);
}

struct Line {
    std::string_view input;
    std::string output{};
    int part = 0;
    unsigned at = 0, prefix = 0;
    bool requested() const { return part > 0; }
    int peek() const { return at >= input.size() ? 0 : std::uint8_t(input[at]); }
    void next() { ++at; }
    int pass() { return std::int8_t(--part); }
    bool present() const { return peek() != 0; }
    void begin() { prefix = at; }
    int read(Position) const { return peek(); }
    void advance() { ++at; }
    void retreat() { --at; }
    void append(int ch) { output.push_back(char(ch)); }
    Token token() const { return substitution(LineText::playback, at + 1 < input.size() ? input[at + 1] : 0); }
    void replace(Token token) { if (token == Token::team) output += "City"; }
    void end_tag() {}
    void terminate() {}
};

struct Caption {
    std::string value;
    unsigned width;
    void remove() { value.pop_back(); }
    bool too_wide() const { return value.size() > width; }
    bool remaining() const { return !value.empty(); }
    void seek_word() {}
    bool ends_in_space() const { return value.back() == ' '; }
    bool still_ends_in_space() const { return ends_in_space(); }
    void erase() { remove(); }
    void remove_space() { remove(); }
    void ellipsis() { value += "..."; }
};

void lines() {
    Line line{"A {one}<T>[two] wins|<t>!|"};
    require(select_part(line), "Missing first part");
    expand(line);
    require(line.output == "A City wins" && line.peek() == '|', "First part or qualifiers");
    line = Line{line.input, {}, 1};
    require(select_part(line), "Missing second part");
    expand(line);
    require(line.output == "City!" && line.peek() == '|', "Second part");
    line = Line{line.input, {}, 2};
    require(!select_part(line), "Empty last part");
    line = Line{"A<Tx|end"};
    expand(line);
    require(line.output == "ACity" && line.at == line.input.size(), "Unclosed token crossed NUL");
    line = Line{"[left}a{right]b|end"};
    expand(line);
    require(line.output == "ab", "Mixed qualifier delimiters");
    line = Line{"|two|three", {}, 256};
    require(select_part(line) && line.at == 1, "Byte countdown on a wider report request");
    Caption text{"City hold on", 8};
    shorten(text);
    require(text.value == "City...", "Truncate to previous word");
    text = {"City", 2};
    shorten(text);
    require(text.value == "...", "No word boundary");
}

void limits() {
    for (int byte = 0; byte <= 255; ++byte) {
        const auto ch = std::int8_t(byte);
        const std::array<std::uint8_t, 4> input{'a', std::uint8_t(byte), 'b', 0};
        std::array<std::uint8_t, 4> output{};
        const bool stop = !byte || byte == '|' || byte == '<' || byte == '{' || byte == '[';
        require(copy_literals(input, output) == (stop ? 1u : 3u), "Literal delimiter");
        require(output[0] == 'a' && output[1] == (stop ? 0 : byte) && output[2] == (stop ? 0 : 'b'), "Literal run");
        output = {};
        require(copy_literals(input, std::span(output).first(1)) == 1 && !output[1], "Literal destination limit");
        require(copy_literals(std::span(input).first(1), output) == 1 && !output[1], "Literal source limit");
        const auto live = substitution(LineText::playback, ch);
        const auto report = substitution(LineText::history, ch);
        const bool known = std::string_view("CDFNOPRTYcdfnoprty").contains(char(ch));
        require((live != Token::unknown) == known && (report != Token::unknown) == known, "Token alphabet");
        if (std::string_view("OoYy").contains(char(ch))) require(report == Token::ignored, "Archived colour");
        else if (ch == 'N') require(live == Token::number && report == Token::localized_number, "Archived number");
        else require(live == report, "Unexpected live and archive difference");
        for (bool away : {false, true}) {
            require(away_club(away, false) == away && away_club(away, true) != away, "Team selection");
            require(sound_side(ch, away) == (byte == 0 ? unsigned(away) : byte == 2 ? unsigned(!away) : 2u),
                    "Sample side");
        }
        for (int speed = 0; speed <= 255; ++speed)
            require(play_sample(ch, speed) == ((byte == 0 || byte >= 128) && speed > 100), "Sample threshold");
    }
    for (int width = -32768; width <= 32767; ++width) {
        const auto bits = std::uint32_t(width) ^ 300u;
        const auto diff = std::uint32_t(std::int32_t(bits) >> 1) - (bits & 300u);
        require(allow_name_variation(std::int16_t(width)) == (diff >> 31), "Name width");
        for (int speed = 0; speed <= 255; ++speed) {
            const auto product = std::int64_t(speed) * width;
            const auto high = (product * 0x51eb851f) >> 37;
            require(duration(speed, width) == std::int16_t(high + (high < 0)), "Signed playback duration");
        }
    }
}
} // namespace

int main() try {
    limits();
    lines();
    std::cout << "Commentary tokens, line parts, clipping, width, sample selection and duration passed\n";
    return 0;
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
