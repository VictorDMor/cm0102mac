#include "catalog_import.hpp"
#include <array>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace cm::engine::match::commentary;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

struct FieldInput {
    std::string_view bytes;
    std::string output;
    int delimiter = 0;
    int more() {
        if (bytes.empty()) return -1;
        const auto ch = std::uint8_t(bytes.front());
        bytes.remove_prefix(1);
        return ch;
    }
    int first(Field) { return more(); }
    int skip() { return more(); }
    void begin() { output.clear(); }
    void append(int ch) { output += char(ch); }
    void finish(int ch) { delimiter = ch; }
};

void fields() {
    FieldInput input{" \r-45,  \r3\n \ra,b <P>\n\tlast \r", {}};
    read_field(input, Field::index);
    require(input.output == "-45" && input.delimiter == ',', "Index or leading CR");
    read_field(input, Field::frequency);
    require(input.output == "3" && input.delimiter == '\n', "Line ending in a number");
    read_field(input, Field::playback);
    require(input.output == "a,b <P>" && input.delimiter == '\n', "Comma in live line");
    read_field(input, Field::history);
    require(input.output == "\tlast \r" && input.delimiter == -1, "Unterminated report line");
    read_field(input, Field::depth);
    require(input.output.empty() && input.delimiter == -1, "Short header");
    for (int ch = 0; ch < 256; ++ch) {
        const auto depth = history_depth(std::int8_t(ch));
        require(depth == (ch >= 128 ? 0 : ch > 11 ? 11 : ch), "History depth");
        const bool valid = std::string_view("CcDdFfNnOoPpRrTtYy").contains(char(ch));
        require(valid == known_token(std::int8_t(ch)), "Token table");
    }
    static_assert(valid_index(0) && valid_index(676) && !valid_index(677) && !valid_index(-1));
}

struct Parser {
    std::string_view script;
    std::string calls;
    bool current = false;
    bool at_end() const { return script.empty(); }
    int marker() {
        const auto ch = script.front();
        script.remove_prefix(1);
        return ch;
    }
    bool has_previous() const { return current; }
    void check_previous() { calls += '!'; }
    void header() { current = true; calls += '='; }
    void variant() { calls += '>'; }
    void text(LineText kind) { calls += kind == LineText::playback ? 'G' : 'R'; }
    void discard_line(int ch) {
        while (ch != '\n' && !script.empty()) ch = marker();
        calls += '#';
    }
};

struct Rows {
    unsigned defaults = 0;
    std::uint32_t bound = 7, sum = 0;
    int cursor = 0;
    bool failed = false;
    std::array<std::int16_t, 3> values{7, 2, -3};
    bool has_variants(int i) const { return i == 4; }
    void fallback(int) { ++defaults; }
    void scale() { bound = scale_frequency(bound); }
    int count(int, std::uint32_t) const { return int(values.size()); }
    std::int32_t limit(int n) { cursor = n; return std::int32_t(bound); }
    std::int16_t frequency() const { return values[cursor]; }
    void zero_frequency() { failed = true; }
    int publish(std::uint32_t weight) { return values[cursor] = std::int16_t(weight); }
    void total(std::uint32_t result) { sum = result; }
};

void weights() {
    constexpr auto low = std::numeric_limits<std::int32_t>::min();
    static_assert(!relative_weight(1, 0));
    static_assert(relative_weight(low, -1) == 0x80000000u);
    static_assert(scale_frequency(0x80000001u) == 10);
    for (auto scaled : {low, -327680, -1, 0, 1, 327670, INT32_MAX}) {
        for (int d = -32768; d <= 32767; ++d) {
            const auto quotient = relative_weight(scaled, std::int16_t(d));
            if (!d) require(!quotient, "Division by zero was accepted");
            else require(quotient == std::uint32_t(std::int64_t(scaled) / d), "Signed weight");
        }
    }
    Rows rows;
    finalize_catalog(rows);
    require(!rows.failed && rows.defaults == 676 && rows.sum == 22 && rows.values[2] == -23, "Relative weights");
    rows = Rows{};
    rows.values[1] = 0;
    finalize_catalog(rows);
    require(rows.failed && rows.defaults == 4 && rows.values[0] == 10 && rows.sum == 0, "Partial failure");
    rows = Rows{};
    rows.bound = 32767;
    rows.values = {1, 32767, -32767};
    finalize_catalog(rows);
    require(rows.sum == std::uint32_t(-10), "Narrow before summing");
}
} // namespace

int main() try {
    fields();
    Parser parser{"#ignoreG\n\r=>gR?ignored\n>Gr=", {}};
    parse_catalog(parser);
    require(parser.calls == "#=>GR#>GR!=", "Catalog marker order or spurious validation at EOF");
    weights();
    std::cout << "Catalog fields, markers, 256 token and depth values and 458752 weights passed\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
