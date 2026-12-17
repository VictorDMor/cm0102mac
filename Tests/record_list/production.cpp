#include "session.hpp"
#include "compat/record_list/empty.hpp"
#include "engine_initialization_fixtures.hpp"
#include "tree_mutation_adapter.hpp"

namespace cm::checks::lists {
namespace {
using cm::engine_initialization_checks::NativeEnvironment;
constexpr Word other = fixture + 0x600;

Word perform(State& s, Word entry, Word header = list, Word item = 0) {
    guest::Cpu c(s);
    const auto sp = c.sp();
    c.set({{3, header}, {4, item}, {5, 40}});
    c.set_lr(return_sentinel);
    s.pc = entry;
    run_until(s, return_sentinel);
    require(s.pc == return_sentinel && c.sp() == sp && !s.dispatch_scope && !s.native_scope,
            "Production list boundary");
    return c.r(3);
}

// Change SP during the child link reload. Its caller uses the new
// frame until the first head store. An extra ABI assertion between
// the guest return and that store would change a valid continuation.
struct MovedFrame final : MemoryObserver {
    State& state;
    Word parent = 0;
    unsigned stage = 0;
    explicit MovedFrame(State& s) : state(s) {}
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void read(Word at, const std::uint8_t*, unsigned) override {
        if (stage || state.pc != 0x10738bdc) return;
        guest::Cpu c(state);
        parent = c.sp() + 64;
        require(at == parent + 8, "Destructor link slot");
        ++stage;
        const auto replacement = parent - 256;
        c.put32(replacement - 8, list);
        c.put32(replacement - 4, 0);
        c.set(1, replacement - 64);
    }
    void written(Word at, const std::uint8_t*, std::size_t) override {
        if (stage != 1 || at != list + 4) return;
        guest::Cpu c(state);
        require(state.pc == 0x10738ccc && c.sp() == parent - 256, "Parent lost live stack");
        c.set(1, parent);
        ++stage;
    }
};

void shifted(State& s) {
    perform(s, empty);
    require(perform(s, append, list, value), "Prepare list for stack mutation");
    MovedFrame callback(s);
    Scope<MemoryObserver> watch(s.memory.date_observer, &callback);
    perform(s, clear);
    require(callback.stage == 2, "Missing shifted-stack publication");
}

struct ConstructorWatch final : MemoryObserver {
    State& state;
    unsigned writes = 0;
    explicit ConstructorWatch(State& s, bool wrapped = false) : state(s) {
        if (wrapped) restrict_write_notifications(0, 12);
    }
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word, const std::uint8_t*, std::size_t) override {
        require(state.dispatch_scope && state.dispatch_scope->return_pc() == return_sentinel,
                "A constructor observer needs a transfer destination");
        ++writes;
    }
};

bool handle_constructor(State& s) {
    require((s.pc == empty || s.pc == 0x1074dec0) && s.dispatch_scope, "Unexpected constructor probe");
    guest::Cpu c(s);
    c.set(3, other);
    c.finish();
    return true;
}

void leaf_boundaries(State& s) {
    for (Word entry : {empty, 0x1074dec0u}) {
        {
            Scope<bool(State&)> installed(dispatch_probe, handle_constructor);
            require(perform(s, entry) == other, "Constructor skipped top-level dispatch probe");
        }
        ConstructorWatch watched(s);
        Scope<MemoryObserver> installed(s.memory.observer, &watched);
        require(perform(s, entry) == list && watched.writes == 4, "Constructor memory observer");
    }
}

// Only the child's own observer is installed. It may transfer back to
// the caller after the child returns. The target is the saved link.
struct ChildWatch final : compat::RoutineObserver, TreeMutationBoundaryObserver {
    bool appended = false, disposed = false;
    void enter(const State& s, Word entry, bool) override {
        if (entry == append) appended = s.dispatch_scope && s.dispatch_scope->return_pc() == 0x1073908c;
        if (entry == 0x1074ea30) disposed = s.dispatch_scope && s.dispatch_scope->return_pc() == 0x1074e020;
    }
    void leave(State&, Word, bool, bool) override {}
    void leave(State&, Word, bool, TreeMutationOutcome) override {}
};

void family_boundaries(State& s) {
    ChildWatch observer;
    perform(s, empty, source);
    require(perform(s, append, source, value), "Prepare record for assignment");
    {
        Scope<compat::RoutineObserver> installed(record_list_diagnostics(s).observer, &observer);
        perform(s, assign, list, source);
    }
    perform(s, clear, source);
    perform(s, clear);
    {
        Scope<TreeMutationBoundaryObserver> installed(tree_mutation_diagnostics(s).observer, &observer);
        perform(s, 0x1074e000);
    }
    require(observer.appended, "List observer missed the append return boundary");
    require(observer.disposed, "Tree observer missed the cleanup return boundary");
}

void wrapped_boundaries(State& s) {
    constexpr Word header = 0xfffffffc;
    s.memory.map(header, 4);
    s.memory.map(0, 12);
    for (Word entry : {empty, 0x1074dec0u}) {
        ConstructorWatch watched(s, true);
        Scope<MemoryObserver> installed(s.memory.observer, &watched);
        require(perform(s, entry, header) == header && watched.writes == 3, "Wrapped constructor field writes");
    }
}

bool child_seen = false;
void capture_scope(State& s, Word pc) {
    if (pc == destroy) child_seen = s.dispatch_scope && s.dispatch_scope->return_pc() == 0x10738ccc;
}

void boundaries(const State& seed) {
    auto old = clone(seed), current = clone(seed);
    NativeEnvironment environment(*old, *current);
    utility_object_diagnostics(*old).original = true;
    record_list_diagnostics(*old).original = true;
    leaf_boundaries(*old);
    leaf_boundaries(*current);
    shifted(*old);
    shifted(*current);
    Image(*old).compare(*current, "Moved destructor frame");
    family_boundaries(*current);
    wrapped_boundaries(*old);
    wrapped_boundaries(*current);
    require(perform(*current, append, list, value), "Prepare nested scope");
    Scope<void(State&, Word)> installed(native_scope_probe, capture_scope);
    perform(*current, clear);
    require(child_seen, "A scope probe missed the node destructor return boundary");
    std::cout << "Live child stack and nested dispatch scope checks passed\n";
}

void exercise(const State& seed, unsigned selection) {
    auto old = clone(seed), current = clone(seed);
    NativeEnvironment environment(*old, *current);
    auto& original = record_list_diagnostics(*old);
    auto& d = record_list_diagnostics(*current);
    auto& objects = utility_object_diagnostics(*current);
    original.original = utility_object_diagnostics(*old).original = true;
    d.original = selection == 1;
    objects.original = selection == 2;
    if (selection == 3) {
        current->cpp_object_storage_original = old->cpp_object_storage_original = true;
        current->memory_primitives_original = old->memory_primitives_original = true;
    }

    require(!dispatch_probe && !routine_checker && !current->memory.observer && !current->memory.date_observer,
            "Expected actual owner calls without interception");
    auto pair = [&](Word entry, Word header, Word item = 0) {
        const auto result = perform(*old, entry, header, item);
        const auto actual = perform(*current, entry, header, item);
        const auto label = hex_address(entry) + " selection=" + std::to_string(selection);
        require(result == actual && old->executed == current->executed, label + " call result or accounting");
        Image(*old).compare(*current, label);
        return actual;
    };
    guest::Cpu c(*current);
    pair(empty, list);
    pair(empty, source);
    const auto first = pair(append, source, value);
    const auto second = pair(append, source, other);
    require(first && second && pair(append, list, other), "Production record allocation");
    pair(assign, list, source);
    require(!c.u32(source + 12) && c.u16(list) == 2, "Copy did not advance source");
    const auto head = c.u32(list + 4);
    for (auto* s : {old.get(), current.get()}) guest::Cpu(*s).put32(list + 12, head);
    const auto copy = pair(peek, list);
    require(copy && copy != first && pair(forward, list) == copy, "Missing independent record copy");
    require(pair(backward, list) != second && c.u32(list + 12) == head, "Reverse cursor");
    require(pair(remove_value, list, other) && c.u16(list) == 1, "Byte removal");
    require(pair(remove_node, list, head) && !c.u16(list), "Node removal");
    pair(clear, source);
    pair(teardown, list, 0xffffffff);
    pair(teardown, source, 0);
    require(old->allocated == seed.allocated && current->allocated == seed.allocated, "Record allocation leaked");
    for (unsigned i = 0; i < owner::entries.size(); ++i) {
        require(original.original_calls[i] && d.calls[i] == d.returns[i] && !d.exits[i] &&
                    d.calls[i] + d.original_calls[i] == original.original_calls[i] &&
                    bool(d.original_calls[i]) == d.original,
                "Missing list route");
    }
    for (unsigned i = 0; i < 5; ++i)
        require(objects.calls[i] == objects.returns[i] &&
                    (objects.original ? objects.original_calls[i] : objects.calls[i]),
                "Missing lifetime route");
    const auto report = utility_object_call_summary(*current);
    require(report.contains("utility_object.dispatch_escapes=0\n") && std::ranges::count(report, '\n') == 12,
            "Unexpected utility dispatch report");
    const auto& storage =
        selection == 3 ? current->cpp_object_storage_original_calls : current->cpp_object_storage_calls;
    const auto& memory = selection == 3 ? current->memory_primitives_original_calls : current->memory_primitives_calls;
    auto used = [](const auto& counters, const auto& entries, Word target) {
        const auto pos = std::find(entries.begin(), entries.end(), target);
        return pos != entries.end() && counters.at(pos - entries.begin()) != 0;
    };
    for (Word entry : {0x10773520, 0x107735a0, 0x107735f0, 0x10773610})
        require(used(storage, cpp_object_storage_entries, entry), "Missing storage call " + hex_address(entry));
    for (Word entry : {0x10739ef0, 0x10778390})
        require(used(memory, memory_primitives_entries, entry), "Missing memory call " + hex_address(entry));
    std::cout << "Unprobed production list sequence, selection " << selection << " passed\n";
}
} // namespace

void production(const std::filesystem::path& export_dir) {
    auto seed = std::make_unique<State>();
    load_program(*seed, export_dir);
    seed->budget = 100000000;
    seed->memory.map(fixture, 0x1000);
    seed->memory.copy_in(fixture, std::vector<std::uint8_t>(0x1000, 0xa7));
    seed->memory.write<4>(other, 0x12131415);
    for (unsigned selection = 0; selection < 4; ++selection) exercise(*seed, selection);
    boundaries(*seed);
}
} // namespace cm::checks::lists

int main(int argc, char** argv) try {
    cm::semantic_io_checks::require(argc == 2, "Expected original fixture directory");
    cm::checks::lists::production(argv[1]);
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
