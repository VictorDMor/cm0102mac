#include "inter_amer_cup_retirement.hpp"
#include "inter_amer_cup/fixtures.hpp"
#include "match_replay.hpp"
#include "platform.hpp"
#include "routine_check.hpp"
#include "semantic_io_checks.hpp"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <vector>

namespace cm::aot {
bool retirement_host_reference(State&);
}

using namespace cm::aot;
using namespace cm::aot::inter_amer_cup::checks;
using cm::semantic_io_checks::require;
namespace {
Row file_bytes(const std::filesystem::path& root, unsigned year) {
    const auto name = "fixtures_" + std::to_string(year) + ".tmp";
    for (const auto& entry : std::filesystem::recursive_directory_iterator(root))
        if (entry.is_regular_file() && entry.path().filename() == name) {
            std::ifstream input(entry.path(), std::ios::binary);
            return {std::istreambuf_iterator<char>(input), {}};
        }
    throw std::runtime_error("Real fixture writer did not create " + name);
}
void write(Cpu& c, std::uint32_t manager, const std::filesystem::path& root, unsigned count) {
    call(c, 0x1048a580, {manager, 0});
    require(c.r(3) == 1 && c.u8(c.toc(-0x7bac)), "Real fixture writer failed");
    const auto bytes = file_bytes(root, c.u16(manager + 0x1130));
    require(bytes.size() == 4 + count * 0x50 && word(bytes, 0, 4) == count,
            "Fixture binary count or record width changed");
}
void persistence(Cpu& c, const std::filesystem::path& root) {
    const auto cup = cup_id(c);
    const auto pending_retired = [cup](const Row& row) {
        return word(row, 0, 4) == cup && word(row, 0x28, 2) > 1998 && row.at(0x43) == 255;
    };
    const auto live = c.u32(c.toc(-0x7a60));
    const auto sample = rows(c, live);
    require(!sample.empty(), "Real career has no fixture template");
    const auto other_id = word(sample.front(), 0, 4);
    require(other_id != cup && other_id != 0xffffffffu, "Other competition fixture template invalid");
    call(c, 0x10773520, {0x50}); const auto fixture = c.r(3);
    const auto definitions = c.u32(c.toc(-0x7bbc));
    const auto insert = [&](std::uint32_t manager, unsigned id, unsigned year, unsigned day, bool played) {
        c.s.memory.copy_in(fixture, sample.front());
        c.put32(fixture, id); c.put32(fixture + 0x14, definitions + id * 0x6c);
        c.put16(fixture + 0x28, year); c.put16(fixture + 0x2a, day);
        c.put8(fixture + 0x3f, 0); c.put8(fixture + 0x43, played ? 2 : 255);
        c.put8(fixture + 0x44, played ? 1 : 255);
        call(c, 0x10489600, {manager, fixture});
        require(c.u8(c.toc(-0x7bac)), "Original fixture insertion failed");
    };
    const auto source = new_manager(c, 2001);
    require(rows(c, source).empty(), "Persistence backing was not initially empty");
    insert(source, cup, 2001, 100, false);
    insert(source, cup, 2001, 101, true);
    insert(source, other_id, 2001, 102, false);
    write(c, source, root, 3);
    const auto original = new_manager(c, 2001, true);
    auto expected = rows(c, original);
    require(expected.size() == 3, "Original reader did not retain all fixture rows");
    require(std::erase_if(expected, pending_retired) == 1, "Fixture negative/positive controls missing");
    const auto filtered = new_manager(c, 2001);
    require(rows(c, filtered) == expected, "Load changed played results or another competition");
    write(c, filtered, root, 2);
    const auto saved = file_bytes(root, 2001);
    const auto reloaded = new_manager(c, 2001);
    require(rows(c, reloaded) == expected, "Save/reload changed retained fixture payloads");
    write(c, reloaded, root, 2);
    require(file_bytes(root, 2001) == saved, "Second save/reload was not byte-identical");

    for (unsigned year : {1997u, 1998u, 1999u}) {
        const auto manager = new_manager(c, year);
        insert(manager, cup, year, 103, false);
        insert(manager, cup, year, 104, true);
        insert(manager, other_id, year, 105, false);
        write(c, manager, root, 3);
        auto retained = rows(c, new_manager(c, year, true));
        require(retained.size() == 3 && std::erase_if(retained, pending_retired) == (year == 1999),
                "Original reader lacks the boundary controls");
        require(rows(c, new_manager(c, year)) == retained,
                "Historical fixture or first inactive season filtered incorrectly");
    }
    const auto future = new_manager(c, 2002);
    insert(future, cup, 2002, 104, false); insert(future, cup, 2002, 105, true);
    write(c, future, root, 2);
    auto future_expected = rows(c, new_manager(c, 2002, true));
    require(std::erase_if(future_expected, pending_retired) == 1, "Future fixture controls missing");
    call(c, 0x10451800, {definitions + cup * 0x6c, 0});
    const auto body_index = c.r(3) & 255;
    call(c, 0x1048a430, {filtered, 2002, 105, 0, body_index});
    const auto lazy_rows = rows(c, c.u32(filtered + 0x112c));
    require(c.r(3) && c.u16(c.r(3)) == 1 && lazy_rows == future_expected,
            "Lazy-loaded year restored retired pending fixtures or changed results");
    std::cout << "ok real fixture writer/original reader, selective cancellation, historical edition, "
                 "lazy year and byte-identical save/reload\n";
}
void host_announcements(Cpu& c) {
    const auto cup = cup_id(c);
    require(cup != 92, "Other host-news control is the same cup");
    const auto definitions = c.u32(c.toc(-0x7bbc));
    const auto queue = c.u32(c.toc(-0x7bf0));
    const auto cup_region = c.u32(definitions + cup * 0x6c + 4);
    const auto other_region = c.u32(definitions + 92 * 0x6c + 4);
    // A pre-manager capture has no subscriber. Activate one existing,
    // initialized inbox for the duration of the publication checks.
    const auto end = c.u32(c.toc(-0x7be4));
    require(end >= 16, "Missing manager slots for host announcements");
    const auto first = c.u32(c.toc(-0x7be0)) + (end - 16) * 0x70;
    bool subscriber = false;
    for (unsigned i = 0; i < 16; ++i) subscriber |= c.u8(first + i * 0x70 + 0x6b) == 1;
    const auto initial = c.u8(first + 0x6b);
    if (!subscriber) {
        require(c.u32(first) == end - 16 && c.u32(queue + 8), "Missing recipient for host announcements");
        c.put8(first + 0x6b, 1);
    }
    // Broadcast to all active managers regardless of club continent.
    c.put32(definitions + cup * 0x6c + 4, 0);
    c.put32(definitions + 92 * 0x6c + 4, 0);
    call(c, 0x10773520, {0x10}); const auto list = c.r(3);
    call(c, 0x10738c00, {list});
    call(c, 0x10775200, {0x28, 1}); const auto row = c.r(3);
    c.put32(row, cup); c.put16(row + 4, 2006); c.put32(row + 8, 196);
    c.put32(row + 12, 196); c.put8(row + 0x20, 253); // Original fixed-host status -3.
    call(c, 0x10773520, {4}); const auto storage = c.r(3);
    c.put32(storage, row); call(c, 0x10738d10, {list, storage, 4});
    const auto run_news = [&](bool original) {
        require(!dispatch_probe, "Unexpected host-news dispatch probe");
        if (original) dispatch_probe = [](State& s) {
            return s.pc >= 0x1049df70 && s.pc < 0x1049e1f0 && retirement_host_reference(s);
        };
        try { call(c, 0x1049df70, {0, list}); }
        catch (...) { dispatch_probe = nullptr; throw; }
        dispatch_probe = nullptr;
        require(c.u8(c.toc(-0x7bac)), "Native host announcement failed");
    };
    const auto published = [&](unsigned competition, unsigned year, unsigned before) {
        const auto id = c.u32(queue + 16);
        require(id == before + 1, "Expected one host announcement");
        for (unsigned i = 0; i < c.u32(queue + 4); ++i) {
            const auto item = c.u32(queue) + i * 0xe4;
            if (c.u32(item + 0xdc) == id)
                return c.u32(item) == 5 && c.u32(item + 8) == competition && c.u32(item + 12) == year;
        }
        return false;
    };
    const auto before_original = c.u32(queue + 16);
    run_news(true);
    require(published(cup, 2006, before_original), "Original host-news positive control did not publish");
    for (unsigned year : {1997u, 1998u, 1999u}) {
        c.put16(row + 4, year);
        const auto before = c.u32(queue + 16);
        run_news(false);
        require(year == 1999 ? c.u32(queue + 16) == before : published(cup, year, before),
                "Wrong host-news year boundary");
    }
    c.put16(row + 4, 2006);
    const auto seed = c.u32(c.r(2) - 0x34c4), cursor = c.u32(c.toc(-0x7b84));
    const auto pooled_seed = c.u32(c.toc(-0x7b90));
    const auto pool = c.s.memory.copy_out(c.toc(-0x7b8c), 51000 * 2);
    const auto retained_row = c.s.memory.copy_out(row, 0x28);
    const auto before_retired = c.u32(queue + 16);
    run_news(false);
    require(c.u32(queue + 16) == before_retired && c.s.memory.copy_out(row, 0x28) == retained_row &&
            c.u32(c.r(2) - 0x34c4) == seed && c.u32(c.toc(-0x7b84)) == cursor &&
            c.u32(c.toc(-0x7b90)) == pooled_seed &&
            c.s.memory.copy_out(c.toc(-0x7b8c), 51000 * 2) == pool,
            "Retired host announcement changed news, schedule history or RNG");
    call(c, 0x10773520, {0x28}); const auto other = c.r(3);
    c.s.memory.copy_in(other, retained_row); c.put32(other, 92);
    c.put32(storage, other); call(c, 0x10738d10, {list, storage, 4});
    run_news(false);
    require(published(92, 2006, before_retired), "Mixed announcement list published the wrong competition");
    if (!subscriber) c.put8(first + 0x6b, initial);
    c.put32(definitions + cup * 0x6c + 4, cup_region);
    c.put32(definitions + 92 * 0x6c + 4, other_region);
    std::cout << "ok original host-news positive control, retired suppression and mixed-list publication\n";
}

}
int inter_amer_cup_retirement_checks(const char* snapshot, const char* game, const char* backing,
                                     bool without_archive) {
    try {
        const auto root = std::filesystem::absolute(backing) /
            ("retirement-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (!without_archive) historical_seasons(snapshot, game, root);
        auto state = world(snapshot, game, root); Cpu c(*state);
        const auto year_address = c.toc(-0x7b80) + 2;
        const auto original_year = c.u16(year_address);
        const auto id_address = c.toc(-0x6af8), id = cup_id(c);
        std::cout << "Cup registry ID " << id << '\n';
        for (const unsigned year : {1997, 1998, 1999, 2001, 2002, 2026}) {
            c.put16(year_address, year);
            const auto before = match_snapshot_memory_hash(*state);
            require(inter_amer_cup_creation_id(*state, id) == id,
                    "Loading must preserve historical competition identity");
            require(inter_amer_cup_creation_id(*state, 0xffffffffu) == 0xffffffffu,
                    "Already absent competition must remain absent");
            require(match_snapshot_memory_hash(*state) == before && c.u32(id_address) == id,
                    "Retirement query changed guest memory or RNG");
        }
        c.put16(year_address, original_year);
        const auto group = c.toc(-0x7b44) + 2 * 0x4c;
        const auto saved_body = state->memory.copy_out(group, 0x4c);
        const auto definitions = c.u32(c.toc(-0x7bbc));
        const auto definition_bytes = state->memory.copy_out(definitions + id * 0x6c, 0x6c);
        const auto registry_slot = c.toc(-0x7b5c);
        const auto registry = c.u32(registry_slot), saved_cup = c.u32(registry + id * 4);
        require(bool(saved_cup) != without_archive, "Unexpected cup archive in captured career");
        const auto cup_bytes = saved_cup ? state->memory.copy_out(saved_cup, 0xb4) : Row{};
        const auto records = saved_cup ? c.u32(saved_cup + 8) : 0;
        require(!saved_cup || records, "Legacy cup has no record store");
        const auto record_bytes = saved_cup ? state->memory.copy_out(records, 0x634) : Row{};
        call(c, 0x10773520, {0x4c});
        const auto body = c.r(3); require(body != 0, "Cannot allocate test ruling body");
        state->memory.copy_in(body, saved_body);
        isolate_factory(c);
        initialize_at(*state, 0x1034a8e4);
        require(c.r(3) == 1 && c.u8(c.toc(-0x7bac)) == 1, "Save-load initializer failed");
        require(c.u32(group + 0xc) == 3, "Save loader skipped the legacy cup object");
        const auto loaded_cup = c.u32(c.u32(group + 0x10) + 8);
        require(loaded_cup && c.u32(c.u32(loaded_cup + 4)) == id, "Save loader constructed a different cup");
        call(c, 0x10354cb0, {});
        require(c.r(3) == 1 && c.u32(c.u32(registry_slot) + id * 4) == loaded_cup,
                "Save loader could not register the historical competition");
        c.put32(registry_slot, registry);

        initialize_at(*state, 0x10345bb0);
        require(c.r(3) == 1 && c.u8(c.toc(-0x7bac)) == 1, "New-career initializer failed");
        require(c.u32(group + 0xc) == 2, "Retired cup still counted in a new career");
        const auto objects = c.u32(group + 0x10);
        for (unsigned i = 0; i < 2; ++i) {
            const auto object = c.u32(objects + i * 4);
            const auto expected_id = c.u32(c.toc(i == 0 ? -0x6960 : -0x68bc));
            require(object && c.u32(c.u32(object + 4)) == expected_id,
                    "New career changed another competition in the same group");
        }
        require(c.u32(id_address) == id &&
                state->memory.copy_out(definitions + id * 0x6c, 0x6c) == definition_bytes &&
                (!saved_cup || (state->memory.copy_out(saved_cup, 0xb4) == cup_bytes &&
                                state->memory.copy_out(records, 0x634) == record_bytes)) &&
                c.u32(registry + id * 4) == saved_cup,
                "Factory changed historical definition, registration or records");
        call(c, 0x10354cb0, {});
        require(c.r(3) == 1 && c.u32(c.u32(registry_slot) + id * 4) == 0,
                "New career registered the retired competition");
        c.put32(registry_slot, registry);
        require(inter_amer_cup_creation_id(*state, id) == id, "New-career scope leaked into loading");
        // Loading a career with no archive can also construct a dormant
        // object. In that case test the real object just made by the loader.
        const auto dormant = saved_cup ? saved_cup : loaded_cup;
        const auto memory = match_snapshot_memory_hash(*state);
        const auto stack = c.sp();
        call(c, 0x10482ca0, {dormant, 0, 0});
        require(c.r(3) == 0 && c.sp() == stack && match_snapshot_memory_hash(*state) == memory,
                "Retired daily update changed memory, records or RNG");
        require(inter_amer_cup_retired_object(*state, dormant) &&
                !inter_amer_cup_retired_object(*state, c.u32(objects)) &&
                !inter_amer_cup_retired_object(*state, 0), "Annual retirement scope");
        // Execute the generated annual gate, stopping by instruction budget at
        // its original skip continuation before any unrelated body processing.
        const auto registers = state->registers;
        const auto unique = state->unique;
        const auto budget = state->budget;
        c.put32(body + 0xc, 1);
        c.set({{16, dormant}, {17, 0}, {21, body}});
        const auto before_annual = match_snapshot_memory_hash(*state);
        state->pc = 0x101312b8; state->budget = state->executed + 1;
        bool annual_stopped = false;
        try { run_until(*state, sentinel); }
        catch (const std::runtime_error& error) {
            require(std::string_view(error.what()) == "Native instruction budget exhausted",
                    "Annual gate stopped for an unrelated error");
            annual_stopped = state->pc == 0x101313a4;
        }
        require(annual_stopped && match_snapshot_memory_hash(*state) == before_annual,
                "Generated annual gate ran competition processing or changed records/RNG");
        state->budget = budget; state->registers = registers; state->unique = unique;
        state->pc = sentinel;
        std::cout << "ok retirement boundary, native new/load factories, history and daily/RNG guard\n";
        persistence(c, root);
        host_announcements(c);
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 2; }
}

int inter_amer_cup_sidebar_checks(const char* snapshot, bool without_archive) {
    try {
        constexpr std::uint32_t competition_action = 2000;
        const auto build_sidebar = [&](unsigned season, unsigned calendar_year, bool changed) {
            auto state = std::make_unique<State>();
            load_match_snapshot(*state, snapshot);
            Cpu c(*state);
            // The capture is paused in the event import. Recover the caller's
            // TOC and select the main screen frame for the menu builder.
            if (!c.r(2)) c.set(2, c.u32(c.sp() + 0x14));
            require(c.r(2) == 0x108bba90, "Sidebar capture has no game TOC");
            const auto screens = c.toc(-0x7bb0);
            const auto screen = c.u32(screens + 0x24);
            c.put16(screens + 0x2c58, 0);
            const auto year = c.toc(-0x7b80) + 2;
            require(c.i16(year) > 1998, "Sidebar capture predates retirement");

            const auto id = cup_id(c);
            const auto registered = c.u32(c.toc(-0x7b5c)) + id * 4;
            const auto cup = c.u32(registered);
            require(cup ? c.u32(cup) == c.toc(-0x5cc0) : !season, "Invalid competition in sidebar capture");
            require(bool(cup) != without_archive, "Unexpected cup archive in sidebar capture");
            if (season) {
                const auto due = c.u16(c.toc(-0x7b44) + 2 * 0x4c + 0x16);
                c.put16(year - 2, changed ? due : due - 1);
                c.put16(year, calendar_year);
                c.put16(cup + 0x40, season);
            }
            const auto definition = c.u32(c.toc(-0x7bbc)) + id * 0x6c;
            require(!cup || c.u32(cup + 4) == definition, "Different competition definition in sidebar");
            const auto records = cup ? c.u32(cup + 8) : 0;
            const auto cup_bytes = cup ? state->memory.copy_out(cup, 0xb4) : Row{};
            const auto definition_bytes = state->memory.copy_out(definition, 0x6c);
            const auto record_bytes = cup ? state->memory.copy_out(records, 0x634) : Row{};
            const auto rng = state->memory.copy_out(c.toc(-0x7b90), 0x10);

            const auto before = c.u16(screen + 0x129da6);
            state->budget = state->executed + 3000000;
            call(c, 0x102a97b0, {4, competition_action});
            const auto after = c.u16(screen + 0x129da6);
            require(before < after && after <= 1200, "Sidebar did not add menu controls");
            require(c.u32(registered) == cup && state->memory.copy_out(definition, 0x6c) == definition_bytes &&
                    (!cup || (state->memory.copy_out(cup, 0xb4) == cup_bytes &&
                              state->memory.copy_out(records, 0x634) == record_bytes)),
                    "Building the sidebar changed the registered cup or its history");
            require(state->memory.copy_out(c.toc(-0x7b90), 0x10) == rng,
                    "Building the sidebar changed RNG state");

            std::vector<std::uint32_t> competitions;
            for (unsigned i = before; i < after; ++i) {
                const auto control = screen + 0xba864 + i * 0x17c;
                if (c.u32(control + 8) == competition_action)
                    competitions.push_back(c.u32(c.u32(control + 0x48)));
            }
            return std::pair{id, competitions};
        };
        if (without_archive) {
            const auto [id, items] = build_sidebar(0, 0, false);
            require(!items.empty() && std::ranges::find(items, id) == items.end(), "Dormant cup visible in sidebar");
            std::cout << "ok current sidebar without a cup archive\n";
            return 0;
        }
        auto expected = build_sidebar(1997, 1998, false);
        require(build_sidebar(1996, 1997, false) == expected && build_sidebar(1997, 1997, true) == expected,
                "Historical sidebar lost an edition");
        require(std::erase(expected.second, expected.first) == 1 && !expected.second.empty(),
                "The 1998 sidebar must include the cup and other competitions");
        require(build_sidebar(1997, 1998, true) == expected && build_sidebar(1998, 1998, false) == expected &&
                build_sidebar(1997, 1999, false) == expected && build_sidebar(0, 0, false) == expected,
                "Retired sidebar changed more than the cup item");
        std::cout << "ok Competitions sidebar, 1998 boundary, other menu items and historical records\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 2;
    }
}
