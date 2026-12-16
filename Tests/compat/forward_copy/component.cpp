#include "fixture.hpp"
#include "compat/runtime/forward_copy.hpp"
#include "support/isolated_coverage.hpp"

namespace cm::aot {
bool forward_copy_reference(State&, std::uint32_t root, bool first);
void forward_copy_step(State&, std::uint32_t at) {
    cm::checks::isolated::step(at);
}
} // namespace cm::aot
namespace cm::checks::isolated {
Shape forward_copy_shape(Word);
}

namespace cm::checks::copy {
namespace {
using compat::copy_forward;
Suite<forward_copy_reference> suite("Forward copy");

void ranges() {
    Plan normal;
    normal.mutation = normal.repeat_unobserved = true;
    for (bool overflow : {false, true}) {
        suite.compare(*input(0, end, UINT32_MAX, overflow), copy_forward, normal);
        suite.compare(*input(end, end, 0, overflow), copy_forward, normal);
        for (Word size : {1, 2, 3, 5, 7, 8, 15, 16, 31, 32, 51, 64, 101, 127, 152}) {
            for (int delta : {-63, -8, -1, 0, 1, 2, 7, 12, 32, 63, 192}) {
                auto s = input(source + delta, source, size, overflow);
                const auto actual = suite.compare(*s, copy_forward, normal);
                guest::Cpu c(*actual);
                require(c.r(3) == source + delta && c.r(4) == source + size && c.r(6) == source + delta + size &&
                            !c.r(5) && c.cr(0) == 2 + overflow && actual->r<1>(guest::reg::xer_ca) == 1,
                        "Copy cursors or flags");
                if (delta == 1)
                    for (Word i = 0; i < size; ++i)
                        require(c.u8(source + 1 + i) == c.u8(source), "Forward overlap lost a propagated byte");
            }
        }
    }
}
void partial_ranges() {
    Plan fault;
    fault.fault = fault.repeat_unobserved = true;
    for (Word bytes = 0; bytes <= 9; ++bytes) {
        for (Word size : {10u, 0x80000001u, UINT32_MAX}) {
            const auto bad_read = suite.compare(*input(destination, end - bytes, size), copy_forward, fault);
            guest::Cpu after_read(*bad_read);
            require(after_read.r(4) == end && after_read.r(5) == size - bytes && after_read.r(6) == destination + bytes,
                    "Failed load committed a byte");
            const auto bad_write = suite.compare(*input(end - bytes, source, size, true), copy_forward, fault);
            guest::Cpu after_write(*bad_write);
            require(after_write.r(4) == source + bytes + 1 && after_write.r(5) == size - bytes - 1 &&
                        after_write.r(6) == end && after_write.r(0) == after_write.u8(source + bytes),
                    "Failed store lost its source");
        }
    }
    suite.compare(*input(end, end + 1, 1), copy_forward, fault);
    suite.compare(*input(destination, 0, 1), copy_forward, fault);
    suite.compare(*input(end, source, 1), copy_forward, fault);
}

void wrapping() {
    Plan normal;
    normal.mutation = normal.repeat_unobserved = true;
    constexpr auto top = UINT32_MAX - 2;
    for (const auto [to, from] : {std::pair{top, source}, {destination, top}, {top + 1, top}, {destination, 0u}}) {
        auto initial = input(to, from, 7);
        initial->memory.map(top, 3);
        initial->memory.map(0, 8);
        guest::Cpu c(*initial);
        for (Word i = 0; i < 7; ++i) c.put8(from + i, 71 + i);
        suite.compare(*initial, copy_forward, normal);
    }
}

void callbacks() {
    // The source byte is fetched after the read hook. Change both that
    // byte and the live cursors before the decrement.
    Plan change;
    change.change = [](State& s, Effects& effects, Word at, unsigned) {
        if (effects.mutated || at != source + 1) return;
        effects.mutated = true;
        guest::Cpu c(s);
        c.put8(at, 99);
        c.set({{4, source + 4}, {5, 2}, {6, destination + 4}});
        c.set_cr(0, 0xd0);
    };
    const auto edited = suite.compare(*input(destination, source, 8), copy_forward, change);
    guest::Cpu c(*edited);
    require(c.u8(destination + 4) == 99 && c.u8(destination + 5) == c.u8(source + 5) && c.cr(0) == 0xd2,
            "Stale callback inputs");

    Plan stop;
    stop.on_write = [](State& s, Effects& effects, Word at, unsigned) {
        if (at != destination + 2) return;
        effects.mutated = true;
        guest::Cpu c(s);
        c.set_cr(0, 2);
        c.set(6, destination + 5);
    };
    const auto stopped = suite.compare(*input(destination, source, 8), copy_forward, stop);
    require(guest::Cpu(*stopped).r(5) == 5 && guest::Cpu(*stopped).r(6) == destination + 6, "Ignored write callback");

    // A count changed to zero after the initial check borrows on decrement.
    change.change = [](State& s, Effects& effects, Word, unsigned) {
        effects.mutated = true;
        guest::Cpu(s).set(5, 0);
    };
    change.on_write = stop.on_write;
    const auto underflow = suite.compare(*input(destination, source, 3), copy_forward, change);
    require(!underflow->r<1>(guest::reg::xer_ca) && guest::Cpu(*underflow).r(5) == UINT32_MAX, "Count borrow");
}
} // namespace
} // namespace cm::checks::copy

int main() try {
    using namespace cm::checks::copy;
    ranges();
    partial_ranges();
    wrapping();
    callbacks();
    suite.report(entry, 13, {});
    const auto result = check_coverage("Forward copy", suite.totals, forward_copy_shape);
    require(result == CoverageTotals{1, 13, 13, 3, 6, 0}, "Incomplete byte copy coverage");
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
