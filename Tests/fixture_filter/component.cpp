#include "fixture.hpp"
#include "support/isolated_coverage.hpp"

namespace cm::aot {
void fixture_filter_step(State&, std::uint32_t pc) {
    cm::checks::isolated::step(pc);
}
} // namespace cm::aot
namespace cm::checks::isolated {
Shape fixture_filter_shape(Word);
}

namespace cm::checks::fixtures {
Suite<fixture_filter_reference> suite("Fixture filter");

void check(const State& initial, Rewrite body, bool expected, Change change = {}) {
    auto result = suite.compare(initial, body, {.change = change, .mutation = true, .repeat_unobserved = !change});
    require(guest::Cpu(*result).r(3) == Word(expected), "Classification at " + hex_address(initial.pc));
}
void fault(const State& initial, Rewrite body) {
    suite.compare(initial, body, {.fault = true, .repeat_unobserved = true});
}
Change replace_on_read(Word at, Word destination, Word value) {
    return [=](State& s, Effects& e, Word address, unsigned) {
        if (address != at || e.mutated) return;
        e.mutated = true;
        guest::Cpu(s).put32(destination, value);
    };
}

void check_friendlies() {
    auto s = input(friendly);
    guest::Cpu c(*s);
    c.set(3, invalid);
    fault(*s, owner::friendly);
    c.set(3, manager);
    for (Word address : {ordinary, invalid, 0u, 0x90000000u, 0xffffffffu}) {
        c.set(4, address);
        c.put32(manager + 4, address);
        check(*s, owner::friendly, true);
    }
    c.put32(manager + 4, ordinary);
    c.set(4, record);
    fault(*s, owner::friendly); // missing count slot
    bind(*s, toc - 0x7b64, invalid);
    fault(*s, owner::friendly); // missing count cell
    c.put32(toc - 0x7b64, count);
    c.set(4, 0);
    fault(*s, owner::friendly); // null record distinct from the default
    c.set(4, record);
    check(*s, owner::friendly, false); // same numeric id, distinct records
    check(*s, owner::friendly, true, replace_on_read(record, count, 199));
    check(*s, owner::friendly, true, replace_on_read(toc - 0x7b64, record, 409));

    for (Word size : {0u, 1u, 126u, 127u, 128u, 536u, 0x7fffffffu, 0x80000000u, 0x8000007fu, 0xffffffffu}) {
        c.put32(count, size);
        for (Word id :
             {0u, 1u, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xffffffffu, size - 128, size - 127, size - 126, size}) {
            s->wr<1>(guest::reg::xer_so, size & 1);
            s->wr<1>(guest::reg::xer_ca, id & 1);
            c.put32(record, id);
            check(*s, owner::friendly, std::int32_t(id) >= std::int32_t(size - 127));
        }
    }
}

void check_wrapped_addresses() {
    // The manager's field crosses zero and the negative TOC offsets
    // land on the high side of the 32-bit address space.
    constexpr Word low_toc = 0x4000;
    auto s = input(friendly);
    guest::Cpu c(*s);
    c.set({{2, low_toc}, {3, 0xfffffffcu}, {4, record}});
    bind(*s, 0, record);
    check(*s, owner::friendly, true);
    c.put32(0, ordinary);
    bind(*s, low_toc - 0x7b64, count);
    check(*s, owner::friendly, false);
    for (auto [entry, body] : {std::pair{daily, &owner::daily}, std::pair{statistics, &owner::statistics}}) {
        s->pc = entry;
        bind(*s, low_toc + (entry == daily ? daily_slots.front() : stats_slots.front()) - toc, record);
        check(*s, body, true);
    }
}

void check_list(Word entry, Rewrite body, std::span<const Word> slots) {
    auto s = input(entry);
    guest::Cpu c(*s);
    c.set(4, 0);
    check(*s, body, false);
    c.set(4, record);
    for (unsigned i = 0; i != slots.size(); ++i) {
        fault(*s, body); // next slot missing
        bind(*s, slots[i], invalid);
        fault(*s, body); // next cell missing
        c.put32(slots[i], cell(i));
        if (i == 0) {
            c.set(4, invalid);
            fault(*s, body);
            c.set(4, record);
        }
        // The remainder of the table is deliberately unmapped.
        for (Word id : {0u, 72u, 0xffffffffu, 0x80000000u}) {
            s->wr<1>(guest::reg::xer_so, id & 1);
            c.put32(record, id);
            c.put32(cell(i), id);
            check(*s, body, true);
        }
        c.put32(record, 72);
        c.put32(cell(i), 101 + i);
    }
    for (Word id : {0u, 72u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
        c.put32(record, id);
        check(*s, body, false);
    }
    c.put32(record, 72);
    check(*s, body, true, replace_on_read(cell(0), slots.back(), record));
    check(*s, body, true, replace_on_read(record, cell(0), 72));
    check(*s, body, false, replace_on_read(cell(0), record, 102));
}

} // namespace cm::checks::fixtures

int main() try {
    using namespace cm::checks::fixtures;
    check_friendlies();
    check_wrapped_addresses();
    check_list(daily, owner::daily, daily_slots);
    check_list(statistics, owner::statistics, stats_slots);
    suite.report(friendly, 14, {});
    suite.report(daily, 21, {});
    suite.report(statistics, 31, {});
    for (const auto& [entry, record] : suite.totals)
        require(record.changed && record.faults, "Missing boundary case at " + hex_address(entry));
    require(check_coverage("Fixture filter", suite.totals, fixture_filter_shape) ==
                CoverageTotals{3, 66, 66, 12, 24, 0},
            "Classification coverage");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
