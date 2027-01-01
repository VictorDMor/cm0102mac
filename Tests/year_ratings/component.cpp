#include "compat/year_ratings/archive.hpp"
#include "compat/year_ratings/ratings.hpp"
#include "compat/year_ratings/attack.hpp"
#include "compat/year_ratings/selection.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool year_ratings_reference(State&, std::uint32_t, bool);
void year_ratings_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape year_ratings_shape(Word);
}
namespace cm::checks::annual {
using namespace cm::checks::isolated;
namespace owner = cm::aot::year_ratings;
using guest::Cpu;
Suite<year_ratings_reference> suite("YEAR_RATINGS.CPP");
constexpr Word table = fixture + 0x100, stream = fixture + 0x900, day = fixture + 0x200, rows = fixture + 0x1000,
               pool = fixture + 0x500, running = fixture + 0x580, message = fixture + 0x600;
std::mt19937 random(0x1044e220);

auto input(Word root) {
    auto s = std::make_unique<State>();
    s->memory.map(fixture, 0x10000);
    s->memory.map(stack - 0x800, 0x900);
    s->memory.map(toc - 0x8000, 0x8000);
    s->pc = root;
    s->budget = 100000;
    Cpu c(*s);
    for (unsigned i = 0; i < 32; ++i) c.set(i, random());
    c.set({{1, stack}, {2, toc}, {3, table}, {4, stream}});
    c.set_lr(return_sentinel);
    c.put32(toc - 0x49c4, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    c.put32(table, rows);
    c.put32(table + 4, 3);
    c.put32(table + 8, 400);
    c.put16(table + 12, 364);
    c.put16(table + 14, 0x5a4d);
    return s;
}

void lifetime() {
    for (Word stamp : {0u, 1u, 170u, 364u, 365u, 65535u, 0xfeed0001u}) {
        for (Word file : {0u, stream}) {
            auto source = input(0x1044e220);
            Cpu(*source).set({{4, stamp}, {5, file}});
            const Reply open = [=](State& s, Word target, unsigned n) -> Word {
                Cpu c(s);
                require(file && n == 1 && target == 0x1044e2d0 && c.r(3) == table && c.r(4) == file, "Constructor load");
                require(!c.u32(table) && !c.u32(table + 4) && !c.u32(table + 8), "Clean target");
                return 0;
            };
            auto result = suite.compare(*source, owner::construct, {.reply = open, .repeat_unobserved = true});
            Cpu c(*result);
            require(c.r(3) == table && c.u16(table + 12) == std::uint16_t(stamp) && c.u16(table + 14) == 0x5a4d,
                    "Constructor retains its object and reset day");
            if (file && stamp == 1) suite.compare(*source, owner::construct, {.reply = open, .stop_at = 1});
        }
        for (Word date : {0u, 1u, 169u, 170u, 171u, 363u, 364u, 365u, 65535u}) {
            auto source = input(0x1044ec10);
            Cpu c(*source);
            c.set(4, day);
            c.put16(day, date);
            c.put16(table + 12, stamp);
            const Reply clear = [=](State& s, Word target, unsigned n) -> Word {
                require(n == 1 && target == 0x1044ec40 && Cpu(s).r(3) == table, "One annual reset");
                Cpu(s).put32(table + 4, 0);
                return 0;
            };
            auto result = suite.compare(*source, owner::advanceDate, {.reply = clear, .repeat_unobserved = true});
            const bool reset = std::int32_t(std::uint16_t(stamp)) == std::int16_t(date);
            require(Cpu(*result).u32(table + 4) == (reset ? 0u : 3u), "Unsigned reset day and signed current day");
            if (reset && stamp == 170) suite.compare(*source, owner::advanceDate, {.reply = clear, .stop_at = 1});
        }
    }
    const Reply release = [](State& s, Word target, unsigned) -> Word {
        Cpu c(s);
        if (target == 0x10775170) require(c.r(3) == rows, "Free annual rows");
        else require(target == 0x107735a0 && c.r(3) == table, "Delete history");
        return 0x12345678;
    };
    for (Word storage : {0u, rows}) {
        auto source = input(0x1044ec40);
        Cpu(*source).put32(table, storage);
        auto cleared = suite.compare(*source, owner::clear, {.reply = release, .repeat_unobserved = true});
        Cpu c(*cleared);
        require(!c.u32(table) && !c.u32(table + 4) && !c.u32(table + 8) && c.u16(table + 12) == 364,
                "Clear keeps the reset day");
        if (storage) suite.compare(*source, owner::clear, {.reply = release, .stop_at = 1});
        for (Word object : {0u, table}) for (Word deletion : {0u, 1u, 0xffffu, 0x10000u, 0xffff0001u}) {
            auto source = input(0x1044e270);
            Cpu c(*source);
            c.set({{3, object}, {4, deletion}});
            c.put32(table, storage);
            auto result = suite.compare(*source, owner::destroy, {.reply = release, .repeat_unobserved = true});
            require(Cpu(*result).r(3) == object, "Destructor returns receiver");
            if (object && storage && deletion == 1)
                for (unsigned stop : {1u, 2u}) suite.compare(*source, owner::destroy, {.reply = release, .stop_at = stop});
        }
    }
}

#include "archive.hpp"
#include "ratings.hpp"
#include "boundaries.hpp"
#include "ranking.hpp"
#include "selection.hpp"

void report() {
    for (auto& [entry, stats] : suite.totals) {
        require(stats.faults && stats.changed && (entry >= 0x1044f2b0 || stats.interrupted), hex_address(entry) + " boundary checks");
        require(stats.result_control && (entry >= 0x1044f2b0 || stats.call_control), hex_address(entry) + " controls");
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    // The second bounds check compares the same registers as the first.
    // The duplicate scan is reached only when 0 <= filled < requested.
    constexpr auto reachableSite = [](Word pc) {
        return pc != 0x1044edd8 && pc != 0x1044eddc && pc != 0x1044f0d4 && pc != 0x1044f0d8;
    };
    constexpr auto taken = [](Word pc) { return pc != 0x1044ee0c && pc != 0x1044f108; };
    const auto observed = check_coverage("YEAR_RATINGS.CPP", suite.totals, year_ratings_shape, reachableSite, taken);
    require(observed == CoverageTotals{16, 1817, 1813, 165, 326, 52}, "Year ratings coverage changed");
}
} // namespace cm::checks::annual

int main() try {
    using namespace cm::checks::annual;
    lifetime();
    archives();
    storage();
    scoring();
    selection();
    invalidInputs();
    liveInputs();
    rowAtZero();
    cardOrder();
    performanceOrder();
    attackOrder();
    rankingEdges();
    selectors();
    countryFilters();
    regionalFilters();
    selectorBoundaries();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
