#include "world.hpp"
#include "match_replay.hpp"

namespace cm::checks::edit::world {
namespace {
enum class Action { unchanged, commit, cancel };

void exercise(WorldRun& run, const World& game, Action action, bool monitored) {
    auto& s = *run.state;
    guest::Cpu c(s);
    const auto call = [&](Word entry, Word arg, Word option = 0) { return invoke(run, entry, arg, option, monitored); };
    const auto first = game.manager + 7 * 152;
    const auto saved = s.memory.copy_out(first, 10 * 152);
    const auto original_grid = s.memory.copy_out(game.record, 72);
    require(call(create, game.employer) == session && run.count(constructor) == 11 && run.count(manager_plan) == 10 &&
                run.count(0x103d3ce0) == 1 && run.count(0x103d3eb0) == 1 && run.count(0x10771110) == 30 &&
                s.memory.copy_out(session + 0x818, 72) == original_grid && !c.u8(session + 0x86b),
            "opening the captured club");
    Word person = 0, assigned = 0, occupied = 0;
    for (unsigned i = 0; i < 50; ++i) {
        const auto row = session + i * 8;
        if (!c.u32(row)) continue;
        ++occupied;
        if (!person) {
            person = c.u32(row);
            assigned = c.u8(row + 4);
        }
    }
    require(person && occupied < 50, "expected both players and open places");
    const auto profile = c.u32(person + 0x14);
    const auto assignment = c.u32(game.manager + 0x6328) + 8 * c.u32(profile);
    require(c.u8(assignment) == assigned, "club row not loaded");
    const Word choice = assigned == 1 ? 2 : 1;
    const auto plan = session + 0x190 + 152 * choice;
    const auto managed = first + 152 * choice;
    const auto intensity = c.u8(plan + 4) == 25 ? 50 : 25;
    // A coach row starts with its four-byte staff id, followed by the
    // enabled areas. Disable only an occupied, currently assigned area.
    Word area = 0;
    for (Word row = 0; row < 72 && !area; row += 12) {
        if (c.u32(game.record + row) == 0xffffffff) continue;
        for (Word i = 4; i < 9 && !area; ++i)
            if (original_grid[row + i]) area = row + i;
    }
    require(area, "expected an active coach");
    if (action != Action::unchanged) {
        require(call(select_plan, choice) == 1 && !c.u8(session + 0x86b), "selection marked unsaved changes");
        s.memory.copy_in(replacement, s.memory.copy_out(plan, 152));
        c.put8(replacement + 4, intensity);
        call(replace, replacement);
        require(c.u8(session + 0x861 + choice) == 1 && c.u8(plan + 4) == intensity, "replacement did not stick");
        call(assign, person, choice);
        const auto size = call(count, 0xff);
        require(size && size == call(count, choice) && size == call(roster, 0) &&
                    size == call(roster, output, c.toc(-0x4c88)) && c.u32(output) == session + 0x870 &&
                    c.u16(session + 0x870) == size && c.u8(session + 0x880) == size && run.count(0x103d6200) == 4,
                "sorted list and counts");
        s.memory.copy_in(changed_grid, original_grid);
        c.put8(changed_grid + area, 0);
        call(coaches, changed_grid);
        require(c.u8(session + 0x86b) == 1 && s.memory.copy_out(first, 10 * 152) == saved &&
                    s.memory.copy_out(game.record, 72) == original_grid && c.u8(assignment) == assigned,
                "draft leaked into manager");
    }
    if (action != Action::cancel) {
        require(call(apply, 0) == 1 && run.count(manager_plan) >= 20 && run.count(0x103d2690) == occupied &&
                    run.count(0x103d27a0) == 1 && run.count(0x103d2b30) == 1,
                "incomplete application");
        if (action == Action::commit)
            require(c.u8(assignment) == choice && c.u8(managed + 4) == intensity && !c.u8(game.record + area) &&
                        run.count(0x103d0990),
                    "missing club updates");
    }
    // Call through the cleanup record, including its TOC, then require all
    // eleven element calls through the separate destructor descriptor.
    const auto descriptor = c.u32(0x108c12ac);
    c.set(2, c.u32(descriptor + 4));
    require(c.u32(descriptor) == discard && c.r(2) == toc && call(c.u32(descriptor), 0) == session &&
                run.count(element) == 11,
            "draft destruction");
    const auto copies = action == Action::cancel ? 33u : action == Action::unchanged ? 60u : 63u;
    require(run.count(0x10771110) == copies, "Expected three byte ranges per copied schedule");
    if (action == Action::cancel)
        require(!run.count(apply) && s.memory.copy_out(first, 10 * 152) == saved &&
                    s.memory.copy_out(game.record, 72) == original_grid && c.u8(assignment) == assigned,
                "discard applied pending changes");
}

void cycle(const State& input, const World& game, Action action) {
    const auto label = std::string("Training session ") + (action == Action::commit      ? "commit"
                                                           : action == Action::unchanged ? "unchanged"
                                                                                         : "cancel");
    WorldRun reference(input, true);
    exercise(reference, game, action, true);
    {
        WorldRun active(input, false);
        exercise(active, game, action, true);
        reference.compare(active, label);
    }
    if (!match_pc_profile_enabled()) {
        WorldRun plain(input, false);
        exercise(plain, game, action, false);
        reference.compare(plain, label + " direct", false);
    }
    std::cout << label << " calls=" << reference.trace.events.size() / 2 << std::endl;
}
} // namespace
} // namespace cm::checks::edit::world

int main(int argc, char** argv) try {
    using namespace cm::checks::edit;
    require(argc == 2, "Expected a saved world");
    auto input_state = std::make_unique<State>();
    load_match_snapshot(*input_state, argv[1]);
    const world::World game(*input_state);
    cm::checks::map_world_scratch(*input_state, world::space, 0x3000);
    for (auto action : {world::Action::cancel, world::Action::unchanged, world::Action::commit})
        world::cycle(*input_state, game, action);
    world::check_files(*input_state, game);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
