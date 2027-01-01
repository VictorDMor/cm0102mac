#include "compat/staff_records/files.hpp"
#include "compat/staff_records/standings.hpp"
#include "compat/staff_records/manager.hpp"
#include "compat/staff_records/reset.hpp"
#include "compat/staff_records/result.hpp"
#include "compat/staff_records/calendar.hpp"
#include "compat/staff_records/draw.hpp"
#include "compat/staff_records/event.hpp"
#include "compat/staff_records/supporters.hpp"
#include "compat/staff_records/transfer.hpp"
#include "compat/staff_records/honours.hpp"
#include "compat/staff_records/rounds.hpp"
#include "compat/staff_records/jobs.hpp"
#include "compat/staff_records/finals.hpp"
#include "compat/staff_records/division.hpp"
#include "compat/staff_records/champions.hpp"
#include "compat/staff_records/lifecycle.hpp"
#include "compat/staff_records/archive.hpp"
#include "compat/staff_records/description.hpp"
#include "compat/staff_records/staff_text.hpp"
#include "support/isolated_coverage.hpp"
#include <algorithm>
#include <random>

namespace cm::aot {
bool staff_records_reference(State&, std::uint32_t, bool);
void staff_records_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape staff_records_shape(Word);
}
namespace cm::checks::histories {
using namespace cm::checks::isolated;
namespace owner = cm::aot::staff_records;
using guest::Cpu;
Suite<staff_records_reference> suite("STAFF_RECORDS.CPP");
constexpr Word object = fixture + 0x100, pool = fixture + 0x200, running = fixture + 0x1060,
               message = fixture + 0x1100, staffFile = fixture + 0x1400, otherFile = fixture + 0x1800,
               staffIndex = fixture + 0x2000, otherIndex = fixture + 0x3000, person = fixture + 0x4000,
               entryData = fixture + 0x5800, list = fixture + 0x5900, items = fixture + 0x5a00,
               totals = fixture + 0x7000, staffCount = fixture + 0x6500, profiles = staffCount + 4,
               missing = 0xf0000000;
std::mt19937 random(0x10381110);

auto input(Word root) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x15000);
    s->memory.map(stack - 0x1300, 0x1400);
    s->memory.map(toc - 0x8000, 0x8000);
    s->pc = root;
    s->budget = 100000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    c.set({{1, stack}, {2, toc}, {3, object}, {4, person}, {5, entryData}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x4d94, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put32(toc - 0x7be4, staffCount);
    c.put32(toc - 0x79f4, profiles);
    c.put32(staffCount, 100);
    c.put32(profiles, 20);
    c.put8(running, 1);
    c.put32(object, staffFile);
    c.put32(object + 4, otherFile);
    c.put32(object + 8, totals);
    c.put32(object + 12, staffIndex);
    c.put32(object + 16, otherIndex);
    c.put32(person, 3);
    return s;
}
Change replace(Word when, Word field, Word value) {
    return [=](State& state, Effects& effects, Word at, unsigned) {
        if (effects.mutated || at != when) return;
        effects.mutated = true;
        Cpu(state).put32(field, value);
    };
}
Word service(State& s, Word target, unsigned i) {
    Cpu c(s);
    switch (target) {
    case 0x10739890: require(c.r(3) == pool + 0x63 && !c.r(4) && !c.r(5), "Source name"); break;
    case 0x10768810: return 2;
    case 0x1077b720: require(c.r(3) == message && c.r(4) == pool + 0x75 && c.r(5) == 2, "Format assertion"); break;
    case 0x10769b60: require(c.r(3) == pool + 0x82 && c.r(4) == message && !c.r(5), "Report assertion"); break;
    case 0x1076f7d0: require(c.r(3) == Word(-1) && !c.u8(running), "Exit after assertion"); break;
    default: throw std::runtime_error("Unexpected history call " + hex_address(target));
    }
    return 0xb0000000 + i;
}

#include "files.hpp"
#include "reset.hpp"
#include "manager.hpp"
#include "standings.hpp"
#include "result.hpp"
#include "calendar.hpp"
#include "draw.hpp"
#include "event.hpp"
#include "supporters.hpp"
#include "transfer.hpp"
#include "honours.hpp"
#include "rounds.hpp"
#include "jobs.hpp"
#include "finals.hpp"
#include "division.hpp"
#include "champions.hpp"
#include "lifecycle.hpp"
#include "archive.hpp"
#include "description.hpp"
#include "staff_text.hpp"

void playChecks() {
    require(rule_fixes_enabled(), "Expected corrected staff record rules");
    for (bool national : {false, true}) for (Word mask : {2, 3}) {
        for (Word goals : {0, 1, 2}) {
            auto s = matchInput(mask, goals, 1, true);
            Cpu c(*s);
            c.put8(team(1) + 20, national);
            const Plan plan{.reply = matchService};
            Services services(plan);
            owner::result(*s, &services);
            const auto points = c.u32(season(1) + 192);
            require(points && c.u32(season(1) + 212) == points &&
                    c.u32(season(1) + 196) == 558 + (national ? 0 : points) &&
                    c.u32(season(1) + 200) == (national ? points : 0), "Visitor credited to the right season");
        }
    }
    for (auto [entry, fn] : {std::pair<Word, Rewrite>{0x10383410, owner::winFinal},
                             {0x10383b70, owner::loseFinal}, {0x10384020, owner::placeFinal}}) {
        auto s = finalInput(entry);
        Cpu c(*s);
        c.put16(league + 24, 20);
        c.put16(team(1) + 492, 9930);
        c.put16(reportData + 402, 5200);
        c.put16(reportData + 0x664 + 402, 9949);
        const Plan plan{.reply = FinalService{}};
        Services services(plan);
        fn(*s, &services);
        require(c.u16(team(1) + 492) == 10000 && c.u16(reportData + 0x664 + 402) == 10000 &&
                c.u16(reportData + 402) == 5200, "Cap podium and report on the right side");
    }
}

// Impossibilities in the original instruction graph, checked by address.
// Each affected function still requires both outcomes everywhere else.
constexpr bool coveredSite(Word pc) {
    // Adding at least 50 to a signed byte cannot fall below -100.
    if ((pc >= 0x10382140 && pc < 0x1038214c) || (pc >= 0x10382220 && pc < 0x1038222c) ||
        (pc >= 0x1038276c && pc < 0x10382778) || (pc >= 0x103839c4 && pc < 0x103839d0)) return false;

    // Ten times the signed bound wraps to one word before division by
    // 65535. Its correction fits in [-32768,32768] so cannot scale again.
    if (pc >= 0x10384fb8 && pc < 0x10385324) return false;

    // Supporters use 21 minus a signed byte, so their draw is also bounded.
    if (pc >= 0x1038669c && pc < 0x10386774) return false;
    // Both player awards have already required a non-null person and
    // a signed trait above 15 before entering the news draw.
    return !(pc >= 0x10384ccc && pc < 0x10384cd4) && !(pc >= 0x10384d24 && pc < 0x10384df8) &&
           !(pc >= 0x10385854 && pc < 0x1038585c) && !(pc >= 0x103858ac && pc < 0x10385980);
}

constexpr bool bothWays(Word pc) {
    // These repeat the null test on the same squad member after a load.
    if (pc == 0x10382078 || pc == 0x103826fc || pc == 0x103830c8 || pc == 0x10383954) return false;
    // Both records missing already returned zero in the comparator.
    if (pc == 0x10389628) return false;
    // The award recipient is present and the bound is positive (see above).
    return pc != 0x10384c88 && pc != 0x1038581c && pc != 0x10384e1c && pc != 0x103859a4;
}

void report() {
    for (const auto& [entry, stats] : suite.totals) {
        require(stats.faults && stats.changed && stats.result_control &&
                    (stats.called.empty() || (stats.interrupted && stats.call_control)), "Boundaries " + hex_address(entry));
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    check_coverage("STAFF_RECORDS.CPP", suite.totals, staff_records_shape, coveredSite, bothWays);
}
} // namespace cm::checks::histories

int main(int argc, char** argv) try {
    using namespace cm::checks::histories;
    if (argc == 2 && std::string_view(argv[1]) == "--play") {
        playChecks();
        return 0;
    }
    require(argc == 1 && !rule_fixes_enabled(), "Expected original staff record rules");
    histories();
    resets();
    appointments();
    rankingChecks();
    resultChecks();
    periodChecks();
    drawChecks();
    eventChecks();
    supportersChecks();
    saleChecks();
    honourChecks();
    roundChecks();
    jobChecks();
    finalChecks();
    divisionChecks();
    championChecks();
    lifetimeChecks();
    archiveChecks();
    clubTextChecks();
    staffTextChecks();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
