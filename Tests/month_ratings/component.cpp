#include "compat/month_ratings/archive.hpp"
#include "compat/month_ratings/ratings.hpp"
#include "compat/month_ratings/selection.hpp"
#include "support/isolated_coverage.hpp"
#include <random>

namespace cm::aot {
bool month_ratings_reference(State&, std::uint32_t, bool);
void month_ratings_step(State&, std::uint32_t pc) { cm::checks::isolated::step(pc); }
} // namespace cm::aot
namespace cm::checks::isolated {
Shape month_ratings_shape(Word);
}
namespace cm::checks::monthly {
using namespace cm::checks::isolated;
namespace owner = cm::aot::month_ratings;
using guest::Cpu;
Suite<month_ratings_reference> suite("MONTH_RATINGS.CPP");
constexpr Word table = fixture + 0x100, stream = fixture + 0x900, rows = fixture + 0x1000,
               pool = fixture + 0x500, running = fixture + 0x580, message = fixture + 0x600;
std::mt19937 random(0x10443850);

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
    c.put32(toc - 0x4a30, pool);
    c.put32(toc - 0x7ba8, message);
    c.put32(toc - 0x7bac, running);
    c.put8(running, 1);
    c.put32(table, rows);
    c.put32(table + 4, 3);
    c.put32(table + 8, 400);
    c.put8(table + 12, 6);
    c.put8(table + 13, 0x57);
    c.put16(table + 14, 2001);
    return s;
}

void lifetime() {
    for (bool load : {false, true}) for (bool accepted : {false, true}) {
        auto s = input(0x10443850);
        Cpu(*s).set(4, load ? stream : 0);
        const Reply read = [=](State& state, Word target, unsigned n) -> Word {
            Cpu c(state);
            require(load && n == 1 && target == 0x10443910 && c.r(3) == table && c.r(4) == stream,
                    "Read from constructor");
            require(!c.u32(table) && !c.u32(table + 4) && !c.u32(table + 8) && c.i8(table + 12) == -1 &&
                        !c.u16(table + 14), "New monthly table");
            c.put32(table + 4, 5);
            return accepted;
        };
        auto after = suite.compare(*s, owner::construct, {.reply = read, .repeat_unobserved = true});
        Cpu live(*after);
        require(live.r(3) == table && live.u8(table + 13) == 0x57 && live.u32(table + 4) == (load ? 5u : 0u),
                "Preserve padding and partial load");
        if (load && !accepted) suite.compare(*s, owner::construct, {.reply = read, .stop_at = 1});
    }
    const Reply release = [](State& state, Word target, unsigned) -> Word {
        Cpu c(state);
        if (target == 0x10775170) require(c.r(3) == rows, "Monthly buffer");
        else require(target == 0x107735a0 && c.r(3) == table, "Monthly history");
        return 0x145acd36;
    };
    for (Word address : {0u, rows}) {
        for (Word object : {0u, table}) for (Word deletion : {0u, 1u, 0xffffu, 0x10000u, 0xffff0001u}) {
            auto s = input(0x104438b0);
            Cpu c(*s);
            c.set({{3, object}, {4, deletion}});
            c.put32(table, address);
            auto after = suite.compare(*s, owner::destroy, {.reply = release, .repeat_unobserved = true});
            require(Cpu(*after).r(3) == object, "Destructor receiver");
            if (object && address && deletion == 1)
                for (unsigned stop : {1u, 2u}) suite.compare(*s, owner::destroy, {.reply = release, .stop_at = stop});
        }
        for (Word month : {0u, 1u, 6u, 11u, 12u, 0xffffffffu}) for (Word year : {0u, 2001u, 0xfeed07d2u}) {
            auto s = input(0x10443f00);
            Cpu c(*s);
            c.set({{4, month}, {5, year}});
            c.put32(table, address);
            auto after = suite.compare(*s, owner::startMonth, {.reply = release, .repeat_unobserved = true});
            Cpu live(*after);
            require(!live.u32(table) && !live.u32(table + 4) && !live.u32(table + 8) &&
                        live.u8(table + 12) == std::uint8_t(month) && live.u16(table + 14) == std::uint16_t(year) &&
                        live.u8(table + 13) == 0x57, "Start month");
            if (address && month == 1 && year == 2001)
                suite.compare(*s, owner::startMonth, {.reply = release, .stop_at = 1});
        }
    }
}
#include "selection.hpp"
#include "archive.hpp"
#include "ratings.hpp"
#include "boundaries.hpp"
void report() {
    for (auto& [entry, stats] : suite.totals) {
        const bool leaf = entry == 0x104442b0;
        require(stats.faults && stats.changed && (leaf || stats.interrupted), hex_address(entry) + " boundary checks");
        require(stats.result_control && (leaf || stats.call_control), hex_address(entry) + " controls");
        std::cout << hex_address(entry) << " returned " << stats.returned << " sites " << stats.sites.size()
                  << " calls " << stats.continuations.size() << " stops " << stats.interrupted << " faults " << stats.faults
                  << " live " << stats.changed << '\n';
    }
    const auto observed = check_coverage("MONTH_RATINGS.CPP", suite.totals, month_ratings_shape);
    require(observed == CoverageTotals{9, 708, 708, 47, 94, 67}, "Month ratings coverage changed");
}
} // namespace cm::checks::monthly

int main() try {
    using namespace cm::checks::monthly;
    lifetime();
    archives();
    credit();
    matches();
    order();
    selection();
    boundaries();
    report();
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
