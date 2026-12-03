// Original-versus-C++ checks of the league engine (the Italian series and the English leagues) from a real career state
// (--world, a captured snapshot). The harness is competition_engine_checks.cpp, shared with the other competition
// engines; this file is the league family: its descriptor, case registry, case counts and the proofs it carries
// (volatile registers, accepted trace findings, typed sites). See league_engine_checks.hpp for the case lists.
#include "league_engine_checks.hpp"
#include "competition_engine_checks.hpp"
#include "league_engine_adapter.hpp"
#include <iostream>
#include <map>

using namespace cm::aot;
using namespace cm::aot::league_engine_checks;
namespace ce = cm::aot::competition_engine_checks;

namespace {
// An entry is exempt from the comparison of r4-r10 only with the listing's proof that no caller can read them
// (league_engine_volatile_free.inc); tools/register_contract.py --after ENTRY lists the direct callers' reads.
constexpr std::uint32_t volatile_free[] = {
#include "league_engine_volatile_free.inc"
    0,
};
// league_engine_volatile_read.inc gives the proof for the entries compared on some of r4-r10 only.
constexpr ce::VolatileRead volatile_read[] = {
#include "league_engine_volatile_read.inc"
    {0, 0},
};
// Argument findings accepted with evidence for native-first entries (league_engine_trace_accepted.inc).
#define LEAGUE_ENGINE_TRACE_ACCEPTED(back, target, reg, reason) ce::AcceptedFinding{back, target, reg, reason},
constexpr ce::AcceptedFinding accepted_findings[] = {
#include "league_engine_trace_accepted.inc"
    ce::AcceptedFinding{0, 0, 0, "end of the list"},
};
#undef LEAGUE_ENGINE_TRACE_ACCEPTED
// The other unit's routines the rewrites call typed (another unit's C++, in place: enter/direct and the typed call), by
// the address after the original's `bl` and the callee. Each is checked by the memory comparison, not the trace.
// league_engine_typed_sites.inc: one `{return address, callee},` per site, each with the reason it is not traced.
    static constexpr std::pair<std::uint32_t, std::uint32_t> typed_sites[] = {
#include "league_engine_typed_sites.inc"
        {0, 0},
    };

ce::CaseRegistry registry;

// The case counts: per entry, per role and per series (the unfiltered lists), printed first.
void print_case_counts(const std::vector<Case>& cases) {
    {
        std::map<std::uint32_t, std::uint64_t> defined;
        for (const auto& item : cases) ++defined[item.entry];
        std::map<std::string, std::uint64_t> per_role, per_series;
        std::vector<std::uint32_t> without;
        for (const auto& row : role_rows()) {
            const auto count = defined.count(row.entry) ? defined[row.entry] : 0;
            per_role[role_name(row.role)] += count;
            per_series[series_name[row.series]] += count;
            if (!count) without.push_back(row.entry);
        }
        std::cout << "cases by role:";
        for (const auto& [name, count] : per_role) std::cout << ' ' << name << '=' << count;
        std::cout << "\ncases by series:";
        for (const auto& [name, count] : per_series) std::cout << ' ' << name << '=' << count;
        std::cout << "\nentries with no case: " << without.size() << '\n';
        for (const auto entry : without) std::cout << "  no case for " << hex_address(entry) << '\n';
    }
}
}

namespace cm::aot::league_engine_checks {
CaseBlock::CaseBlock(const char* name, CaseList list) {
    registry.blocks.emplace_back(name, [list = std::move(list)](State& s, std::vector<Case>& cases) {
        const Scenario scenario{s};
        list(scenario, cases);
    });
}
}

int main(int argc, char** argv) {
    static const ce::Family family{
        .binary = "cm-league-engine-checks",
        .description = "Italian series",
        .env_prefix = "CM_LEAGUE_ENGINE",
        .routines_file = "league_engine_routines.inc",
        .family_code = family_code,
        .routine_count = module_routines,
        .lists = league_engine_lists,
        .code = league_engine_code,
        .end_of = league_engine_end,
        .results = league_engine_results,
        .entries = league_engine_entries,
        .production_entries = league_engine_production_entries,
        .run_original = league_engine_run_original,
        .run_rewrite = league_engine_run_rewrite,
        .set_declining = [](bool declining) { league_engine_declining = declining; },
        .volatile_free = std::span<const std::uint32_t>(volatile_free).first(std::size(volatile_free) - 1),
        .volatile_read = std::span<const ce::VolatileRead>(volatile_read).first(std::size(volatile_read) - 1),
        .accepted = std::span<const ce::AcceptedFinding>(accepted_findings).first(std::size(accepted_findings) - 1),
        .typed_sites = std::span<const std::pair<std::uint32_t, std::uint32_t>>(typed_sites).first(std::size(typed_sites) - 1),
        .registry = &registry,
        .prepare_world = prepare_world,
        .print_case_counts = print_case_counts,
    };
    return ce::run_checks(argc, argv, family);
}
