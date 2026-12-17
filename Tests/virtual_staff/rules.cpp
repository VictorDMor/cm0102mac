#include "virtual_staff/fill.hpp"
#include "virtual_staff/generation.hpp"
#include "virtual_staff/matches.hpp"
#include "virtual_staff/selection.hpp"

#include <array>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
using namespace cm::engine::virtual_staff;
void check(bool pass) {
    if (!pass) throw std::runtime_error("Virtual staff rule");
}
void positions() {
    using enum Position;
    for (unsigned mask = 0; mask < 1024; ++mask) {
        std::array<int, 10> ratings{};
        for (unsigned i = 0; i < 10; ++i) ratings[i] = (mask >> i & 1) ? 20 : 14;
        auto read = [&](Rating r) { return ratings[unsigned(r)]; };
        Position expected = none;
        if (mask & 1)
            expected = keeper;
        else if (mask & 6)
            expected = (mask & 128) ? left_back : (mask & 256) ? right_back : centre_back;
        else if (mask & 56)
            expected = (mask & 128) ? left_midfield : (mask & 256) ? right_midfield : centre_midfield;
        else if (mask & 64)
            expected = attacker;
        check(classify(read) == expected);
        // Template generation requires exact roles. Classification also
        // accepts the three specialist ratings and a missing side.
        constexpr unsigned required[] = {1, 130, 258, 514, 144, 528, 272, 64};
        for (unsigned i = 0; i < 8; ++i)
            check(template_fits(Position(i), read) == ((mask & required[i]) == required[i]));
        ratings[0] = 19;
        check(classify(read) == keeper && !template_fits(keeper, read));
    }
    const auto invalid = [](Rating) -> int { throw std::runtime_error("Unexpected rating for an invalid role"); };
    check(!template_fits(none, invalid) && !template_fits(Position(8), invalid));
    check(!assigned_squad([](unsigned i, bool) {
        return i == 0 ? Link::assigned : i == 49 ? Link::foreign : Link::ordinary;
    }));
    check(assigned_squad([](unsigned i, bool) { return i == 49 ? Link::assigned : Link::ordinary; }));
    check(strength(false, 5000, [] { return 7; }, [] { return 8; }) == 100);
    check(strength(true, 5000, [] { return 7; }, [] { return 8; }) == 8);
    check(strength(false, 5001, [] { return 7; }, [] { return 8; }) == 7);
    check(strength(true, 5001, [] { return 7; }, [] { return 8; }) == 90);
    check(cohort(2000) == 1998 && cohort(2001) == 2001 && cohort(65535) == 65535);
    check(selection_flag(true, true) == 8 && selection_flag(false, false) == 1);
}

void template_draws() {
    for (unsigned n : {1u, 2u, 123u, 29999u, 30000u}) {
        for (unsigned sample : {0u, 1u, 16383u, 16384u, 32767u}) {
            const auto choice =
                select_template(Position::keeper, n, [=] { return sample; }, [](unsigned, Rating) { return 20; });
            check(choice.index == std::uint64_t(sample) * n / 32768 && choice.index < n && choice.attempts == 1 &&
                  choice.matched);
        }
    }
    for (unsigned hit : {2u, 999u, 1000u, 1001u}) {
        unsigned draws = 0, reads = 0;
        const auto selected = select_template(
            Position::keeper, 2, [&] { return ++draws == 1000 ? 32767u : 0u; },
            [&](unsigned index, Rating field) {
                check(index == (draws == 1000) && field == Rating::keeper);
                return ++reads == hit ? 20 : 19;
            });
        check(draws == (hit > 1000 ? 1000 : hit) && reads == draws && selected.attempts == draws);
        check(selected.index == (hit >= 1000) && selected.matched == (hit <= 1000));
    }
}

void reservations() {
    check(block(-1, false, true).action == Reservation::report);
    check(block(-1, true, true).action == Reservation::leave);
    for (int i = 0; i < 16; ++i) {
        check(block(i, true, true).offset == 50 * i && block(i, true, false).offset == 50 * i + 25);
        check(block(i, false, true).offset == 900 + 25 * i);
        check(reservation_index(4000, 3999 - i) == i);
    }
    check(block(-2, true, true).offset == 800 && block(-3, true, false).offset == 875);
    check(!move_required(24) && move_required(25) && !move_required(0xffffffff));
    unsigned calls = 0;
    const auto slot = [&](Side s) { return std::int16_t(s == Side::home ? 2 : 7); };
    const auto manager = [&](Side s) {
        ++calls;
        return s == Side::away;
    };
    check(choose_slot(9, manager, slot) == 9 && calls == 0);
    check(choose_slot(-1, manager, slot) == 7 && calls == 2);
    check(choose_slot(-1, [](Side) { return false; }, slot) == -2);
    check(choose_slot(-1, [](Side) { return true; }, slot) == 2);
}

struct Match {
    bool known, again, sufficient;
    std::string order{};
    bool registered() { return known; }
    void reserve_slot() { order += 'S'; }
    void fill(Side side) { order += side == Side::home ? 'H' : 'A'; }
    void publish() { order += 'P'; }
    bool retry() { return again; }
    bool enough() {
        order += '?';
        return sufficient;
    }
    void report() { order += '!'; }
    void discard() { order += '-'; }
    void rebuild() {
        order += '+';
        again = true;
        prepare_match(*this);
    }
};
void setup() {
    for (unsigned i = 0; i < 8; ++i) {
        Match m{bool(i & 1), bool(i & 2), bool(i & 4)};
        prepare_match(m);
        check(m.order == (m.known ? "" : (i & 2) ? "SHAP" : m.sufficient ? "SHAP?" : "SHAP?!-+SHAP"));
    }
    unsigned lookups = 0;
    auto first = [&](unsigned i) {
        ++lookups;
        return i == 0;
    };
    check(!eligible(false, first) && !lookups);
    check(!eligible(true, first) && lookups == 1);
    check(!additional_league(true, [] { return true; }, first) && lookups == 2);
    check(additional_league(true, [] { return true; }, [](unsigned) { return false; }));
}

struct Plan {
    unsigned bits;
    int total = -1, regular = -1;
    unsigned reads = 0, queries = 0;
    bool test(unsigned bit) const { return bits >> bit & 1; }
    bool national_side() { return test(0); }
    void capacity(unsigned n) { total = int(n); }
    bool managed_club() { return test(1); }
    void prefer_until(int n) { regular = n; }
    bool managed_nation() { return test(1); }
    void read_quotas() { total = 27; }
    bool shared() { return test(2); }
    bool has_secondary() { return test(3); }
    void only_primary() { total = 19; }
    bool managed_parent() { return test(4); }
    bool busy() { return test(5); }
    bool present() { return test(6); }
    bool requested() { return test(7); }
    bool permitted() { return test(8); }
    bool has_capacity() {
        ++queries;
        return test(9);
    }
    bool over_capacity() {
        ++queries;
        return test(10);
    }
    int pool_size() {
        ++reads;
        return test(11) ? 501 : 500;
    }
    void clear_quotas() { total = 0; }
};
void quotas() {
    for (unsigned i = 0; i < 4096; ++i) {
        Plan p{i};
        bool allow = set_quotas(p);
        if (!p.national_side()) {
            check(allow && p.total == 50 && p.regular == (p.managed_club() ? -1 : 20));
        } else if (p.managed_nation()) {
            check(!allow && p.total == -1);
        } else if (!p.shared()) {
            check(allow && p.total == (p.has_secondary() ? 27 : 19));
        } else {
            bool denied = p.managed_parent() && (p.busy() || !p.present() || (!p.requested() && !p.permitted()));
            const bool consulted = !denied && (!p.test(9) || p.test(10));
            check(allow != denied && p.reads == consulted && p.queries == (denied ? 0u : 1u + p.test(9)));
            check(p.total == ((consulted && p.test(11)) ? 0 : 27));
            continue;
        }
        check(!p.queries && !p.reads);
    }
    for (unsigned i = 0; i < 16; ++i) {
        const bool nation = i & 1, regular = i & 2, active = i & 4, additional = i & 8;
        unsigned calls = 0;
        auto t = targets(
            nation,
            [&] {
                calls |= 1;
                return regular;
            },
            [&] {
                calls |= 2;
                return active;
            },
            [&] {
                calls |= 4;
                return additional;
            });
        check(t.young == (nation ? regular : active || additional) && t.alternate == (nation && !regular));
        check(calls == (nation ? 1u : active ? 2u : 6u));
    }
}

struct Candidates {
    unsigned available = 0, selected = 0, positions = 0;
    bool withdraw_temporary() { return false; }
    bool empty() { return false; }
    bool unavailable() { return false; }
    bool belongs() { return true; }
    void count_selection() { ++selected; }
    bool injured() { return selected == 1; }
    bool suspended() { return selected == 2; }
    void count_position() {
        ++available;
        ++positions;
    }
};
struct Pass {
    unsigned index = 0, offered = 0, accepted = 0, rounds = 0;
    bool can_add() { return offered < 25; }
    void begin_pass() {
        index = 0;
        ++rounds;
    }
    bool can_visit() { return index < 8 && can_add(); }
    bool shortage() { return rounds <= 4; }
    void seed_position() { check(index == offered % 8); }
    bool is_nation() { return false; }
    bool primary_shortage() { return true; }
    void create_primary() { check(false); }
    bool shares_selection() { return false; }
    bool secondary_enabled() { return false; }
    bool below_secondary_quota() { return false; }
    void create_secondary() { check(false); }
    bool secondary_limit() { return false; }
    bool active_league() { return true; }
    bool short_of_regulars() { return false; }
    bool under_twenty() { return false; }
    bool below_limit() { return offered < 20; }
    void create_regular() { ++accepted; }
    bool special() { return offered > 20; }
    void create_special() { ++accepted; }
    bool can_use_fallback() { return false; }
    void create_fallback() { check(false); }
    void advance() { ++offered; }
    void next_position() { ++index; }
    bool made_progress() { return rounds <= 4; }
};
void fill() {
    Candidates c;
    for (unsigned n = 0; n < 3; ++n) assess_player(c);
    check(c.selected == 3 && c.available == 1 && c.positions == 1);
    Pass p;
    fill_positions(p);
    check(p.offered == 25 && p.accepted == 24 && p.rounds == 4);
    check(player_seed(0, 7, 2) == 1007u * 10002 && player_seed(0xffffffff, 5, 9) == 0);
}
} // namespace
int main() try {
    positions();
    template_draws();
    reservations();
    setup();
    quotas();
    fill();
    std::cout << "1024 rating combinations, 4096 quota plans, bounded template draws, setup and fill rules passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
