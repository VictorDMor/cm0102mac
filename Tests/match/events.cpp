#include "emission.hpp"
#include "events.hpp"
#include "qualification.hpp"
#include "transitions.hpp"

#include <array>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>

namespace {
using namespace cm::engine::match::events;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void codes() {
    for (int input = INT16_MIN; input <= INT16_MAX; ++input) {
        const auto code = std::int16_t(input);
        int category = 0;
        if (input == 8006 || input == 8007 || (8226 <= input && input <= 8399)) category = 1;
        if (input == 8053 || input == 8057 || input == 8496 || input == 8497) category = -1;
        if (input == 8510 || input == 8519) category = -2;
        require(classify(code).value == category, "event category");
        require(valid_code(code) == (8000 <= input && input <= 8676), "catalog range");
        require(known_index(catalog_index(code)) == valid_code(input & 0x7fff), "sign bit in catalog key");
        require(ends_sequence(code) == (input == 8639 || input == 8640), "terminal event");
        require(clock_minute(code) * 11 + (input % 11) == input, "signed match clock");
        require(previous_slot(code) == (input == 0 ? 11 : std::int8_t(input - 1)), "signed previous slot");
    }
    for (int actor = INT8_MIN; actor <= INT8_MAX; ++actor) {
        const auto side = std::int8_t(actor);
        for (int partner = INT8_MIN; partner <= INT8_MAX; ++partner) {
            const auto other = std::int8_t(partner);
            const bool playable = (actor == 0 || actor == 1) && (partner == -1 || partner == 0 || partner == 1);
            require(valid_sides(side, other) == playable, "signed participant sides");
            require(announces(side, other) == (!actor || partner == 2 || (partner == 1 && actor == 3)),
                    "announcement mode");
        }
        for (const bool same : {true, false}) {
            const auto end = actor == -1 ? 8639 : (actor == 1 || actor == -2) ? (same ? 8675 : 8640) : 0;
            require(follow_up(side, same) == end, "follow-up event");
        }
    }
}

struct Pair {
    unsigned matches;
    std::string reads{};
    bool read(unsigned bit) {
        reads.push_back(char('A' + bit));
        return (matches >> bit) & 1;
    }
    bool same_side() { return read(0); }
    bool same_player() { return read(1); }
    bool same_partner_side() { return read(2); }
    bool same_partner_player() { return read(3); }
    bool first_without_partner() { return read(4); }
    bool second_without_partner() { return read(5); }
};

void participants() {
    for (unsigned bits = 0; bits < 64; ++bits) {
        Pair pair{bits};
        require(same_actor(pair) == ((bits & 3) == 3), "single actor");
        require(pair.reads == (bits & 1 ? "AB" : "A"), "actor short circuit");
        pair.reads.clear();
        const bool exact = (bits & 15) == 15;
        const bool partial = (bits & 3) == 3 && (bits & 48);
        require(compatible(pair) == (exact || partial), "partner compatibility");
        if (exact) require(pair.reads == "ABCD", "exact match");
        else if ((bits & 3) != 3) require(pair.reads == (bits & 1 ? "ABAB" : "AA"), "actor retried");
        else require(pair.reads == std::string(bits & 4 ? "ABCD" : "ABC") + (bits & 16 ? "ABE" : "ABEF"),
                     "partner fallback");
    }
}

struct Source {
    int mode_value, stage_value, phase_value;
    bool first = true, second = true;
    std::string reads{};
    bool selected() { reads += 'd'; return first; }
    std::uint8_t stage() { reads += 's'; return stage_value; }
    std::int8_t mode(bool eligible) { reads += eligible ? 'm' : 'M'; return mode_value; }
    bool selected_again() { reads += 'r'; return second; }
    std::int16_t for_mode() { reads += 'a'; return 0x2112; }
    std::int16_t for_stage() { reads += 'b'; return 0x1fa6; }
    std::uint8_t phase() { reads += 'p'; return phase_value; }
    std::int16_t for_phase() { reads += 'c'; return 0x1f4b; }
    std::int16_t original() { reads += 'o'; return 0x2080; }
};

void priorities() {
    const auto check = [](Source input, int result, const char* reads) {
        require(qualify(input) == result && input.reads == reads, "qualification order");
    };
    check({1, 2, 3, false}, 0x2080, "do");
    check({1, 2, 3}, 0x2195, "dsma");
    check({8, 5, 3}, 0x2195, "dsMa");
    check({32, 2, 3}, 0x2194, "dsmrab");
    check({32, 4, 5, true, false}, 0x2194, "dsmrb");
    check({3, 4, 5}, 0x2194, "dsmb");
    check({3, 1, 3}, 0x217e, "dsMpc");
    check({32, 5, 5}, 0x217e, "dsMrapc");
    check({-1, 255, 6}, 0x2080, "dsMpo");
    for (int value = 0; value < 256; ++value) {
        require(qualifies_stage(value) == (value == 2 || value == 3 || value == 4), "stage");
        require(qualifies_phase(value) == (value == 3 || value == 4 || value == 5), "phase");
        const auto mode = std::int8_t(value);
        const int expected = value == 1 ? 8 : value == 2 || value == 8 ? 10 : value == 16 ? 1 : value == 32 ? 5 : 0;
        require(has_mode_rule(mode) == (expected != 0), "single mode");
        int count = 0;
        for (int code = 8000; code <= 8676; ++code) {
            if (const auto result = mode_replacement(mode, code)) {
                require(valid_code(*result), "substitute leaves catalog");
                ++count;
            }
        }
        require(count == expected, "substitute count");
    }
}

struct History {
    int start, requested, reads = 0;
    int oldest() { ++reads; return start; }
    int depth() const { return requested; }
};

struct Weights {
    std::array<int, 4> values;
    int initial, after, reads = 0, choice = -1;
    int count() const { return reads ? after : initial; }
    int weight(unsigned index) {
        require(int(index) == reads++, "weight order");
        return values.at(index);
    }
    void use(int index) { choice = index; }
};

void queue() {
    for (int pos = 0; pos < 12; ++pos) {
        require(previous_packet(pos) == (pos + 11) % 12 && next_packet(pos) == (pos + 1) % 12, "packet ring");
        for (int start = 0; start < 12; ++start) {
            for (int requested = -1; requested < 20; ++requested) {
                History history{start, requested};
                const auto window = history_window(pos, history);
                const int available = std::max((pos - start + 12) % 12, 1);
                const int visited = std::max(requested, 1);
                const int skipped = std::min(available, visited) - 1;
                require(window.first == (pos - skipped + 12) % 12, "oldest excluded");
                require(window.depth == visited && history.reads == visited, "history depth and loads");
            }
        }
    }
    const auto choose = [](int draw, int before, int after, int expected, int reads) {
        Weights weights{{3, -5, 4, 8}, before, after};
        pick_description(draw, weights);
        require(weights.choice == expected && weights.reads == reads, "live description weights");
    };
    choose(0, -1, 4, -1, 0);
    choose(0, 4, 4, 0, 1);
    choose(3, 4, 4, 3, 4);
    choose(9, 1, 4, 3, 4);
    choose(3, 4, 1, -1, 1);
    choose(10, 4, 4, -1, 4);
    for (int minute = 0; minute < 256; ++minute) {
        for (int cap = -128; cap <= 127; ++cap) {
            for (int time : {0, 1}) require(event_minute(time, minute, cap) == std::int8_t(minute), "opening cap");
            for (int time : {495, 990, 1155, 1320}) {
                require(event_minute(time, minute, cap) == std::min(time / 11 - 1, minute), "period cap");
                require(event_minute(time - 1, minute, cap) == std::min(cap, minute), "before period");
                require(event_minute(time + 1, minute, cap) == std::min(cap, minute), "after period");
            }
        }
    }
}

// Deliberately separate the draws from the participant and detail tests.
// A change in precedence or an extra draw changes the recorded sequence.
struct Context {
    int detail = 1, result = 1;
    bool identical = true;
    std::string visits{};
    int current_player() { visits += 'p'; return 3; }
    bool changed_player() { visits += 'c'; return !identical; }
    bool previous_player_changed() { visits += 'l'; return !identical; }
    std::optional<int> other_player() { visits += 'o'; return 1; }
    bool partner_is_actor() { visits += 'a'; return identical; }
    bool reversed_sides() { visits += 'r'; return true; }
    int previous_detail() { visits += 'b'; return detail; }
    int current_detail() { visits += 'n'; return detail; }
    int draw_detail() { visits += 'd'; return detail; }
    bool same_actor() { visits += 's'; return identical; }
    bool same_actor_after_draw() { visits += 't'; return false; }
    bool compatible() { visits += 'm'; return true; }
    int third() { visits += '3'; return result; }
    int fifth() { visits += '5'; return result; }
    bool odd() { visits += '2'; return result; }
    int draw(int limit) {
        require(limit == 22 - detail && limit >= 2 && limit <= 21, "transition bound");
        visits += 'D';
        return result;
    }
};

void sequences() {
    using enum Update;
    const auto check = [](Sequence seq, Transition expected, const char* visits, Context event = {}) {
        const auto result = select_transition(seq, event);
        require(result.code == expected.code && result.update == expected.update && event.visits == visits,
                "transition value, effect or dependency order");
    };
    check({0x1f5d, 0x1f6f, 3, -1}, 0x21bb, "p");
    check({0x1f5d, 0x1f6f, 4, -1}, {0x2143, inherit}, "p");
    check({0x1f40, 0x1f9d, -1, 0}, {0x219b, amend}, "");
    check({0x1f7e, 0x1f5f, -1, 0}, 0, "");
    check({0x1f7e, 0x1f5f, -1, -1}, {0x219c, amend_variant}, "");
    check({0x1f6f, 0x1f46, 1, 1}, {0x2177, pair}, "c", {.identical = false});
    check({0x1f4d, 0x1f4a, 2, 0}, {0x1f4a, inherit}, "2m");
    check({0x1f4d, 0x1f4a, 2, 0}, 0, "2", {.result = 0});
    check({0x213e, 0x1f46, 2, 0}, {0x1f46, inherit}, "s");
    check({0x1f5e, 0x1f46, 2, 0}, {0x2147, pair_with_detail}, "5lt");
    check({0x1f80, 0x1f46, 2, 0}, {0x1f80, inherit}, "2l");
    check({0x1f80, 0x1f46, 2, 0}, {0x2146, pair_with_detail}, "2l", {.identical = false});
    check({0x2113, 0x1fbe, -1, 0}, {0x1fbe, inherit}, "3s", {.result = 0});
    check({0x2113, 0x1fbe, -1, 0}, 0, "3");
    check({0x2021, 0x1f46, -1, -1}, -0x2178, "o");
    check({0x2021, 0x1f46, -1, 1}, {0x2021, inherit}, "oa");
    check({0x1f50, 0x1f51, 0, 1}, -0x2169, "2");
    for (int detail : {INT32_MIN, -1, 0, 1, 2, 19, 20, 21, INT32_MAX}) {
        const bool valid = detail > 0 && detail < 21;
        check({0x2021, 0x20d0, -1, 1}, valid ? Transition{0x214e, exchange} : Transition{0},
              valid ? "nbr" : "n", {detail});
        check({0x2021, 0x1f47, -1, -1}, valid ? Transition{0x2021, inherit} : Transition{0},
              valid ? "dDa" : "d", {detail});
        check({0x2021, 0x1f47, -1, 0}, 0, valid ? "dD" : "d", {detail, 0});
    }
}
} // namespace

int main() try {
    codes();
    participants();
    priorities();
    queue();
    sequences();
    std::cout << "Match event categories, participants, replacements, history and transitions passed\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
