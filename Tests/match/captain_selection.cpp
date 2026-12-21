// B3. Exercise the original picker and its production hook with controlled
// candidate scores. The manager, staff record and player have distinct IDs.
#include "match_man_adapter.hpp"
#include "match_man_selection_detail.hpp"
#include "routine_check.hpp"
#include "rule_fixes.hpp"
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace {
using namespace cm::aot;
using namespace cm::aot::match_man;
using guest::Cpu;
constexpr std::uint32_t picker = 0x102102d0, rating = 0x10210800;
constexpr std::uint32_t base = 0x60000000, side = base, list = base + 0x100;
constexpr std::uint32_t first = base + 0x200, second = base + 0x300;
constexpr std::uint32_t pool = base + 0x1000, toc = base + 0x8000, stack = base + 0xf000;

void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

bool controlled_ratings(State& s) {
    Cpu c(s);
    if (s.pc == rating) c.set(3, c.r(3) == first ? 17 : 18);
    else if (s.pc == selection_calls::attribute_rating) c.set(3, c.r(4));
    else return false;
    c.finish();
    return true;
}

void check(bool corrected) {
    auto state = std::make_unique<State>();
    auto& s = *state;
    Cpu c(s);
    s.memory.map(base, 0x10000);
    c.put32(toc + slots::constants, pool);
    c.put_f64(pool + 0x40, 1.10);
    c.put_f64(pool + 0x2a8, 100.0);
    c.put64(pool + 0x90, 0x4330000080000000ull);
    c.put32(list, first);
    c.put32(list + 4, second);
    c.put32(first + person::player, first);
    c.put32(second + person::player, second);
    c.put32(first + person::id, 11);
    // Route both rating calls through the dispatcher on both paths.
    RoutineChecker route([](std::uint32_t entry) { return entry == picker; }, 0, 0);
    routine_checker = &route;
    dispatch_probe = controlled_ratings;
    const auto pick = [&](bool original = false) {
        c.set({{1, stack}, {2, toc}, {3, side}, {4, list}, {5, 2}});
        c.set_lr(return_sentinel);
        s.pc = picker;
        s.budget = s.executed + 10000;
        if (original) match_man_run_original(s, picker);
        else run_until(s, return_sentinel);
        require(c.sp() == stack && s.pc == return_sentinel, "Picker failed to return to its caller");
        return c.r(3);
    };

    // The first candidate keeps 17. The second starts at 18 and loses
    // on a tie, since only a strictly higher score replaces the first.
    // An 84-byte stride walks the five aligned remainders. The last
    // address gives -4 in the original's signed division (12 unsigned).
    constexpr auto aligned = base + 0x600 - (base + 0x600) % 20;
    s.memory.map(0x90000000, 0x1000);
    for (unsigned i = 0; i < 6; ++i) {
        const auto manager = base + 0x2000 + 0x80 * i;
        const auto staff = i == 5 ? 0x90000008u : aligned + 84 * i;
        c.put32(side + selection_side::manager, manager);
        c.put32(side + selection_side::manager_staff, staff);
        c.put32(manager + person::staff, staff);
        c.put32(staff, 8);
        c.put8(staff + staff_data::judging_current, 13);
        c.put32(manager + person::id, 1);
        c.put32(second + person::id, 17);
        const auto historical = std::int32_t(staff) % 20 < 12 ? second : first;
        require(pick(true) == historical, "Original address-dependent control failed");
        require(pick() == (corrected ? second : historical), "Moving staff changed the selection");
        c.put32(manager + person::id, 2);
        require(pick() == (corrected ? first : historical), "Manager identity ignored");
        c.put32(second + person::id, 37);
        require(pick() == (corrected ? second : historical), "Player identity ignored");
        c.put32(side + selection_side::manager, 0);
        require(pick() == (corrected ? first : historical), "Missing manager must use the staff ID");
        c.put32(staff, 2);
        require(pick() == (corrected ? second : historical), "Staff-only evaluator identity ignored");
        c.put32(staff, 8);
        c.put8(staff + staff_data::judging_current, 17);
        require(pick() == second, "Equality at the judging threshold must skip the adjustment");
        c.put32(side + selection_side::manager_staff, 0);
        require(pick() == second, "Missing staff must keep the base scores");
    }
    // A negative player ID skips the adjustment. The arithmetic shift
    // during the ID test still leaves the original carry in XER.
    c.put32(side + selection_side::manager_staff, aligned);
    for (auto id : {-1, -19}) {
        c.put32(second + person::id, std::uint32_t(id));
        require(pick(true) == second, "Unexpected signed-ID control");
        const auto carry = s.r<1>(guest::reg::xer_ca);
        require(carry == (id == -1), "Signed-ID control missed a carry case");
        s.wr<1>(guest::reg::xer_ca, 1 - carry);
        require(pick() == second && s.r<1>(guest::reg::xer_ca) == carry, "Division by 20 changed XER carry");
    }
    dispatch_probe = nullptr;
    routine_checker = nullptr;
}
}  // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "Expected a rule mode");
    const bool corrected = std::string_view(argv[1]) == "corrected";
    require(corrected || std::string_view(argv[1]) == "original", "Unknown rule mode");
    require(rule_fixes_enabled() == corrected, "Unexpected rule mode");
    check(corrected);
    std::cout << "Captain selection passed in " << argv[1] << " mode\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
