#include "ruling_body/bookings.hpp"
#include "ruling_body/description.hpp"
#include "ruling_body/eligibility.hpp"
#include "ruling_body/fixture.hpp"
#include "ruling_body/review.hpp"
#include "ruling_body/sanction.hpp"
#include <iostream>
#include <stdexcept>
namespace {
using namespace cm::engine::ruling_body;
void check(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}
void penalties() {
    for (int i = -128; i < 128; ++i) {
        for (int code = -128; code < 128; ++code) {
            const auto term = Sanction{std::int8_t(code)}.assess(std::int8_t(i));
            check(term.issued == ((code == 11 || code == 12) || ((code == 9 || code == 10) && i >= 3)),
                  "Reason acceptance");
            int units = 0;
            if (code == 9) units = (i >= 3) + (i >= 8) + (i >= 15);
            if (code == 10) units = (i >= 3) + (i >= 5) + (i >= 9) + (i >= 13) + (i >= 17);
            if (code == 11) units = 4 + (2 * i) / 5;
            if (code == 12) units = 12 + (7 * i) / 5;
            check(term.amount(Unit::matches) == units && term.amount(Unit::days) == units * 7,
                  "Penalty bands or scaling");
        }
    }
    check(Sanction{11}.assess(-10).issued, "A zero proportional term still produces a report");
    check(!Dismissal{2}.has_reason() && Dismissal{1}.has_reason(), "Dismissal reason slot");
    check(Description::games(4, 3).kind == Description::Kind::one_match &&
              Description::games(4, 4).kind == Description::Kind::matches,
          "Singular and plural");
    check(Description::days(10, -10, 2).remaining == -710, "Duration text");
    // Only 0xff means no issuer. Other negative bytes still identify a body.
    for (int issuer : {-128, -2, -1, 0, 1, 127}) {
        const Issuer entry{std::int8_t(issuer)};
        check(!entry.other(entry.index), "Own report");
        check(entry.other(2) == (std::uint8_t(issuer) != 0xff), "Foreign or unrestricted report");
    }
}
void records() {
    for (int count = -2; count <= 8; ++count)
        for (int index = -2; index <= 9; ++index)
            check(RowIndex{index}.valid(count) == (index >= 0 && index < count), "Row index bounds");
    unsigned visits = 0;
    auto employer = [&](PersonId id) {
        ++visits;
        return id.value + 1;
    };
    check(CardReset<int>{0}.applies({10}, employer) && !CardReset<int>{7}.applies({-1}, employer) && !visits,
          "Unused staff lookup");
    check(CardReset<int>{7}.applies({6}, employer) && !CardReset<int>{7}.applies({3}, employer) && visits == 2,
          "Club membership");
    auto carry = Carry::previous(7, []() -> int { throw std::logic_error("Unneeded game count"); });
    check(carry.kind == Carry::Kind::days && carry.amount == 7, "Day priority");
    check(Carry::previous(-1, [] { return 3; }).kind == Carry::Kind::matches &&
              Carry::previous(0, [] { return -1; }).kind == Carry::Kind::none,
          "Positive carry");
    check(Hearing::merge(-1, 4) == 4 && Hearing::merge(-2, 4) == 2 && Hearing::merge(3, 4) == 7,
          "Hearing counter sentinel");
    for (bool club : {false, true})
        for (bool nation : {false, true}) {
            auto limit = Retention::for_book(club, [&] {
                check(club, "Unneeded nation scope");
                return nation;
            });
            for (int t = -1; t <= 5; t++)
                check(limit.expired(1997, 1997 + t) == (t >= (club && nation ? 4 : 2)), "Two- and four-year expiry");
        }
}
struct Event {
    bool special;
    int reds, yellows, first, second;
    int reads = 0;
    bool designated() {
        ++reads;
        return special;
    }
    int dismissals() {
        ++reads;
        return reds;
    }
    int cautions() {
        ++reads;
        return yellows;
    }
    int reason(int id) {
        ++reads;
        return id ? second : first;
    }
};
void match() {
    for (int i = 0; i < 256; ++i) {
        check(Participation::excluded(std::uint8_t(i)) == (i >= 20 && i < 24), "Contract category");
        check(Suspension{false}.applies(i) && Suspension{true}.applies(i) == bool(i & 0x40), "General scope");
    }
    for (int i = 0; i < 20; ++i) {
        check(Participation::listed(i,
                                    [&] {
                                        check(i >= 11, "Unused substitute field");
                                        return -1;
                                    }) == (i < 11),
              "Lineup position");
        check(Participation::listed(i, [] { return 0; }), "Played substitute");
    }
    for (unsigned mask = 0; mask < 64; mask++) {
        const bool restricted = mask & 1;
        Event event{bool(mask & 2), int(bool(mask & 4)), int(mask & 8 ? 2 : 1), mask & 16 ? 10 : 9, mask & 32 ? 10 : 9};
        check(Referral{restricted}.accepts(event) == (!restricted || ((mask & 14) == 6 && (mask & 48))),
              "Special game dismissal");
        if (!restricted) check(!event.reads, "Unrestricted incidents must skip the fixture");
    }
}
struct Schedule {
    int a, b, from, to;
    int calls = 0;
    int prior() {
        ++calls;
        return a;
    }
    int target() {
        ++calls;
        return b;
    }
    int prior_body(int id) {
        check(id == a, "Prior fixture ID");
        ++calls;
        return from;
    }
    int target_body(int id) {
        check(id == b, "Target ID");
        ++calls;
        return to;
    }
};
void availability() {
    for (int limit = -128; limit < 128; ++limit)
        for (int count = -128; count < 128; count++)
            for (int pos : {-32768, -1, 0, 1, 32767})
                check(Suspension::covers_match(limit, count, pos) == (pos <= limit - count), "Last match included");
    for (int days : {-32768, -1, 0, 6, 32767}) {
        check(Suspension::covers_date(days, days - 1) && !Suspension::covers_date(days, days), "Final day excluded");
    }
    for (int stage : {-1, 0})
        for (int a : {-1, 5})
            for (int b : {-1, 11})
                for (int x : {-1, 0, 1})
                    for (int y : {-1, 0, 1}) {
                        Schedule schedule{a, b, x, y};
                        check(ProjectedFixture{std::int8_t(stage)}.counts(schedule) ==
                                  (stage == -1 && a >= 0 && b >= 0 && x >= 0 && x == y),
                              "Projected match");
                        check(schedule.calls == (stage != -1 ? 0
                                                 : a < 0     ? 1
                                                 : b < 0     ? 2
                                                 : x < 0     ? 3
                                                             : 4),
                              "Fixture access after a rejection");
                    }
}
} // namespace
int main() try {
    penalties();
    records();
    match();
    availability();
    std::cout << "Rulebook decisions checked across all reason, severity, contract and status bytes\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
