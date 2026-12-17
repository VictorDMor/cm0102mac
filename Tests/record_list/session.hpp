#pragma once
#include "fixture.hpp"
#include "list_search.hpp"
#include "list_search_index.hpp"
#include "routine_check.hpp"

namespace cm::checks::lists {
// Only the two allocation pairs are synthetic. Copies, comparisons,
// node lifetimes, cursor changes and nested list operations run together.
struct Storage {
    struct Event {
        Word target;
        decltype(State::registers) inputs;
        bool operator==(const Event&) const = default;
    };
    static constexpr Word start = fixture + 0x14000;
    std::map<Word, bool> live;
    std::vector<Event> events;
    Word next = start;
    unsigned nodes = 0, fail_at = 0;
    bool fail_all_nodes = false, fail_payload = false;

    bool handle(State& s) {
        constexpr Word buffer = 0x107735f0, release_buffer = 0x10773610, release = 0x107735a0;
        if (s.pc != allocate && s.pc != buffer && s.pc != release_buffer && s.pc != release) return false;
        guest::Cpu c(s);
        events.push_back({s.pc, s.registers});
        if (s.pc == allocate || s.pc == buffer) {
            const bool node = s.pc == allocate;
            require(node ? c.r(3) == 16 : c.r(3) == 40, "Record allocation width");
            if (node ? (++nodes == fail_at || fail_all_nodes) : fail_payload) {
                c.set(3, 0);
            } else {
                require(next - start < 4096 && live.emplace(next, node).second, "Allocation overlap");
                c.set(3, next);
                next += 64;
            }
        } else {
            const auto where = live.find(c.r(3));
            require(where != live.end() && where->second == (s.pc == release), "Mismatched or double release");
            live.erase(where);
            c.set(3, 0x49);
        }
        c.finish();
        return true;
    }
};
inline Storage* active;
inline bool service(State& s) {
    return active->handle(s);
}

inline constexpr Word empty = 0x10738c00, teardown = 0x10738c20, clear = 0x10738ca0;
struct Session {
    std::unique_ptr<State> state = input(empty);
    guest::Cpu cpu{*state};
    Storage heap;

    explicit Session(bool original, bool original_lifetime = false) {
        state->memory.map(Storage::start, 4096);
        state->memory.map(toc - 0x8000, 0x9000);
        // The copy service enters the real Carbon bridge through its CFM vector.
        constexpr Word move_import = 280984508, descriptor = fixture + 0x64;
        const auto* name = import_name(move_import);
        require(name && std::string_view(name) == "CarbonLib::BlockMoveData", "Missing record move import");
        cpu.put32(toc - 0x7e64, descriptor);
        cpu.put32(descriptor, move_import);
        cpu.put32(descriptor + 4, toc);
        record_list_diagnostics(*state).original = original;
        utility_object_diagnostics(*state).original = original_lifetime;
    }
    Word run(Word entry, Word header = list, Word item = 0, Word width = 40, Word allowance = 100000) {
        Scope<Storage> selected(active, &heap);
        Scope<bool(State&)> intercept(dispatch_probe, service);
        auto& s = *state;
        s.pc = entry;
        s.budget = s.executed + allowance;
        cpu.set({{3, header}, {4, item}, {5, width}});
        cpu.set_lr(return_sentinel);
        try {
            run_until(s, return_sentinel);
        } catch (const std::runtime_error& e) {
            if (std::string_view(e.what()) == "Native instruction budget exhausted") throw;
            throw std::runtime_error(hex_address(entry) + " at " + hex_address(s.pc) + " " + e.what());
        }
        require(s.pc == return_sentinel && cpu.sp() == stack && cpu.r(2) == toc && !s.native_scope,
                "Unbalanced list operation");
        return cpu.r(3);
    }
    Word insert(Word header, Word id) {
        cpu.put32(value + 8, id);
        const auto calls = state->native_calls;
        const auto payload = run(append, header, value);
        require(state->native_calls == calls + bool(payload), "Wrong number of record copies");
        if (payload) require(cpu.u32(payload + 8) == id && payload != value, "Missing owned copy");
        return payload;
    }
    void same(const Session& other, const std::string& label) const {
        Image(*state).compare(*other.state, label);
        require(heap.events == other.heap.events && heap.live == other.heap.live && heap.next == other.heap.next,
                label + " allocation trace");
    }
};
} // namespace cm::checks::lists
