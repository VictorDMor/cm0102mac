#include "compat/match_attendance/demand.hpp"
#include "contract.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool match_attendance_reference(State&, std::uint32_t, bool);
void match_attendance_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
}
namespace cm::checks::isolated {
Shape match_attendance_shape(Word);
}

namespace cm::checks::attendance {
using namespace cm::checks::isolated;
Suite<match_attendance_reference> suite("Attendance");

Word reply(State& s, Word target, unsigned) {
    guest::Cpu c(s);
    if (target == 0x10780fd8) {
        c.put32(c.sp() + 0x14, c.r(2));
        c.set(2, 0x1212);
        c.set_f(1, std::sqrt(c.f(1)));
        return 0;
    }
    if (target == 0x1077b770) return 0x1245789a;
    if (target == 0x10494d20 || target == 0x104abf40) return 0;
    if (target == 0x10459b50) return form;
    if (target == travel_entry) {
        c.set_f(1, c.r(6) == locations ? .87 : .45);
        return 0;
    }
    if (target == draw_entry) return 1;
    throw std::runtime_error("Unexpected call " + hex_address(target));
}

auto writes(const Effects& effects) {
    std::vector<std::array<std::uint64_t, 3>> result;
    for (const auto& item : effects.log)
        if (item.kind == 2 && (item.address < stack - 0x400 || item.address >= stack + 0x100))
            result.push_back({item.address, item.size, item.value});
    return result;
}

void check(const State& initial, Rewrite body, const Reply& service = reply, unsigned stop = 0, bool fault = false) {
    auto& stats = suite.totals[initial.pc];
    const auto label = hex_address(initial.pc) + " #" + std::to_string(stats.returned);
    auto reference = clone(initial), actual = clone(initial);
    Coverage coverage;
    Plan plan{.reply = service, .stop_at = stop, .fault = fault};
    Services old(plan), modern(plan);
    Effects before, after;
    std::string error;
    {
        Scope<Coverage> evidence(active_sites, &coverage);
        error = suite.run(*reference, old, before, nullptr);
    }
    require(plan.accepts(error, old.interrupted), label + " original " + error);
    const auto observed = suite.run(*actual, modern, after, body);
    require(error == observed && plan.accepts(observed, modern.interrupted), label + " C++ " + observed);
    const auto trace = [&] {
        require(old.calls.size() == modern.calls.size(), label + " call count");
        for (unsigned i = 0; i < old.calls.size(); ++i) {
            const auto& a = old.calls[i];
            const auto& b = modern.calls[i];
            require(a.target == b.target && a.back == b.back, label + " call order");
            abi(a.inputs, b.inputs, a.target, true, label + " call " + hex_address(a.back));
        }
    };
    trace();
    memory(*reference, *actual, label, fault);
    require(writes(before) == writes(after), label + " write order");
    if (stop || fault) {
        if (stop) ++stats.interrupted;
        else ++stats.faults;
        return;
    }
    const auto result_check = [&] { abi(reference->registers, actual->registers, initial.pc, false, label); };
    result_check();
    stats.sites.insert(coverage.sites.begin(), coverage.sites.end());
    stats.edges.insert(coverage.edges.begin(), coverage.edges.end());
    for (const auto& call : old.calls) stats.continuations.emplace(call.target, call.back);
    ++stats.returned;

    // Corrupt only the tested side after an accepted comparison. A control
    // succeeds only when the corresponding contract rejects that change.
    if (!stats.result_control) {
        const bool floating = initial.pc == travel_entry;
        actual->registers[floating ? guest::reg::fpr(1) : 12] ^= 1;
        try { result_check(); }
        catch (const std::runtime_error& e) {
            stats.result_control = std::string_view(e.what()).starts_with(label + (floating ? " FPR1" : " GPR"));
        }
        require(stats.result_control, label + " missed result mutation");
    }
    if (!stats.call_control && !modern.calls.empty() && (initial.pc != calculate_entry || modern.calls.size() >= 2)) {
        if (modern.calls.size() >= 2) std::swap(modern.calls[0], modern.calls[1]);
        else modern.calls.front().back ^= 4;
        try { trace(); }
        catch (const std::runtime_error& e) { stats.call_control = e.what() == label + " call order"; }
        require(stats.call_control, label + " missed call mutation");
    }
}

void helpers() {
    auto s = input(draw_entry);
    guest::Cpu c(*s);
    for (Word bound : {0u, 1u, 0xffffffffu, 37u, 65535u, 65536u, 0xffff0001u, 0xffff0000u,
                       0x80000000u, 0x7fffffffu, 0x40000000u, 214748364u, 214748365u}) {
        for (Word last : {0u, 2u, 4u}) {
            c.set(3, bound);
            c.put32(end, samples + last);
            check(*s, owner::draw);
        }
    }
    s = input(travel_entry);
    guest::Cpu t(*s);
    for (auto distance : {0., 2., 7.5, 17.}) for (auto kind : {0, 5, 10})
        for (int change = 0; change < 8; ++change) {
            t.put_f64(locations, distance);
            t.put_f64(locations + 8, change == 5 ? 2.5 : 0.);
            t.put16(game + 0x30, change & 1 ? 160 : 130);
            t.put8(game + 0x3a, kind);
            t.put8(game + 0x3c, (change >> 1) & 1);
            t.set_f(1, change >= 6 ? 15 : 4);
            t.put8(nation + 0x11c, change & 1 ? 2 : 0);
            t.put32(home + 0x2c, change & 4 ? nation : other);
            check(*s, owner::travel);
        }
}
void fixtures() {
    auto s = input(calculate_entry);
    guest::Cpu c(*s);
    populate(c);
    auto run = [&] { check(*s, owner::calculate); };
    c.set(4, 0); run();
    c.set(4, game); run();
    c.set(5, 0); run();
    c.set(5, result);
    for (int kind : {0, 5, 6, 8, 9, 10}) for (int stage : {130, 150, 160, 0})
        for (int reputation : {0, 4200, 5200, 5900, 9200}) {
            c.put8(game + 0x3a, kind);
            c.put16(game + 0x30, stage);
            c.put16(game + 0x32, stage);
            c.put16(home + 0x1ec, reputation);
            c.put16(away + 0x1ec, 9500 - reputation);
            run();
        }
    c.put8(game + 0x3c, 1); run();
    c.put32(game + 0x18, 0); run();
    c.put8(game + 0x3c, 0);
    c.put32(game + 0x18, venue);
    for (auto ground : {venue, home_ground, away_ground}) {
        c.put32(ground + 0x10, 0);
        for (Word n : {0u, 1u, 127u, 65536u, 0xffff0000u}) {
            c.put32(cells + 4, n);
            for (Word i = 0; i < 5; ++i) {
                c.put32(end, samples + i * 2);
                run();
            }
        }
    }
}

void variants() {
    auto s = input(calculate_entry);
    guest::Cpu c(*s);
    populate(c);
    auto run = [&] { check(*s, owner::calculate); };
    // The fallback allocates two small crowds, then still applies the
    // final reduction and, on underflow, one replacement draw.
    c.put32(game + 0x18, 0);
    for (auto n : {0, 1, 40000, 100000}) {
        c.put32(home + 8, n);
        c.put32(away + 8, n);
        for (int last = 0; last <= 4; ++last) {
            c.put32(end, samples + last * 2);
            for (int extra : {0, 49}) {
                c.put32(salt, 0);
                for (int j = 0; j < 6; ++j) c.put16(samples + j * 2, j == 3 ? extra : 0);
                run();
            }
        }
    }
    populate(c);
    for (int field : {0x74, 0x78, 0x7c}) {
        c.put32(home + field, away);
        c.put32(away + field, home);
        run();
        c.put32(home + field, 0);
        c.put32(away + field, 0);
    }
    c.put32(away_ground + 0x10, locations);
    c.put8(game + 0x3b, 1);
    for (int mode : {0, 1}) {
        c.put8(game + 0x3c, mode);
        for (int cap : {0, 1499, 1500, 9000, 16000, 65000}) {
            c.put32(venue + 4, cap);
            for (int support : {0, 107, 6000, 14000, 250000}) {
                c.put32(home + 8, support);
                c.put32(away + 8, support);
                for (int rep : {17, 4250, 10000}) {
                    c.put16(home + 0x1ec, rep);
                    run();
                }
            }
        }
    }
    populate(c);
    c.put8(game + 0x3c, 0);
    c.put8(home + 0x23e, 1);
    for (int strength : {0, 1, 4, 5, 8, 9, 12, 13, 18}) {
        c.put16(division + 0x18, strength);
        for (int refs : {0, 100, 40000}) {
            c.put32(home + 8, refs);
            c.put32(home + 12, 0);
            c.put32(home + 16, 40000);
            run();
        }
    }
    populate(c);
    c.put8(form + 0x78, 3);
    c.put8(form + 4, 5);
    for (int strength : {7, 18}) for (int field : {0x1c, 0x44, 0x30, 0x58})
        for (int count : {0, 2, 3, 4, 7}) {
            c.put16(division + 0x18, strength);
            c.put32(form + field, count);
            for (auto group : {1, 2}) for (auto previous : {1, 3, 7}) for (auto current : {1, 2, 7}) {
                c.put8(form + 0x77, group);
                c.put8(form + 0x75, previous);
                c.put8(form + 0x76, current);
                run();
            }
            c.put32(form + field, 0);
        }
    c.put8(form + 4, 4); run();

    std::mt19937 rng(0x104b0b90);
    for (unsigned i = 0; i < 450; ++i) {
        populate(c);
        const auto kind = std::array{0, 5, 6, 8, 9, 10}[rng() % 6];
        c.put8(game + 0x3a, kind);
        c.put16(game + 0x30, std::array{130, 150, 160, 10}[rng() % 4]);
        c.put16(game + 0x32, rng() % 2 ? 160 : 0);
        c.put16(game + 0x34, rng() % 32);
        c.put8(competition + 0x43, rng() % 4);
        c.put16(division + 0x18, rng() % 21);
        c.put16(home + 0x1ec, rng() % 10001);
        c.put16(away + 0x1ec, rng() % 10001);
        c.put32(home + 8, rng() % 100001);
        c.put32(away + 8, rng() % 100001);
        c.put32(home + 12, rng() % 3000);
        c.put32(away + 12, rng() % 3000);
        c.put32(home + 0x30, rng() % 3 ? division : 0);
        c.put32(away + 0x30, rng() % 3 ? division : 0);
        c.put32(venue + 4, rng() % 50000);
        c.put32(venue + 0x10, locations + 56 * (rng() % 3));
        c.put32(end, samples + 2 * (rng() % 5));
        if (i % 17 == 0) c.put32(game + 0x14, 0);
        if (i % 11 == 0) c.put32(home + 0x3c, 0);
        if (i % 7 == 0) c.put32(away + 0x3c, 0);
        if (i % 3 == 0) c.put32(competition + 8, 0);
        if (i % 5 == 0) c.put32(rows, 0);
        if (i % 19 == 0) c.put32(cells + 8, 0);
        if (i % 23 == 0) { c.put32(cells + 12, 0); c.put32(home + 0x30, 0); }
        check(*s, owner::calculate, [=](State& x, Word target, unsigned n) -> Word {
            if (target == 0x10494d20 && (i % 17 == 0 || i % 23 == 0)) return 1;
            if (target == 0x104abf40 && i % 11 == 0) return 1;
            if (target == 0x10459b50 && i % 13 == 0) return 0;
            if (target == travel_entry) {
                guest::Cpu(x).set_f(1, i % 2 == 0 ? .10 : .96);
                return 0;
            }
            return reply(x, target, n);
        });
    }
}

// Both sides are normalized to [1,65]. The loop counter can only be
// zero or one. In round 130 the special 3.0 floor is tested only when
// the weight is already below 2.5. The home club was dereferenced
// unconditionally before either late null test. The last branch
// would need a signed 32-bit dividend / 65535 above 65535.
bool can_take(Word site) {
    switch (site) {
    case 0x104b0db8: case 0x104b0dcc: case 0x104b0ef4:
    case 0x104b10e4: case 0x104b1960: case 0x104b1da4: case 0x104b2304:
        return false;
    default: return true;
    }
}
bool can_reach(Word pc) {
    return pc != 0x104b0dc4 && !(pc >= 0x104b2318 && pc < 0x104b2684);
}

void edge_cases() {
    auto s = input(calculate_entry);
    guest::Cpu c(*s);
    populate(c);
    c.put32(cells + 12, 0);
    c.put32(home + 0x30, 0);
    check(*s, owner::calculate);
    populate(c);
    c.put8(game + 0x3a, 8);
    c.put16(game + 0x30, 150);
    c.put16(division + 0x18, 1);
    c.put16(home + 0x1ec, 6000);
    c.put16(away + 0x1ec, 9000);
    check(*s, owner::calculate);
    // -1 has a zero remainder for every sample, keeping all three
    // pointers at the first city even in the signed-bound test.
    c.put32(cells + 4, 0xffffffffu);
    for (Word stadium : {venue, home_ground, away_ground}) c.put32(stadium + 0x10, 0);
    check(*s, owner::calculate);
}

void failures() {
    auto s = input(draw_entry);
    guest::Cpu c(*s);
    c.put32(end, samples);
    c.set(3, 70000);
    for (unsigned stop : {1, 2}) check(*s, owner::draw, reply, stop);
    c.put32(cursor, fixture + 0x2200);
    c.put32(end, fixture + 0x2400);
    check(*s, owner::draw, reply, 0, true);
    auto distance = input(travel_entry);
    check(*distance, owner::travel, reply, 1);
    guest::Cpu(*distance).set(6, fixture + 0x2000);
    check(*distance, owner::travel, reply, 0, true);
    auto match = input(calculate_entry);
    guest::Cpu m(*match);
    populate(m);
    for (unsigned stop : {1, 3, 5, 6}) check(*match, owner::calculate, reply, stop);
    m.set(5, fixture + 0x2000 - 4); // First word maps, second store faults.
    check(*match, owner::calculate, reply, 0, true);
}
} // namespace cm::checks::attendance

int main() try {
    using namespace cm::checks::attendance;
    helpers();
    fixtures();
    variants();
    edge_cases();
    failures();
    check_coverage("Attendance", suite.totals, match_attendance_shape, can_reach, can_take);
    require(suite.totals.size() == 3, "Expected all three entries");
    for (const auto& [entry, cases] : suite.totals) {
        require(cases.result_control && cases.call_control && cases.interrupted && cases.faults,
                "Missing negative controls for " + hex_address(entry));
        std::cout << hex_address(entry) << " " << cases.returned << " cases, " << cases.sites.size() << " sites, "
                  << cases.interrupted << " interrupted, " << cases.faults << " fault(s)\n";
    }
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
