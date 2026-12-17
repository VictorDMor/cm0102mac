#include "session.hpp"
#include "compat/record_list/empty.hpp"

namespace cm::checks::lists {
namespace {
struct Watch final : MemoryObserver {
    explicit Watch(Word at) { restrict_write_notifications(at, at + 1); }
    void mapped(Word, std::uint64_t) override {}
    void cleared(Word, std::uint64_t) override {}
    void written(Word, const std::uint8_t*, std::size_t) override {
        throw std::runtime_error("Unexpected observed empty-list store");
    }
};

auto local(Word entry, Word address, Word flag, Word sp = stack) {
    auto s = input(entry);
    guest::Cpu c(*s);
    c.set({{1, sp}, {3, address}, {4, flag}});
    c.put16(address, 0x4356);
    c.put16(address + 2, 0xdec0);
    c.put32(address + 4, entry == teardown ? 0 : fresh);
    c.put32(address + 8, node(0));
    c.put32(address + 12, node(2));
    s->executed = 101;
    s->budget = s->executed + (entry == teardown ? 23 : 6);
    return s;
}

bool attempt(State& s) {
    return s.pc == empty ? owner::try_initialize(s) : owner::try_discard_empty(s);
}

void unchanged(State& s, const char* label) {
    Image before(s);
    const auto executed = s.executed;
    require(!attempt(s) && executed == s.executed, label);
    before.compare(s, label);
}

void observed(unsigned entry) {
    auto s = local(entry, list, 0);
    const auto limit = s->budget;
    --s->budget;
    unchanged(*s, "One instruction short");
    s->budget = s->executed - 1;
    unchanged(*s, "Expired budget");
    s->budget = limit;
    {
        Scope<void(State&, Word)> installed(native_scope_probe, +[](State&, Word) {});
        unchanged(*s, "Native scope probe");
    }
    const auto first = entry == empty ? list : stack - 80;
    const auto end = entry == empty ? list + 16 : stack + 12;
    for (Word at = first; at < end; ++at) {
        Watch watch(at);
        Scope<MemoryObserver> installed(s->memory.observer, &watch);
        unchanged(*s, "Observer covers a store");
    }
    if (entry == empty) return;
    std::vector<std::pair<Word, unsigned>> trace;
    Scope<decltype(trace)> reads(s->memory.read_trace, &trace);
    unchanged(*s, "Traced list access");
    require(trace.empty(), "Read before declining");
}
} // namespace

void check_empty() {
    unsigned compared = 0;
    for (Word entry : {empty, teardown}) {
        observed(entry);
        for (Word flag : {0u, 0x8000u, 0xffffu, 0x10000u})
            for (Word offset : {0, 1, 3, 5})
                for (Word status : {0u, 1u}) {
                    auto s = local(entry, list + offset, flag, stack + offset);
                    s->wr<1>(guest::reg::xer_so, status);
                    auto original = clone(*s);
                    utility_object_diagnostics(*original).original = true;
                    run_until(*original, return_sentinel);
                    const Image expected(*original);
                    Watch unrelated(fresh);
                    Scope<MemoryObserver> watch(s->memory.observer, &unrelated);
                    require(attempt(*s) && s->executed == s->budget && original->executed == s->executed,
                            "Exact empty-list allowance");
                    expected.compare(*s, "Empty-list guest result and stack");
                    ++compared;
                }

        auto hole = input(entry);
        guest::Cpu c(*hole);
        c.set(3, fixture + 0x2000 - (entry == empty ? 15 : 7));
        c.set(4, 0);
        unchanged(*hole, "Partial list mapping");
    }
    for (Word address = stack - 87; address < stack + 8; ++address) {
        auto s = local(teardown, address, 0);
        unchanged(*s, "Head overlaps frame");
    }
    for (Word flag : {1u, 2u, 0x7fffu, 0x10001u}) {
        auto s = local(teardown, list, flag);
        unchanged(*s, "Deleting destructor");
    }
    auto s = local(teardown, list, 0);
    guest::Cpu c(*s);
    c.put16(list, 0);
    c.put32(list + 4, node(0));
    unchanged(*s, "Zero count with a head");
    c.set(3, 0);
    unchanged(*s, "Null list");
    c.set(3, list);
    c.put32(list + 4, 0);
    c.set(1, stack - 0x1000 + 79);
    unchanged(*s, "Missing first byte of frame");
    std::cout << compared << " unobserved empty-list comparisons and guard checks\n";
}
} // namespace cm::checks::lists
