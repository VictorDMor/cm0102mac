#include "session.hpp"

namespace cm::checks::lists {
namespace {
struct Operation {
    Word entry;
    unsigned length;
    bool fail = false;
    bool missing = false;
    bool cycle = false;
};
struct Boundary {
    std::string error;
    std::vector<std::pair<Word, Word>> writes;
    std::uint64_t steps;
    bool operator==(const Boundary&) const = default;
};
struct Monitor final : MemoryObserver {
    State& s;
    Boundary& result;
    Monitor(State& s, Boundary& result) : s(s), result(result) {}
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word address, const std::uint8_t*, std::size_t) override { result.writes.emplace_back(address, s.pc); }
};

Boundary execute(Session& session, Operation op, Word budget) {
    auto& s = *session.state;
    auto& c = session.cpu;
    session.run(empty);
    for (unsigned i = 0; i < op.length; ++i) session.insert(list, i + 1);
    const Word head = c.u32(list + 4);
    c.put32(list + 12, head);
    Word item = value;
    if (op.entry == assign) {
        session.run(empty, source);
        for (Word id : {5, 6, 7}) session.insert(source, id);
        item = source;
    } else if (op.entry == remove_node) {
        item = op.length == 1 ? head : c.u32(head + 8);
        c.put32(list + 12, item);
    } else if (op.entry == remove_value) {
        c.put32(value + 8, op.missing ? 8 : op.length);
    }
    if (op.fail) session.heap.fail_at = session.heap.nodes + 1;
    if (op.cycle) {
        const auto first = op.entry == assign ? c.u32(source + 4) : head;
        c.put32(first + 8, first);
        // No exhaustion of the synthetic heap may mask a budget stop.
        session.heap.fail_all_nodes = true;
    }
    session.heap.events.clear();
    const auto start = s.executed;
    Boundary boundary{};
    Monitor monitor(s, boundary);
    Scope<MemoryObserver> watch(s.memory.date_observer, &monitor);
    try {
        session.run(op.entry, list, item, 40, budget);
    } catch (const std::runtime_error& e) {
        if (std::string_view(e.what()) != "Native instruction budget exhausted") throw;
        boundary.error = e.what();
    }
    boundary.steps = s.executed - start;
    const auto& d = record_list_diagnostics(s);
    require(!s.native_scope && !d.original_body && !d.resume, "Escaped list boundary");
    return boundary;
}
} // namespace

void check_limits() {
    unsigned prefixes = 0, stops = 0;
    for (auto op : {Operation{forward, 0}, Operation{forward, 1}, Operation{backward, 0}, Operation{backward, 1},
                    Operation{peek, 0}, Operation{peek, 1}, Operation{append, 0}, Operation{append, 1},
                    Operation{append, 0, true}, Operation{append, 1, true}, Operation{remove_node, 1},
                    Operation{remove_node, 3}, Operation{remove_value, 1}, Operation{remove_value, 2},
                    Operation{remove_value, 2, false, true}, Operation{assign, 2, true}}) {
        // Complete straight-line blocks may finish past the requested limit.
        // Stop at the first returning budget and also compare the full run.
        for (Word budget = 0; budget <= 10000; ++budget) {
            Session before(true), after(false);
            const auto a = execute(before, op, budget), b = execute(after, op, budget);
            const auto label =
                hex_address(op.entry) + " length=" + std::to_string(op.length) + " budget=" + std::to_string(budget);
            before.same(after, label);
            require(a == b, label + " budget, fault or writer PC");
            ++prefixes;
            if (a.error.empty()) break;
            ++stops;
            require(budget < 10000, label + " did not return");
        }
    }
    require(stops && prefixes == stops + 16, "Missing list boundary comparison");
    for (auto op : {Operation{remove_value, 1, false, true, true}, Operation{assign, 0, false, false, true}}) {
        for (Word budget : {1, 39, 220, 551, 1443, 4000}) {
            Session before(true), after(false);
            const auto a = execute(before, op, budget), b = execute(after, op, budget);
            before.same(after, "Cyclic record chain");
            require(a == b && !a.error.empty() && b.steps > budget, "Cyclic list escaped its budget");
            ++prefixes;
            ++stops;
        }
    }
    std::cout << prefixes << " exact prefixes including " << stops << " budget stops\n";
}
} // namespace cm::checks::lists
