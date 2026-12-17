#include "fixture.hpp"
#include "match_replay.hpp"
#include "support/family_trace.hpp"
#include "support/world_scratch.hpp"
#include "zipdir_adapter.hpp"
#include "record_list_adapter.hpp"
#include "rng_core_adapter.hpp"
#include "import_descriptor_adapter.hpp"
namespace cm::checks::rulebooks {
namespace {
constexpr Word base = world_scratch, source = base, restored = base + 0x80, incident = base + 0x180,
               hearing = base + 0x260;
constexpr Word match_info = base + 0x400, text_buffer = base + 0x600, file = base + 0x800, terminator = file + 4,
               handle = base + 0x1000;
struct Run {
    std::unique_ptr<State> state;
    FamilyTrace trace;
    bool observed;
    Run(const State& s, bool original, bool watched)
        : state(clone(s)), trace(original || match_pc_profile_enabled()), observed(watched) {
        auto& d = ruling_body_diagnostics(*state);
        d.original = original;
        if (watched) d.observer = &trace;
        zipdir_diagnostics(*state).original = original;
        record_list_diagnostics(*state).original = original;
        state->rng_original = original;
        state->rng_trace = watched;
        state->import_descriptor_original = original;
        state->budget = state->executed + 50000000;
    }
    Word invoke(Word root, std::initializer_list<Word> args) {
        auto& s = *state;
        guest::Cpu c(s);
        const auto top = c.sp();
        unsigned arg = 3;
        for (auto value : args) c.set(arg++, value);
        c.set_lr(return_sentinel);
        s.pc = root;
        if (observed)
            run_until(s, return_sentinel);
        else
            run_owner_until(s, return_sentinel);
        require(s.pc == return_sentinel && c.sp() == top && c.r(2) == toc && !s.dispatch_scope && !s.native_scope,
                "Rulebook return");
        return c.r(3);
    }
    std::uint64_t count(Word entry) const {
        const auto& d = ruling_body_diagnostics(*state);
        return (d.original                   ? d.original_calls
                : match_pc_profile_enabled() ? d.profile_original_calls
                                             : d.returns)
            .at(owner::Index::find(entry));
    }
    void compare(const Run& other, const std::string& label) const {
        compare_family(ruling_body_diagnostics(*state), ruling_body_diagnostics(*other.state), label + " routes");
        compare_family(zipdir_diagnostics(*state), zipdir_diagnostics(*other.state), label + " zip");
        compare_family(record_list_diagnostics(*state), record_list_diagnostics(*other.state), label + " lists");
        if (observed && other.observed) {
            require(!trace.events.empty() && trace.events == other.trace.events, label + " call and return registers");
            require(state->rng_ordered_digest == other.state->rng_ordered_digest, label + " RNG order");
        }
        require(state->rng_original_calls == other.state->rng_calls && !other.state->rng_original_resume,
                label + " random draws");
        const auto& descriptors = match_pc_profile_enabled() ? other.state->import_descriptor_profile_original_calls
                                                             : other.state->import_descriptor_calls;
        require(state->import_descriptor_original_calls == descriptors, label + " descriptor calls");
        Image(*state).compare(*other.state, label);
    }
};
void exercise_world(State& initial) {
    guest::Cpu c(initial);
    c.set(2, toc);
    map_world_scratch(initial, base, 0xb0000);
    const auto cell = [&](int offset) { return c.u32(c.toc(offset)); };
    const auto office = cell(-0x7aa4), staff_table = cell(-0x7be0);
    const auto directory_base = c.u32(office + 0x14);
    const auto body = c.u32(c.u32(office));
    require(body && directory_base && staff_table, "No general body in capture");
    const auto slot = c.u8(body + 4);
    c.put32(c.u32(office), source);
    Word id = 0;
    const auto staff_count = cell(-0x7be4);
    while (id < staff_count && c.i8(directory_base + 44 * id + slot * 8) != -1) ++id;
    require(id < staff_count && slot < 5 && c.u32(staff_table + id * 0x70) == id,
            "No free slot in the discipline directory");
    const Word player = staff_table + id * 0x70;
    for (auto at : {source, restored}) {
        c.put8(at + 4, slot);
        c.put8(at + 5, 0);
        c.put8(at + 6, 9);
        c.put32(at + 24, ~0u);
        c.put32(at + 28, ~0u);
    }
    c.put32(incident, id);
    c.put8(incident + 0x2e, 10);
    c.put32(match_info + 0x14, cell(-0x7bbc));
    c.put32(match_info + 0x1c, cell(-0x7be8));
    c.put32(file, handle);
    c.put8(handle + 4, 1);
    c.put8(handle + 28, 4);
    c.put32(handle + 32, 1);
    c.put32(terminator, 0x23b15912);
    Run reference(initial, true, true), modern(initial, false, true), plain(initial, false, false);
    const auto invoke = [&](Word root, std::initializer_list<Word> args) {
        const auto label = hex_address(root);
        const auto prior = owner::Index::find(root) == owner::Index::missing ? 0 : reference.count(root);
        const auto result = reference.invoke(root, args);
        for (auto run : {&modern, &plain}) {
            require(run->invoke(root, args) == result, label + " result");
            reference.compare(*run, label + (run->observed ? " observed" : " plain"));
        }
        if (owner::Index::find(root) != owner::Index::missing)
            require(reference.count(root) > prior, label + " missing body");
        return result;
    };
    require(invoke(0x105bb3e0, {source, 0}) == source, "Empty rulebook construction");
    invoke(0x105b3360, {source, player});
    invoke(0x105bbee0, {source, match_info, incident, 0, 0, 0});
    invoke(0x105bc2a0, {source, incident, match_info});
    require(!invoke(0x105bc600, {source, player, 1, 0, 0}), "Vacant row");
    const auto row = invoke(0x105bc2b0, {source, id, 1});
    require(row && invoke(0x105bc2b0, {source, id, 0}) == row, "Booking insertion and lookup");
    require(!invoke(0x105bcef0, {source, id, 0, 0, 0}), "No warning in base book");
    require(!invoke(0x105bca10, {source, player, text_buffer, 100}), "Default description");
    invoke(0x105bc4f0, {source, id, 0});
    invoke(0x105bc5c0, {source, id});
    invoke(0x105bd480, {source, 0});
    require(invoke(0x105bd010, {source, hearing, incident, 1}) == 1, "Create hearing");
    // Keep this hearing in the future. This exercises queueing,
    // persistence and removal without changing the capture's news.
    guest::Cpu live(*modern.state);
    const auto queue = live.u32(source + 8);
    for (auto* run : {&reference, &modern, &plain}) {
        guest::Cpu q(*run->state);
        q.put16(hearing + 0x1a, 0xffff);
        q.put32(hearing + 0x24, 0);
        q.put32(hearing + 0x28, 0);
        q.put32(hearing + 0x30, 0);
        q.put32(hearing + 0x34, 1);
        q.put32(hearing + 0x70, 0x8380fe01);
        q.put8(row + 4, 4);
    }
    invoke(0x10738d10, {queue, hearing, 120});
    invoke(0x105bbb10, {source, c.toc(-0x7b80)});
    require(live.u16(queue) == 1, "Hearing removed before its date");
    invoke(0x105bb8a0, {source, file});
    constexpr Word size = 4 + 16 + 2 + 120;
    require(live.u32(handle + 8) == size && live.u32(handle + 40) == size, "Stored rulebook size");
    // A distinct following field finishes the last run of the compressed
    // member. Supply that buffer as the next reader's input in memory.
    require(invoke(0x10747cc0, {terminator, 1, 4, handle}) == 4, "Compressed suffix");
    const auto bytes = live.u32(handle + 0xa21e8);
    require(bytes > 0 && bytes < 512, "Compressed length");
    for (auto* run : {&reference, &modern, &plain}) {
        auto& memory = run->state->memory;
        guest::Cpu q(*run->state);
        memory.copy_in(handle + 0x40764, memory.copy_out(handle + 0x714a4, bytes));
        q.put8(handle + 4, 0);
        q.put32(handle + 8, 0);
        q.put32(handle + 16, 0);
        q.put32(handle + 20, 0);
        q.put8(handle + 24, 0);
        q.put32(handle + 0xa21e4, 0);
        q.put32(handle + 0xa21ec, bytes);
    }
    require(invoke(0x105bb3e0, {restored, file}) == restored && live.u32(handle + 8) == size, "Loaded rulebook length");
    const auto copy = live.u32(restored + 8), saved = live.u32(live.u32(copy + 4));
    require(live.u32(restored + 20) == 1 && live.u16(copy) == 1 && live.u32(saved + 0x20) == id,
            "Restored list contents");
    require(live.u32(saved + 0x38) == cell(-0x7bbc) && live.u32(saved + 0x3c) == cell(-0x7548) &&
                live.u32(saved + 0x40) == cell(-0x7be8) && live.u32(saved + 0x44) == cell(-0x7be8) + 0x248,
            "Restored database references");
    auto& memory = modern.state->memory;
    require(memory.copy_out(live.u32(restored + 12), 16) == memory.copy_out(row, 16), "Serialized booking bytes");
    for (Word i = 0; i < 120; ++i)
        if (i < 0x38 || i >= 0x48) require(live.u8(saved + i) == live.u8(hearing + i), "Serialized report byte");
    require(reference.count(0x105bb540) && reference.count(0x105b3370) && reference.count(0x105b3380),
            "Load and save virtual methods");
    invoke(0x105bb4c0, {restored, 0});
    std::cout << "Round-tripped " << size << " bytes through the compressed member and live list\n";
    invoke(0x105bd4f0, {source, id});
    invoke(0x105bbd40, {source});
    invoke(0x105bb4c0, {source, 0});
    for (auto entry : owner::entries)
        if (entry != 0x105bcf80) require(reference.count(entry) != 0, "Unreached live entry " + hex_address(entry));
    std::cout << "Observed " << modern.trace.events.size() / 2 << " rulebook calls in a captured world\n";
    modern.trace.events.back().registers[12] ^= 1;
    try {
        reference.compare(modern, "Corrupt");
    } catch (const std::runtime_error& e) {
        if (std::string_view(e.what()) == "Corrupt call and return registers") return;
        throw;
    }
    throw std::runtime_error("Missing corrupt callback control");
}
} // namespace
} // namespace cm::checks::rulebooks
int main(int argc, char** argv) try {
    using namespace cm::checks::rulebooks;
    require(argc == 2, "Expected a captured week");
    auto state = std::make_unique<State>();
    load_match_snapshot(*state, argv[1]);
    exercise_world(*state);
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
