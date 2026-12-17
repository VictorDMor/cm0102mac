#include "fixtures.hpp"
#include "career_rules.hpp"
#include "database_seasons.hpp"
#include "game_unit_adapter.hpp"
#include "inter_amer_cup_retirement.hpp"
#include "key_nation_adapter.hpp"
#include "match_replay.hpp"
#include "platform.hpp"
#include "semantic_io_checks.hpp"
#include <fstream>

namespace cm::aot::inter_amer_cup::checks {
using cm::semantic_io_checks::require;
namespace {
// The Mac calendar draws the two-legged tie in October and writes both
// matches into the following year's real fixture manager.
void draw(Cpu& c, std::uint32_t cup, unsigned start, bool active) {
    const auto schedule = c.u32(cup + 0xa0);
    require(schedule && c.u16(cup + 0x40) == start, "Inter-American Cup calendar start");
    const auto today = c.toc(-0x7b80);
    call(c, 0x107156b0, {today, c.u16(schedule), start});
    c.put8(c.toc(-0x79ec), 1);
    const auto manager = new_manager(c, start);
    c.put32(c.toc(-0x7a60), manager);
    const auto before = match_snapshot_memory_hash(c.s);
    for (unsigned phase : {0u, 1u}) call(c, 0x10482ca0, {cup, today, phase});
    require(c.u8(c.toc(-0x7bac)) == 1, "Draw raised a shared assertion");
    if (!active) require(match_snapshot_memory_hash(c.s) == before, "Retired draw changed memory or RNG");
    require(rows(c, manager).empty(), "Draw put fixtures in the wrong year");
    const auto next = c.u32(manager + 0x112c);
    const auto games = next ? rows(c, next) : Rows{};
    require(games.size() == (active ? 2u : 0u), "Wrong number of Inter-American Cup fixtures");
    for (const auto& game : games)
        require(word(game, 0, 4) == c.u32(c.toc(-0x6af8)) && game.at(0x43) == 255 && word(game, 0x28, 2) == start + 1 &&
                    word(game, 0x28, 2) <= 1998,
                "Wrong cup, score or match year in the draw");
    if (active) {
        const auto first = word(games[0], 0x2a, 2), second = word(games[1], 0x2a, 2);
        require(std::max(first, second) - std::min(first, second) == 7, "The two legs are one week apart");
    }
}

void change_season(Cpu& c, std::uint32_t cup, unsigned start, bool generated) {
    // Only this calendar is due. Mark its empty stages complete to
    // exercise GAME's annual loop without simulating an entire season.
    const auto bodies = c.toc(-0x7b44), body = bodies + 2 * 0x4c, today = c.toc(-0x7b80);
    for (unsigned i = 0; i < 34; ++i)
        if (i != 2) c.put16(bodies + i * 0x4c + 0x16, 0x7ff0);
    c.put32(body + 0xc, 1);
    c.put32(body + 0x10, c.u32(body + 0x10) + 8);
    c.put8(cup + 0xb0, 1);
    const auto due = c.u16(body + 0x16);
    require(inter_amer_cup_skip_rollover(c.s, cup) == (start == 1997),
            "The last playable season must not prepare another draw");
    call(c, 0x107156b0, {today, unsigned(due - 1), start + 1});
    require(!inter_amer_cup_retired_object(c.s, cup), "Historical edition retired before the season boundary");
    call(c, 0x107156b0, {today, due, start + 1});
    const auto saved = c.s.memory.copy_out(cup, 0xb4);
    if (generated) {
        c.set_lr(sentinel);
        game_unit_run_original(c.s, 0x10131070);
    } else
        call(c, 0x10131070, {});
    require(c.s.pc == sentinel && c.u8(c.toc(-0x7bac)) == 1, "Annual calendar processing failed");
    if (start == 1996) {
        require(c.u16(cup + 0x40) == 1997 && !inter_amer_cup_retired_object(c.s, cup),
                "Annual processing did not open the 1997/98 season");
        draw(c, cup, 1997, true);
    } else {
        require(c.s.memory.copy_out(cup, 0xb4) == saved && inter_amer_cup_retired_object(c.s, cup),
                "Annual processing reset the last edition for 1998/99");
        const auto memory = match_snapshot_memory_hash(c.s);
        call(c, 0x10482ca0, {cup, today, 0});
        require(c.r(3) == 0 && match_snapshot_memory_hash(c.s) == memory, "Finished cup was reactivated");
    }
}

} // namespace

void historical_seasons(const char* snapshot, const char* game, const std::filesystem::path& root) {
    enum class Path { draw, native, generated, load };
    unsigned cases = 0;
    const auto check = [&](unsigned start, Path path, bool realistic, bool generated_factory) {
        const auto sandbox = root / ("season-" + std::to_string(++cases));
        if (path != Path::load) {
            // Enable the real new-game selector. The tables are already in
            // the snapshot. No database pack or invented historical data is loaded.
            const auto catalog = sandbox / "Files/Databases";
            std::filesystem::create_directories(catalog);
            std::ofstream out(catalog / "catalog.txt");
            out << "CM_DATABASE_SEASONS 1\n2000 2000/2001 earlier\n2001 2001/2002 default\n";
            out.close();
            require(bool(out), "Cannot create the season selector catalog");
        }
        auto state = world(snapshot, game, sandbox);
        Cpu c(*state);
        auto& rules = state->platform->career_rules();
        if (path == Path::load) {
            rules.set_historical_rules(realistic);
        } else {
            auto& seasons = state->platform->database_seasons();
            seasons.begin();
            require(seasons.active(), "Season selector did not open");
            seasons.historical_rules = realistic;
            // The initializer must replace the previous career's setting.
            rules.set_historical_rules(!realistic);
        }
        isolate_factory(c);
        call(c, 0x107156b0, {c.toc(-0x7b80), 150, start});
        const auto body = c.toc(-0x7b44) + 2 * 0x4c;
        const auto id = cup_id(c);
        const bool present = start < 1998 || path == Path::load;
        constexpr auto factory = key_nation::Index::find(0x10191cd0);
        auto& routes = key_nation_diagnostics(*state);
        routes.entry_original[factory] = generated_factory;
        initialize_at(*state, path == Path::load ? 0x1034a8e4 : 0x10345bb0);
        require(routes.original_calls[factory] == generated_factory &&
                    routes.returns[factory] + routes.profile_original_calls[factory] == !generated_factory,
                "Expected one ruling-body initializer on the selected route");
        require(rules.historical_rules() == realistic, "Season initializer lost the career rule setting");
        require(c.r(3) == 1 && c.u8(c.toc(-0x7bac)) && c.u32(body + 0xc) == (present ? 3u : 2u),
                "Wrong competition count for start " + std::to_string(start));
        const auto list = c.u32(body + 0x10);
        for (unsigned i = 0; i < 2; ++i) {
            const auto other = c.u32(list + i * 4);
            require(other && c.u32(c.u32(other + 4)) == c.u32(c.toc(i == 0 ? -0x6960 : -0x68bc)),
                    "Historical rule changed another competition");
        }
        call(c, 0x10354cb0, {});
        const auto cup = c.u32(c.u32(c.toc(-0x7b5c)) + id * 4);
        require(c.r(3) == 1 && c.u32(c.toc(-0x6af8)) == id && (present ? cup && cup == c.u32(list + 8) : !cup),
                "Registry does not match the factory");
        if (!present) return;
        require(c.u32(c.u32(cup + 4)) == id && c.u16(cup + 0x40) == start, "Factory built a different edition");
        if (path == Path::draw || path == Path::load)
            draw(c, cup, start, start < 1998);
        else
            change_season(c, cup, start, path == Path::generated);
    };
    for (bool generated : {false, true})
        for (bool realistic : {false, true}) {
            for (unsigned start : {1996u, 1997u, 1998u, 1999u, 2000u, 2001u, 2002u})
                check(start, Path::draw, realistic, generated);
            for (unsigned start : {1996u, 1997u}) {
                check(start, Path::native, realistic, generated);
                check(start, Path::generated, realistic, generated);
            }
            for (unsigned start : {1997u, 1998u}) check(start, Path::load, realistic, generated);
        }
    std::cout << "ok " << cases << " seasonal cases, both factories, rollover routes, draws and rule settings\n";
}
} // namespace cm::aot::inter_amer_cup::checks
