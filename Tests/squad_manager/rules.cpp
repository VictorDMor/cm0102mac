#include "squad_manager/notice.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
using namespace cm::engine::squad_manager;
void check(bool valid, const char* label) {
    if (!valid) throw std::runtime_error(label);
}

void number_domain() {
    for (int n = -128; n <= 127; ++n) {
        auto value = std::int8_t(n);
        check(valid_number(value) == (n >= -50 && n <= 50), "Signed number endpoints");
        check(profile_number(value) == (n <= 0 ? 0 : n > 50 ? 50 : n), "Profile number");
        const auto bits = std::uint8_t(value);
        check(numbering_flag(bits) == ((bits / 2) % 2) * 2, "Competition flag");
        check(restricted_contract(bits) == (bits >= 20 && bits <= 23), "Contract type");
        check(counts_for_notice(bits) == (bits && !(bits & 24)), "Registration exclusions");
        check(carry_forward(value) == (n == 1 ? 0 : n == 4 ? 2 : n), "Prior registration");
        for (bool preview : {false, true}) {
            check(extra_places(value, preview) == (n == 1 && !preview ? 9 : 14), "Twenty or twenty-five places");
            check(selected_status(preview) == (preview ? 1 : 2) && omitted_status(preview) == (preview ? 4 : 0),
                  "Registration status");
        }
    }
    for (unsigned i = 0; i < 50; ++i) {
        check(signed_number(i, true) == int(i + 1) && signed_number(i, false) == -int(i + 1), "Sign by management");
        for (int n = 1; n <= 50; ++n)
            for (bool busy : {false, true})
                for (bool preserve : {false, true}) {
                    Decision expected = Decision::keep;
                    if ((i < 11) != (n <= 11))
                        expected = i < 11 ? Decision::remove_reserve_number : Decision::remove_starter_number;
                    if (preserve) expected = Decision::make_negative;
                    if (busy) expected = Decision::duplicate;
                    check(existing(int(i), n, busy, preserve) == expected, "Number precedence");
                }
    }
    for (unsigned role = 0; role < 16; ++role) check(eligible_role(role) == (role < 6 || role >= 8), "Eligible role");
    for (unsigned year = 0; year < 65536; ++year)
        check(seed_from_profile(year) == (year == 1998), "Profile year override");
}

void positions_and_preferences() {
    for (unsigned mask = 0; mask < 512; ++mask) {
        auto ratings = [&](Rating field) { return (mask & (1u << unsigned(field))) ? 15 : 14; };
        Preferences expected{};
        if (mask & 256) expected = {7, 4};
        if (mask & 224) expected = {5, 3};
        if (mask & 6) expected = mask & 8 ? Preferences{1, 1} : mask & 16 ? Preferences{2, 1} : Preferences{3, 3};
        if (mask & 1) expected = {0, 1};
        check(preferences(ratings) == expected, "Position preference order");
    }
    check(positions.size() == 20 && registration_positions.size() == 25 && starters == 11, "Formation boundaries");
    for (unsigned i = 0; i < 19; ++i) check(positions[i] == registration_positions[i], "Shared positions");
    check(positions.back() == 4 && registration_positions[19] == 1, "Different final role");
}
struct Round {
    bool absent, review, eligible_role, existing_number;
    std::string trace{};
    bool present() {
        trace += 'p';
        return !absent;
    }
    bool needs_contract() {
        trace += 'c';
        return review;
    }
    bool eligible() {
        trace += 'e';
        return eligible_role;
    }
    void clear_ineligible() { trace += 'x'; }
    bool numbered() {
        trace += 'n';
        return existing_number;
    }
    void take_place_if_free() { trace += 'f'; }
    Decision decide() {
        trace += 'd';
        return Decision::duplicate;
    }
    void apply(Decision d) {
        check(d == Decision::duplicate, "Decision");
        trace += 'a';
    }
    void retain_if_numbered() { trace += 'r'; }
};
void decisions() {
    auto trace = [](Round row, std::string_view expected) {
        assign_in_order(row);
        check(row.trace == expected, "Number assignment call order");
    };
    trace({true, false, false, false}, "p");
    trace({false, false, false, true}, "pcndar");
    trace({false, true, false, true}, "pcex");
    trace({false, true, true, false}, "pcenf");
    trace({false, true, true, true}, "pcendar");
}
struct Filter {
    unsigned rejected;
    std::string seen{};
    bool permanent() {
        seen += 'p';
        return rejected != 0;
    }
    bool restricted() {
        seen += 'r';
        return rejected == 1;
    }
    bool has_second_contract() {
        seen += 's';
        return rejected == 2;
    }
    bool blocked(unsigned bit) {
        seen += bit == 8 ? 'a' : 'b';
        return (bit == 8 && rejected == 3) || (bit == 16 && rejected == 4);
    }
    void include() { seen += 'i'; }
    bool has_status() {
        seen += 'h';
        return rejected != 5;
    }
    bool opening() {
        seen += 'o';
        return rejected == 6;
    }
    void update_previous() { seen += 'u'; }
};
void filtering() {
    constexpr std::string_view paths[]{"p", "pr", "prs", "prsa", "prsab", "prsabih", "prsabiho", "prsabihou"};
    for (unsigned i = 0; i < std::size(paths); ++i) {
        Filter f{i};
        consider_candidate(f);
        check(f.seen == paths[i], "Eligibility short circuit");
    }
}
void notices() {
    for (int n = 0; n <= 50; ++n) {
        check(after_omission(std::int8_t(n - 1)) == (n > 22 ? n - 1 : 21), "Minimum retained");
        check(vacancies(n) == (n == 25   ? Vacancies::none
                               : n == 24 ? Vacancies::one
                                         : Vacancies::several),
              "Revision wording");
        for (int mode = 1; mode <= 3; ++mode) {
            const auto phase = Phase(mode);
            check(needs_notice(phase, n) == (mode == 3 || n != 25), "Notice suppression");
            check(notice_limit(phase, n) == (mode == 3 && n < 23 ? n + 2 : 25), "Revision cap");
        }
        for (int limit = 0; limit <= 25; ++limit)
            check(additions(limit, n) == (n + 1 == limit ? Additions::one
                                          : n == 0       ? Additions::initial
                                                         : Additions::continuing),
                  "Addition wording");
        for (int change = -128; change <= 127; ++change) {
            auto want = n ? Detail::continuing : Detail::initial;
            if (change < 0) want = Detail::empty;
            if (change == 0) want = Detail::zero;
            if (change == 1) want = Detail::one;
            check(detail(change, n) == want, "Follow-up wording");
        }
    }
}
} // namespace
int main() try {
    number_domain();
    positions_and_preferences();
    decisions();
    filtering();
    notices();
    std::cout << "Squad number, selection, registration and notice rules passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
