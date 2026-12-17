#include "aot_runtime.hpp"
#include "guest_abi.hpp"
#include "guest_frame_observation.hpp"
#include "guest_register_frame.hpp"
#include <algorithm>
#include <chrono>
#include <iostream>
#include <random>
#include <csignal>
#include <cstdlib>
#include <functional>
#include <thread>
#include <unistd.h>
#include <sys/wait.h>

using namespace cm::aot;
namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
bool accepts(Memory& memory, std::uint32_t address, std::size_t size) {
    try { (void)memory.copy_out(address, size); return true; }
    catch (const std::runtime_error& error) {
        require(std::string(error.what()) == "Unmapped data access at " + hex_address(address), "Unexpected memory diagnostic");
        return false;
    }
}
template <unsigned N> bool accepts_scalar(Memory& memory, std::uint64_t address) {
    const auto access = [&](bool write) {
        try {
            if (write) memory.write<N>(address, 0);
            else (void)memory.read<N>(address);
            return true;
        } catch (const std::runtime_error& error) {
            require(std::string(error.what()) == "Unmapped data access at " + hex_address(std::uint32_t(address)),
                    "Unexpected scalar access diagnostic");
            return false;
        }
    };
    const bool readable = access(false);
    require(access(true) == readable, "Read and write bounds disagree");
    return readable;
}
void rejected_wide_read(Memory& memory, std::uint64_t address) {
    bool rejected = false;
    try { (void)memory.read<8>(address); }
    catch (const std::runtime_error& error) {
        rejected = std::string(error.what()) == "Unmapped data access at " + hex_address(std::uint32_t(address));
    }
    require(rejected, "Wide or wrapping read was not rejected");
}
struct WriteObserver final : MemoryObserver {
    unsigned calls = 0;
    std::vector<std::pair<std::uint32_t, std::size_t>> writes;
    void mapped(std::uint32_t, std::uint64_t) override {}
    void cleared(std::uint32_t, std::uint64_t) override {}
    void written(std::uint32_t address, const std::uint8_t*, std::size_t size) override {
        ++calls;
        writes.emplace_back(address, size);
    }
    void interval(std::uint64_t begin, std::uint64_t end) { restrict_write_notifications(begin, end); }
};

struct ReadObserver final : MemoryObserver {
    Memory& memory;
    std::vector<std::pair<std::uint32_t, unsigned>>* trace = nullptr;
    unsigned calls = 0;
    bool mutate = false, fail = false;
    explicit ReadObserver(Memory& value) : memory(value) {}
    void mapped(std::uint32_t, std::uint64_t) override {}
    void cleared(std::uint32_t, std::uint64_t) override {}
    void written(std::uint32_t, const std::uint8_t*, std::size_t) override {}
    void read(std::uint32_t address, const std::uint8_t*, unsigned size) override {
        ++calls;
        if (trace) require(!trace->empty() && trace->back() == std::pair(address, size),
                           "Read observer ran before its trace entry");
        if (mutate) memory.write<1>(address, 0x9a);
        if (fail) throw std::runtime_error("Read observer fault");
    }
};
void read_notification_checks() {
    Memory memory;
    constexpr std::uint32_t base = 0x36000000;
    memory.map(base, 128);
    ReadObserver observer(memory);
    std::vector<std::pair<std::uint32_t, unsigned>> trace;
    const auto verify = [&]<unsigned N>() {
        constexpr auto value = UINT64_C(0x0123456789abcdef) & mask<N>();
        memory.write<N>(base + 1, value);
        memory.read_trace = &trace;
        memory.date_observer = nullptr;
        const auto before = trace.size();
        require(memory.read<N>(base + 1) == value && trace.size() == before + 1,
                "Trace-only scalar read changed");
        memory.date_observer = &observer;
        observer.trace = &trace;
        observer.mutate = true;
        const auto changed = (value & ~(UINT64_C(255) << ((N - 1) * 8))) |
                             (UINT64_C(0x9a) << ((N - 1) * 8));
        require(memory.read<N>(base + 1) == changed,
                "Scalar value was loaded before the observer's write");
        memory.read_trace = observer.trace = nullptr;
        observer.mutate = false;
        require(memory.read<N>(base + 1) == changed, "Observer-only scalar read changed");
    };
    verify.template operator()<1>(); verify.template operator()<2>();
    verify.template operator()<4>(); verify.template operator()<8>();
    memory.read_trace = &trace;
    observer.trace = &trace;
    observer.mutate = observer.fail = true;
    bool failed = false;
    try { (void)memory.read<4>(base + 1); }
    catch (const std::runtime_error& error) { failed = std::string(error.what()) == "Read observer fault"; }
    require(failed, "Read observer exception was lost");
    const auto calls = observer.calls;
    const auto entries = trace.size();
    rejected_wide_read(memory, base + 125);
    require(observer.calls == calls && trace.size() == entries,
            "Invalid scalar read reached diagnostics");
    memory.read_trace = nullptr; memory.date_observer = nullptr;
    require(memory.read<1>(base + 1) == 0x9a, "Faulting observer's completed write was lost");
    memory.observer = &observer;
    (void)memory.read<4>(base + 1);
    require(observer.calls == calls, "Write observer unexpectedly received a read");
    memory.observer = nullptr;
    std::cout << "Scalar read trace/callback order, callback mutation and faults passed\n";
}

void write_notification_checks() {
    Memory memory;
    constexpr std::uint32_t base = 0x35000000;
    memory.map(base, 128);
    std::array<bool, 128> interested{};
    for (unsigned n = 32; n < 48; ++n) interested[n] = true;
    WriteObserver filtered, all_writes;
    filtered.interval(base + 32, base + 48);
    memory.observer = &filtered;
    memory.date_observer = &all_writes;
    const auto verify = [&]<unsigned N>(unsigned offset) {
        const auto before = filtered.calls, all_before = all_writes.calls;
        memory.write<N>(base + offset, 0x0123456789abcdef);
        const bool expected = std::any_of(interested.begin() + offset,
            interested.begin() + offset + N, [](bool value) { return value; });
        require(filtered.calls == before + expected, "Scalar write notification missed byte interest");
        require(all_writes.calls == all_before + 1, "General diagnostics lost a scalar write");
        if (expected) require(filtered.writes.back() == all_writes.writes.back(), "Filtered write extent changed");
    };
    for (unsigned offset = 0; offset < 64; ++offset) {
        verify.template operator()<1>(offset);
        verify.template operator()<2>(offset);
        verify.template operator()<4>(offset);
        verify.template operator()<8>(offset);
    }
    filtered.interval(0, 0);
    const auto before_empty = filtered.calls;
    memory.write<8>(base + 32, 0);
    // An empty interval counts as unrestricted: told more, never less (16d2078a).
    require(filtered.calls == before_empty + 1, "Empty write interest lost a scalar callback");
    // Bulk notifications retain their complete existing callback contract.
    memory.copy_in(base, {1, 2, 3});
    require(filtered.calls == before_empty + 2 && filtered.writes.back().second == 3,
            "Bulk write notification changed");
    memory.observer = memory.date_observer = nullptr;

    Memory high;
    high.map(0xfffffff0, 16);
    WriteObserver top;
    top.interval(0xffffffff, UINT64_C(0x100000000));
    high.observer = &top;
    high.write<8>(0xfffffff8, 1);
    require(top.calls == 1 && top.writes.back().first == 0xfffffff8,
            "Last address-space byte lost its overlapping wide write");
    const auto before_fault = top.calls;
    rejected_wide_read(high, 0xfffffff9);
    bool faulted = false;
    try { high.write<8>(0xfffffff9, 0); }
    catch (const std::runtime_error&) { faulted = true; }
    require(faulted && top.calls == before_fault, "Invalid write reached the observer");
    high.observer = nullptr;
    std::cout << "256 scalar write-interest byte-oracle cases, general/bulk observer preservation and top-boundary notifications passed\n";
}
void word_write_order_checks() {
    struct Observer final : MemoryObserver {
        std::vector<unsigned>& events;
        const unsigned id;
        std::uint32_t expected = 0;
        bool fail = false;
        Observer(std::vector<unsigned>& values, unsigned tag) : events(values), id(tag) {}
        void mapped(std::uint32_t, std::uint64_t) override {}
        void cleared(std::uint32_t, std::uint64_t) override {}
        void written(std::uint32_t, const std::uint8_t* bytes, std::size_t size) override {
            require(size == 4 && read_be<4>(bytes) == expected, "Word observers must see the stored word");
            events.push_back(id);
            if (fail) throw std::runtime_error("Word observer fault");
        }
    };
    // Cover a mapping that starts on a 64 KiB boundary (page index) and one
    // that starts inside a block (partial-start entry) of the exact check.
    for (const auto base : {0x37000000u, 0x37020100u}) {
        Memory memory;
        memory.map(base, 0x200);
        const auto address = base + 0x123;
        std::vector<unsigned> order;
        Observer general(order, 1), date(order, 2);
        memory.observer = &general;
        memory.date_observer = &date;
        general.expected = date.expected = 0xabcdef01;
        memory.write<4>(address, 0xabcdef01);
        require(order == std::vector<unsigned>{1, 2}, "Word notification ordering changed");
        order.clear();
        general.fail = true;
        general.expected = date.expected = 0;
        bool faulted = false;
        try { memory.write<4>(address, 0); }
        catch (const std::runtime_error& error) { faulted = std::string(error.what()) == "Word observer fault"; }
        require(faulted && order == std::vector<unsigned>{1} && memory.read<4>(address) == 0,
                "Faulting word observer changed write or notification semantics");
    }
}
// A normal scope exit can be interrupted by any of the epilogue's reads.
// The dispatcher must see the exact restored prefix and its own scope chain.
void interrupted_epilogue_checks() {
    constexpr std::uint32_t sp = 0x37100100;
    constexpr std::array<std::uint32_t, 5> addresses{sp - 16, sp - 12, sp - 8, sp + 4, sp + 8};
    struct Observer final : MemoryObserver {
        std::function<void(std::uint32_t, unsigned)> on_read;
        void mapped(std::uint32_t, std::uint64_t) override {}
        void cleared(std::uint32_t, std::uint64_t) override {}
        void written(std::uint32_t, const std::uint8_t*, std::size_t) override {}
        void read(std::uint32_t address, const std::uint8_t*, unsigned size) override { on_read(address, size); }
    } observer;
    auto state = std::make_unique<State>();
    guest::Cpu c(*state);
    state->memory.map(sp - 0x100, 0x200);
    GuestDispatchScope dispatch(*state);
    GuestNativeScope parent(*state);
    for (bool transfer : {false, true}) for (unsigned stop = 0; stop < addresses.size(); ++stop) {
        unsigned reads = 0;
        observer.on_read = [&](std::uint32_t address, unsigned size) {
            require(reads < addresses.size() && address == addresses[reads] && size == (reads == 2 ? 8u : 4u),
                    "Unexpected epilogue read");
            if (reads++ != stop) return;
            if (transfer) throw GuestContextTransfer{state.get(), &dispatch};
            throw std::runtime_error("Epilogue read fault");
        };
        c.set({{1, sp}, {30, 20}, {31, 30}});
        c.set_f(31, 4.5); c.set_cr(2, 5); c.set_lr(0x1234);
        bool caught = false;
        try {
            guest::Frame frame(c, 0x10100000, 0x40, {.first_gpr = 30, .first_fpr = 31, .cr = true});
            c.set({{0, 0x11223344}, {30, 2}, {31, 3}});
            c.set_f(31, 0.5); c.set_cr(2, 1); c.set_lr(0x5678);
            state->memory.date_observer = &observer;
        } catch (const GuestContextTransfer& jump) {
            caught = transfer && dispatch.resumes(jump);
        } catch (const std::runtime_error& error) {
            caught = !transfer && std::string_view(error.what()) == "Epilogue read fault";
        }
        state->memory.date_observer = nullptr;
        require(caught && reads == stop + 1 && state->native_scope == &parent && state->dispatch_scope == &dispatch,
                "Interrupted epilogue lost its owner or retried a read");
        require(c.r(30) == (stop >= 1 ? 20u : 2u) && c.r(31) == (stop >= 2 ? 30u : 3u) &&
                c.f(31) == (stop >= 3 ? 4.5 : 0.5) && c.cr(2) == (stop >= 4 ? 5 : 1) &&
                c.r(0) == 0x11223344 && c.lr() == 0x5678 && c.sp() == sp - 0x40, "Interrupted epilogue restored the wrong register prefix");
    }
}

void frame_restore_checks() {
    auto state = std::make_unique<State>();
    auto& memory = state->memory;
    guest::Cpu c(*state);
    constexpr std::uint32_t base = 0x37000000, caller = base + 0x100;
    constexpr auto first = caller - 12;
    memory.map(base, 0x200);
    memory.map(base + 0x20c, 4);
    memory.map(UINT32_MAX - 3, 4);
    c.set({{1, caller}, {29, 0x12345678}, {30, 0x90abcdef}, {31, 0xdeadbeef}});
    c.set_lr(0x56781234);
    {
        guest::Frame frame(c, 0x10100000, 0x40, {.first_gpr = 29});
        c.set({{29, 1}, {30, 2}, {31, 3}});
        frame.leave();
        require(c.r(29) == 0x12345678 && c.r(30) == 0x90abcdef && c.r(31) == 0xdeadbeef &&
                    c.sp() == caller && c.lr() == 0x56781234, "Contiguous frame restore changed the guest bytes");
    }
    std::array<std::uint8_t, 12> output;
    output.fill(0x5a);
    require(!memory.try_copy_unobserved(base + 0x1fc, output.data(), output.size()) &&
                !memory.try_copy_unobserved(UINT32_MAX - 3, output.data(), output.size()) &&
                std::ranges::all_of(output, [](auto byte) { return byte == 0x5a; }),
            "Declined range changed destination across a hole or guest address wrap");

    struct RestoreObserver final : MemoryObserver {
        Memory& memory;
        unsigned reads = 0;
        explicit RestoreObserver(Memory& value) : memory(value) {}
        void mapped(std::uint32_t, std::uint64_t) override {}
        void cleared(std::uint32_t, std::uint64_t) override {}
        void written(std::uint32_t, const std::uint8_t*, std::size_t) override {}
        void read(std::uint32_t address, const std::uint8_t*, unsigned size) override {
            require(size == 4 && address == first + 4 * reads, "Frame read callback order changed");
            if (++reads == 2) throw std::runtime_error("Frame read fault");
            memory.write<4>(address, 0xfedcba98);
        }
    } observer(memory);
    std::vector<std::pair<std::uint32_t, unsigned>> trace;
    guest::Frame frame(c, 0x10100000, 0x40, {.first_gpr = 29});
    c.set({{29, 1}, {30, 2}, {31, 3}});
    memory.date_observer = &observer;
    memory.read_trace = &trace;
    bool faulted = false;
    try {
        frame.leave();
    } catch (const std::runtime_error& error) {
        faulted = std::string_view(error.what()) == "Frame read fault";
    }
    memory.date_observer = nullptr;
    memory.read_trace = nullptr;
    require(faulted && trace == std::vector<std::pair<std::uint32_t, unsigned>>{{first, 4}, {first + 4, 4}} &&
                c.r(29) == 0xfedcba98 && c.r(30) == 2 && c.r(31) == 3 && c.sp() == caller - 0x40,
            "Frame observer mutation or partial fault effects changed");
}

// The prologue's saves: the bulk copy leaves the scalar stores' bytes, and an
// observer or an uncertified save area keeps the scalar order and faults.
void frame_save_checks() {
    constexpr std::uint32_t base = 0x38000000, caller = base + 0x100;
    constexpr unsigned first_gpr = 27, first_fpr = 29;
    constexpr std::uint32_t fpr_area = caller - 3 * 8, gpr_area = fpr_area - 5 * 4;
    const auto prepare = [](State& state) {
        guest::Cpu c(state);
        c.set(1, caller);
        for (unsigned n = first_gpr; n < 32; ++n) c.set(n, 0x01020304u * n);
        for (unsigned n = first_fpr; n < 32; ++n) c.set_f(n, -1.0 / n);
        for (unsigned field = 0; field < 8; ++field) c.set_cr(field, std::uint8_t(field + 3) & 0xf);
        c.set_lr(0x10203040);
    };
    const guest::Saves saves{.first_gpr = first_gpr, .first_fpr = first_fpr, .cr = true};
    std::vector<std::uint8_t> manual(0x200, 0);
    const auto put = [&](std::uint32_t at, std::uint64_t value, unsigned size) {
        for (unsigned i = 0; i < size; ++i) manual[at - base + i] = std::uint8_t(value >> (8 * (size - 1 - i)));
    };
    for (unsigned n = first_fpr; n < 32; ++n)
        put(fpr_area + (n - first_fpr) * 8, std::bit_cast<std::uint64_t>(-1.0 / n), 8);
    for (unsigned n = first_gpr; n < 32; ++n) put(gpr_area + (n - first_gpr) * 4, 0x01020304u * n, 4);
    put(caller + 4, 0x3456789a, 4);
    put(caller + 8, 0x10203040, 4);
    put(caller - 0x60, caller, 4);
    std::vector<std::pair<std::uint32_t, std::size_t>> order;
    for (unsigned i = 0; i < 3; ++i) order.emplace_back(fpr_area + i * 8, 8);
    for (unsigned i = 0; i < 5; ++i) order.emplace_back(gpr_area + i * 4, 4);
    order.insert(order.end(), {{caller + 4, 4}, {caller + 8, 4}, {caller - 0x60, 4}});

    // observed: 0 none, 1 an interval outside the save area, 2 one covering
    // part of it, 3 Date diagnostics only. Bulk copies run only for 0 and 1.
    for (unsigned observed = 0; observed < 4; ++observed) {
        auto state = std::make_unique<State>();
        auto& memory = state->memory;
        memory.map(base, 0x200);
        prepare(*state);
        WriteObserver observer;
        if (observed == 1) observer.interval(base + 0x180, base + 0x190);
        if (observed == 2) observer.interval(gpr_area + 8, gpr_area + 9);
        if (observed == 1 || observed == 2) memory.observer = &observer;
        if (observed == 3) memory.date_observer = &observer;
        const bool bulk = GuestRegisterFrame::writable_span(memory, fpr_area, 24) &&
                          GuestRegisterFrame::writable_span(memory, gpr_area, 20);
        require(bulk == (observed < 2), "Frame save path choice changed");
        guest::Cpu c(*state);
        guest::Frame frame(c, 0x10100000, 0x60, saves);
        memory.observer = memory.date_observer = nullptr;
        require(memory.copy_out(base, 0x200) == manual && c.sp() == caller - 0x60,
                "Frame saves changed the prologue's stack bytes or stack pointer");
        const auto expected_writes =
            observed == 0 || observed == 1 ? decltype(order){}
            : observed == 2 ? decltype(order){{gpr_area + 8, 4}} : order;
        require(observer.writes == expected_writes, "Frame saves skipped an interested observer's callbacks or order");
    }
    // The epilogue: f29-f31, r27-r31, cr2-cr4 and LR come back from the
    // stack. Without read diagnostics (even with a write observer) the spans
    // are copied; with them, the scalar reads keep their order.
    for (unsigned observed = 0; observed < 3; ++observed) {
        auto state = std::make_unique<State>();
        auto& memory = state->memory;
        memory.map(base, 0x200);
        prepare(*state);
        guest::Cpu c(*state);
        guest::Frame frame(c, 0x10100000, 0x60, saves);
        for (unsigned n = first_gpr; n < 32; ++n) c.set(n, 0);
        for (unsigned n = first_fpr; n < 32; ++n) c.set_f(n, 0);
        c.set_lr(0);
        WriteObserver writes;
        std::vector<std::pair<std::uint32_t, unsigned>> trace;
        if (observed == 1) memory.observer = &writes;
        if (observed == 2) memory.read_trace = &trace;
        require((GuestRegisterFrame::readable_span(memory, fpr_area, 24) != nullptr) == (observed < 2),
                "Frame restore path choice changed");
        frame.leave();
        memory.observer = nullptr;
        memory.read_trace = nullptr;
        bool restored = c.sp() == caller && c.lr() == 0x10203040 && c.r(0) == 0x10203040 && c.cr(3) == 6;
        for (unsigned n = first_gpr; n < 32; ++n) restored = restored && c.r(n) == 0x01020304u * n;
        for (unsigned n = first_fpr; n < 32; ++n) restored = restored && c.f(n) == -1.0 / n;
        std::vector<std::pair<std::uint32_t, unsigned>> reads;
        if (observed == 2) {
            for (unsigned i = 0; i < 5; ++i) reads.emplace_back(gpr_area + i * 4, 4);
            for (unsigned i = 0; i < 3; ++i) reads.emplace_back(fpr_area + i * 8, 8);
            reads.insert(reads.end(), {{caller + 4, 4}, {caller + 8, 4}});
        }
        require(restored && writes.writes.empty() && trace == reads,
                "Frame restore changed registers or the read diagnostics' order");
    }
    // A hole in either save area: the stores before it are kept, then the
    // fault; a faulting FPR area stores no GPRs.
    for (const bool gpr_hole : {true, false}) {
        auto state = std::make_unique<State>();
        auto& memory = state->memory;
        if (gpr_hole) {
            memory.map(base, gpr_area + 12 - base);  // GPRs 30-31 unmapped
            memory.map(fpr_area, 0x100);
        } else {
            memory.map(base, fpr_area + 16 - base);  // f31 unmapped
            memory.map(caller, 0x100);
        }
        prepare(*state);
        guest::Cpu c(*state);
        bool faulted = false;
        try {
            guest::Frame frame(c, 0x10100000, 0x60, saves);
        } catch (const std::runtime_error& error) {
            faulted = std::string_view(error.what()).starts_with("Unmapped data access at ");
        }
        bool stores = true;
        if (gpr_hole) {
            stores = memory.read<4>(gpr_area + 8) == 0x01020304u * 29 &&
                     memory.read<8>(fpr_area + 16) == std::bit_cast<std::uint64_t>(-1.0 / 31);
        } else {
            stores = memory.read<8>(fpr_area + 8) == std::bit_cast<std::uint64_t>(-1.0 / 30);
            for (unsigned i = 0; i < 5; ++i) stores = stores && memory.read<4>(gpr_area + i * 4) == 0;
        }
        require(faulted && stores && c.sp() == caller, "An uncertified frame save area changed the stores before its fault");
    }
}

void register_frame_checks() {
    constexpr unsigned first = 13;
    constexpr unsigned size = (32 - first) * 4;
    constexpr std::uint32_t base = 0x37ffffd0, high = std::uint32_t(0u - size);
    State state;
    auto& memory = state.memory;
    memory.map(base - 1, size + 2);
    memory.map(high, size);
    memory.map(0, size);
    memory.write<1>(base - 1, 0x47);
    memory.write<1>(base + size, 0x91);
    for (auto address : {base, high}) {
        for (unsigned n = first; n < 32; ++n) state.wr<4>(n * 4, 0x0102fcfdu + n * 0x1020304u);
        const auto expected = state.registers;
        require(GuestRegisterFrame::try_transfer<first, false>(state, address), "Mapped frame spill declined");
        for (unsigned n = first; n < 32; ++n) {
            require(memory.read<4>(address + (n - first) * 4) == state.r<4>(n * 4), "Frame bytes differ");
            state.wr<4>(n * 4, 0);
        }
        require(GuestRegisterFrame::try_transfer<first, true>(state, address), "Mapped frame reload declined");
        require(std::equal(expected.begin(), expected.begin() + 128, state.registers.begin()), "Frame registers differ");
        require(state.r<4>(2432) == std::uint32_t(address + size), "Frame scratch address differs");
    }
    require(memory.read<1>(base - 1) == 0x47 && memory.read<1>(base + size) == 0x91, "Frame spill crossed its span");
    const auto registers = state.registers;
    constexpr std::uint32_t hole = 0x38000200;
    memory.map(hole, 4);
    memory.map(hole + 8, size - 8);
    require(!GuestRegisterFrame::try_transfer<first, false>(state, hole) &&
            !GuestRegisterFrame::try_transfer<first, true>(state, hole), "Frame transfer crossed an unmapped word");
    require(!GuestRegisterFrame::try_transfer<first, false>(state, high + 4) &&
            !GuestRegisterFrame::try_transfer<first, true>(state, high + 4), "Wrapping frame transfer did not fall back");
    require(state.registers == registers && memory.read<4>(hole) == 0, "Declined frame transfer changed state");

    WriteObserver writes;
    memory.observer = &writes;
    require(!GuestRegisterFrame::try_transfer<first, false>(state, base) && writes.calls == 0, "Observed frame spill did not fall back");
    writes.interval(base + size - 1, base + size);
    require(!GuestRegisterFrame::try_transfer<first, false>(state, base) && writes.calls == 0, "Overlap with last spill byte did not fall back");
    writes.interval(base + size, base + size + 1);
    require(GuestRegisterFrame::try_transfer<first, false>(state, base) && writes.calls == 0, "Disjoint surface observer blocked frame spill");
    memory.observer = nullptr;
    std::vector<std::pair<std::uint32_t, unsigned>> trace;
    memory.read_trace = &trace;
    require(!GuestRegisterFrame::try_transfer<first, true>(state, base) && trace.empty(), "Traced frame reload did not fall back");
    memory.read_trace = nullptr;
    ReadObserver reads(memory);
    memory.date_observer = &reads;
    require(!GuestRegisterFrame::try_transfer<first, false>(state, base) &&
            !GuestRegisterFrame::try_transfer<first, true>(state, base), "Date-observed frame transfer did not fall back");
    memory.date_observer = nullptr;
    std::cout << "Register frame bytes, endpoints, holes, wrap and diagnostic fallbacks passed\n";
}

void frame_observation_checks() {
    constexpr std::uint32_t stack = 0x70000000, depth = 0x80;
    Memory memory;
    const auto observed = [&] { return guest::stack_frame_writes_observed(memory, stack, depth); };
    require(!observed(), "Unobserved stack frame blocked the direct route");
    WriteObserver writes;
    memory.observer = &writes;
    require(observed(), "Unrestricted observer missed stack frame");
    writes.interval(stack + 12, stack + 16);
    require(!observed(), "Disjoint write above the saved link blocked the direct route");
    writes.interval(stack + 11, stack + 12);
    require(observed(), "Observer missed the final saved-link byte");
    writes.interval(stack - depth - 1, stack - depth);
    require(!observed(), "Disjoint write below the back chain blocked the direct route");
    writes.interval(stack - depth, stack - depth + 1);
    require(observed(), "Observer missed the nested back chain");
    require(guest::stack_frame_writes_observed(memory, depth - 1, depth) &&
            guest::stack_frame_writes_observed(memory, UINT32_MAX - 10, depth), "Wrapped stack writes bypassed observer routing");
    require(!guest::stack_frame_writes_observed(memory, UINT32_MAX - 11, depth), "Nonwrapping final link byte rejected");
}

// Hardware bounds: mapped accesses work as in exact mode; an ExactBounds
// region and leave_hardware_bounds bring back the exception; a stray access
// runs the reporter (with exact checks restored) and exits with 70, including
// addresses past 4 GiB, while faults elsewhere keep their own disposition.
// Hardware-mode reads have no check left; a discarded value would be elided.
volatile std::uint64_t sink = 0;
// The reservation offset the child's stray access must report.
std::uint64_t expected_fault = 0;
int hardware_child(void (*body)(Memory&), std::uint64_t expected = 0) {
    std::fflush(nullptr);
    expected_fault = expected;
    const auto child = fork();
    require(child >= 0, "Cannot fork a hardware bounds child");
    if (!child) {
        try {
            // The disposition a fault outside the guest space must reach.
            struct sigaction previous{};
            previous.sa_handler = [](int) { std::_Exit(73); };
            sigemptyset(&previous.sa_mask);
            sigaction(SIGSEGV, &previous, nullptr);
            sigaction(SIGBUS, &previous, nullptr);
            Memory memory;
            memory.map(0x39000000, 0x100);
            set_hardware_fault_reporter([](std::uint64_t address, const char* message, void* context) {
                auto& memory = *static_cast<Memory*>(context);
                // The reporter runs with exact checks: a stray read throws.
                bool thrown = false;
                try { (void)memory.read<4>(0x39000100); } catch (const std::runtime_error&) { thrown = true; }
                char hex[32];
                std::snprintf(hex, sizeof hex, expected_fault >> 32 ? "0x%llx" : "0x%08llx",
                              static_cast<unsigned long long>(expected_fault));
                const std::string text(message);
                if (thrown && memory.exact_bounds() && address == expected_fault &&
                    text.starts_with(std::string("Unmapped data access at ") + hex) &&
                    text.find("host pc 0x") != std::string::npos) std::_Exit(71);
                std::fprintf(stderr, "reporter: %s (expected 0x%llx)\n", message,
                             static_cast<unsigned long long>(expected_fault));
            }, &memory);
            memory.use_hardware_bounds();
            body(memory);
        } catch (...) { std::_Exit(2); }
        std::_Exit(0);
    }
    int status = 0;
    require(waitpid(child, &status, 0) == child, "Cannot wait for the hardware bounds child");
    if (WIFSIGNALED(status)) return -WTERMSIG(status);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1000;
}
void hardware_bounds_checks() {
    {
        Memory memory;
        memory.map(0x39000000, 0x100);
        require(memory.exact_bounds(), "Memory does not start with exact bounds");
        memory.use_hardware_bounds();
        require(!memory.exact_bounds(), "Hardware bounds did not take effect");
        memory.write<4>(0x390000fc, 0x11223344);
        memory.write<2>(0x39000010, 0xabcd);
        require(memory.read<4>(0x390000fc) == 0x11223344 && memory.read<2>(0x39000010) == 0xabcd,
                "Hardware bounds changed mapped accesses");
        bool thrown = false;
        {
            const Memory::ExactBounds exact(memory);
            require(memory.exact_bounds(), "ExactBounds did not restore exact checks");
            try { (void)memory.read<4>(0x390000fe); }
            catch (const std::runtime_error& error) {
                thrown = std::string(error.what()) == "Unmapped data access at 0x390000fe";
            }
        }
        require(thrown && !memory.exact_bounds(), "ExactBounds region lost the exception or the mode");
        // Within the last host page a stray access is not trapped (documented).
        require(memory.read<4>(0x39000100) == 0, "Host-page slack of a mapping is not zero");
        bool second = false;
        try { Memory other; other.use_hardware_bounds(); } catch (const std::runtime_error&) { second = true; }
        require(second, "Two memories used hardware bounds at once");
        memory.leave_hardware_bounds();
        thrown = false;
        try { memory.write<4>(0x39000100, 1); } catch (const std::runtime_error&) { thrown = true; }
        require(thrown && memory.exact_bounds(), "Leaving hardware bounds lost the exception");
    }
    require(hardware_child([](Memory& memory) { sink = memory.read<4>(0x39100000); }, 0x39100000) == 71,
            "A stray hardware read did not reach the reporter");
    require(hardware_child([](Memory& memory) { memory.write<4>(0x38ff0000, 1); }, 0x38ff0000) == 71,
            "A stray hardware word store did not reach the reporter");
    require(hardware_child([](Memory& memory) { memory.write<8>(0xfffffffcu, 1); }, 0xfffffffc) == 71,
            "A store across the 4 GiB end did not reach the reporter");
    require(hardware_child([](Memory& memory) { sink = memory.read<1>(UINT64_C(0x1ffff0000)); }, UINT64_C(0x1ffff0000)) == 71,
            "An address past 4 GiB escaped the reservation");
    require(hardware_child([](Memory& memory) { memory.write<4>(0x39003ffe, 1); }, 0x39004000) == 71,
            "A word crossing into an unmapped host page did not report that page");
    require(hardware_child([](Memory& memory) {
                const Memory::ExactBounds exact(memory);
                try { (void)memory.read<4>(0x39100000); } catch (const std::runtime_error&) { std::_Exit(72); }
            }) == 72, "An exact region in hardware mode did not throw");
    const auto foreign = hardware_child([](Memory&) {
        volatile int* null = nullptr;
        (void)*null;
    });
    require(foreign == 73, "A host fault outside the guest space did not reach its previous handler");
}

// A frame's destructor runs the epilogue on a normal exit and leaves the guest
// state alone while an exception (a guest context transfer, a fault) unwinds
// it, telling the two apart by the thread's uncaught-exception count: read in
// place once the process has proved the field tracks std::uncaught_exceptions()
// (guest::detail::uncaught_exceptions_counter), otherwise asked of the runtime.
void frame_scenarios(const char* mode) {
    const auto fail = [mode](const char* what) { return std::string(what) + " (" + mode + ")"; };
    const auto check = [&](bool condition, const char* what) { if (!condition) throw std::runtime_error(fail(what)); };
    const auto count = [] { return int(guest::detail::uncaught_exceptions(guest::detail::uncaught_exceptions_counter())); };
    check(count() == std::uncaught_exceptions() && count() == 0, "Uncaught exception count differs outside unwinding");
    struct Probe {
        int depth;
        std::vector<std::pair<int, int>>* seen;
        ~Probe() {
            const auto read = [] { return int(guest::detail::uncaught_exceptions(guest::detail::uncaught_exceptions_counter())); };
            seen->emplace_back(read(), std::uncaught_exceptions());
            if (depth == 0) return;
            try {
                Probe inner{depth - 1, seen};
                throw 2;
            } catch (int) {}
            seen->emplace_back(read(), std::uncaught_exceptions());
        }
    };
    std::vector<std::pair<int, int>> seen;
    try {
        Probe probe{1, &seen};
        throw 1;
    } catch (int) {}
    check(seen == std::vector<std::pair<int, int>>{{1, 1}, {2, 2}, {1, 1}}, "Uncaught exception count differs while unwinding");
    int other_thread = -1, other_thread_std = -2;
    std::thread([&] {
        try {
            struct Seen { int* mine; int* standard; ~Seen() {
                *mine = int(guest::detail::uncaught_exceptions(guest::detail::uncaught_exceptions_counter()));
                *standard = std::uncaught_exceptions(); } } seen{&other_thread, &other_thread_std};
            throw 3;
        } catch (int) {}
    }).join();
    check(other_thread == 1 && other_thread_std == 1, "Uncaught exception count differs on a new thread");
    check(count() == 0, "Another thread's exception reached this thread's count");

    auto state = std::make_unique<State>();
    auto& memory = state->memory;
    guest::Cpu c(*state);
    constexpr std::uint32_t caller = 0x37100100, size = 0x40;
    memory.map(caller - 0x100, 0x200);
    const auto prepare = [&] {
        c.set({{1, caller}, {29, 0x12345678}, {30, 0x90abcdef}, {31, 0xdeadbeef}});
        c.set_lr(0x56781234);
    };
    const auto clobber = [&] { c.set({{29, 1}, {30, 2}, {31, 3}}); c.set_lr(0x11112222); };
    const auto left = [&] {
        return c.sp() == caller && c.r(29) == 0x12345678 && c.r(30) == 0x90abcdef && c.r(31) == 0xdeadbeef && c.lr() == 0x56781234;
    };
    const auto abandoned = [&] {
        return c.sp() == caller - size && c.r(29) == 1 && c.r(30) == 2 && c.r(31) == 3 && c.lr() == 0x11112222;
    };
    const guest::Saves saves{.first_gpr = 29};
    prepare();
    { guest::Frame frame(c, 0x10100000, size, saves); clobber(); }
    check(left(), "A frame's normal exit did not run its epilogue");
    // Negative control: the two outcomes the checks below tell apart differ.
    check(!abandoned(), "Unwound and returned frames leave the same state");
    prepare();
    try { guest::Frame frame(c, 0x10100000, size, saves); clobber(); throw std::runtime_error("fault"); }
    catch (const std::runtime_error&) {}
    check(abandoned(), "A fault unwinding a frame ran its epilogue");
    prepare();
    try { guest::Frame frame(c, 0x10100000, size, saves); clobber(); throw GuestContextTransfer{state.get(), nullptr}; }
    catch (const GuestContextTransfer&) {}
    check(abandoned(), "A guest context transfer unwinding a frame ran its epilogue");
    // Rethrown exceptions: through `catch (...) { throw; }` inside the frame,
    // a frame opened in a handler that rethrows, one that returns there, and
    // std::rethrow_exception.
    prepare();
    try {
        guest::Frame frame(c, 0x10100000, size, saves); clobber();
        try { throw 6; } catch (...) { throw; }
    } catch (int) {}
    check(abandoned(), "A rethrow from a handler inside the frame ran its epilogue");
    bool handler_returned = false;
    try {
        try { throw 7; } catch (...) {
            prepare();
            { guest::Frame frame(c, 0x10100000, size, saves); clobber(); }
            handler_returned = left();
            prepare();
            guest::Frame frame(c, 0x10100000, size, saves); clobber();
            throw;
        }
    } catch (int) {}
    check(handler_returned, "A frame returning inside a handler did not run its epilogue");
    check(abandoned(), "A frame unwound by a handler's rethrow ran its epilogue");
    std::exception_ptr saved;
    try { throw 8; } catch (...) { saved = std::current_exception(); }
    prepare();
    try { guest::Frame frame(c, 0x10100000, size, saves); clobber(); std::rethrow_exception(saved); }
    catch (int) {}
    check(abandoned(), "A frame unwound by std::rethrow_exception ran its epilogue");
    // Frames opened by a destructor that runs while another exception unwinds.
    struct DuringUnwinding {
        std::function<void()> body;
        ~DuringUnwinding() { body(); }
    };
    bool normal = false, nested = false;
    try {
        DuringUnwinding during{[&] {
            prepare();
            { guest::Frame frame(c, 0x10100000, size, saves); clobber(); }
            normal = left();
            prepare();
            try { guest::Frame frame(c, 0x10100000, size, saves); clobber(); throw 4; } catch (int) {}
            nested = abandoned();
        }};
        throw 5;
    } catch (int) {}
    check(normal, "A frame returning during another exception's unwinding did not run its epilogue");
    check(nested, "A frame unwound during another exception's unwinding ran its epilogue");
}
bool never_tracks() noexcept { return false; }
void frame_unwinding_checks() {
    namespace d = guest::detail;
    // The self-check accepts the field and rejects a reader that does not
    // follow the count (negative control); it costs one throw and catch.
    const auto* field = d::uncaught_exceptions_field();
    const auto started = std::chrono::steady_clock::now();
    const bool tracks = d::uncaught_count_tracks([field] { return *field; });
    const auto check_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - started).count();
    require(tracks, "The uncaught-exception field does not track std::uncaught_exceptions()");
    require(!d::uncaught_count_tracks([] { return 0u; }) &&
                !d::uncaught_count_tracks([field] { return *field + 1; }),
            "The uncaught-exception self-check accepted a reader that does not track the count");
    frame_scenarios("in place");
    require(d::uncaught_count_mode.load() == d::UncaughtCount::in_place && d::uncaught_exception_count == field,
            "The process did not settle on the in-place count");
    // The fallback: a process whose check fails asks std::uncaught_exceptions()
    // in every frame (the stderr line is printed once).
    d::uncaught_count_mode.store(d::UncaughtCount::unchecked);
    d::uncaught_count_check = never_tracks;
    d::uncaught_exception_count = nullptr;
    require(d::uncaught_exceptions_counter() == nullptr && d::uncaught_count_mode.load() == d::UncaughtCount::standard,
            "A failed self-check did not fall back to std::uncaught_exceptions()");
    frame_scenarios("std::uncaught_exceptions fallback");
    require(d::uncaught_exception_count == nullptr, "The fallback cached an in-place count");
    d::uncaught_count_check = d::uncaught_exceptions_field_tracks;
    d::uncaught_count_mode.store(d::UncaughtCount::in_place);
    std::cout << "Frame unwinding: in-place count and fallback, rethrows and handlers passed; self-check " << check_ns << " ns\n";
}

// The inline prologue against the previous one (HEAD's scalar stores, in its
// order) for every save layout the code base uses: none, GPRs only (r31,
// r29, r14), GPRs and FPRs, explicit GPR offset, explicit GPR and FPR
// offsets, CR, no LR. With an unrestricted write observer (the scalar path)
// the writes, their bytes and order match; without one (the bulk path) the
// memory and registers do. frame_save_checks covers GPR+FPR+CR with partial
// observers and holes.
struct RecordingObserver final : MemoryObserver {
    std::vector<std::pair<std::uint32_t, std::vector<std::uint8_t>>> writes;
    void mapped(std::uint32_t, std::uint64_t) override {}
    void cleared(std::uint32_t, std::uint64_t) override {}
    void written(std::uint32_t address, const std::uint8_t* bytes, std::size_t size) override {
        writes.emplace_back(address, std::vector<std::uint8_t>(bytes, bytes + size));
    }
};
void previous_prologue(guest::Cpu& c, std::uint32_t size, guest::Saves s) {
    const auto fprs = std::int32_t(32 - s.first_fpr);
    if (s.first_fpr < 32 && !s.fpr_offset) s.fpr_offset = -fprs * 8;
    if (s.first_gpr < 32 && !s.gpr_offset) s.gpr_offset = -std::int32_t(32 - s.first_gpr) * 4 - fprs * 8;
    const auto caller = c.sp();
    for (unsigned n = s.first_fpr; n < 32; ++n)
        c.put64(caller + std::uint32_t(s.fpr_offset) + (n - s.first_fpr) * 8, c.s.r<8>(guest::reg::fpr(n)));
    for (unsigned n = s.first_gpr; n < 32; ++n)
        c.put32(caller + std::uint32_t(s.gpr_offset) + (n - s.first_gpr) * 4, c.r(n));
    if (s.cr) {
        std::uint32_t word = 0;
        for (unsigned field = 0; field < 8; ++field) word |= std::uint32_t(c.cr(field) & 0xf) << (28 - 4 * field);
        c.put32(caller + 4, word);
    }
    if (s.lr) c.put32(caller + 8, c.lr());
    c.put32(caller - size, caller);
    c.set(1, caller - size);
}
template <guest::Saves S> void compare_prologue(std::uint32_t size) {
    constexpr std::uint32_t base = 0x39000000, caller = base + 0x300;
    for (const bool observed : {true, false}) {
        std::array<std::unique_ptr<State>, 2> states{std::make_unique<State>(), std::make_unique<State>()};
        std::array<RecordingObserver, 2> observers;
        for (unsigned side = 0; side < 2; ++side) {
            auto& state = *states[side];
            state.memory.map(base, 0x400);
            state.memory.copy_in(base, std::vector<std::uint8_t>(0x400, 0xa5));
            guest::Cpu c(state);
            c.set(1, caller);
            for (unsigned n = 0; n < 32; ++n) { if (n != 1) c.set(n, 0x0101 * n + 0x1000000 * (n + 3)); c.set_f(n, 1.0 / (n + 2)); }
            for (unsigned field = 0; field < 8; ++field) c.set_cr(field, std::uint8_t(field * 5 + 1) & 0xf);
            c.set_lr(0x10a0b0c0);
            if (observed) state.memory.observer = &observers[side];
            if (side == 0) previous_prologue(c, size, S);
            else {
                guest::Frame frame(c, 0x10100000, size, S);
                state.memory.observer = nullptr;
                require(state.registers == states[0]->registers && state.memory.copy_out(base, 0x400) == states[0]->memory.copy_out(base, 0x400),
                        "The inline prologue left other stack bytes or registers than the previous one");
                frame.leave();
            }
            state.memory.observer = nullptr;
        }
        require(observers[0].writes == observers[1].writes && (observed == !observers[0].writes.empty()),
                "The inline prologue's observed writes or their order differ from the previous one");
    }
}
void prologue_shape_checks() {
    compare_prologue<guest::Saves{}>(0x40);
    compare_prologue<guest::Saves{.first_gpr = 31}>(0x50);
    compare_prologue<guest::Saves{.first_gpr = 29}>(0x60);
    compare_prologue<guest::Saves{.first_gpr = 14}>(0xa0);
    compare_prologue<guest::Saves{.first_gpr = 25, .first_fpr = 28}>(0xc0);
    compare_prologue<guest::Saves{.first_gpr = 26, .gpr_offset = -0x40, .first_fpr = 30}>(0x90);
    compare_prologue<guest::Saves{.first_gpr = 27, .gpr_offset = -0x58, .first_fpr = 29, .fpr_offset = -0x20}>(0xb0);
    compare_prologue<guest::Saves{.first_gpr = 24, .gpr_offset = -0x30, .first_fpr = 31}>(0x80);
    compare_prologue<guest::Saves{.first_gpr = 28, .cr = true}>(0x70);
    compare_prologue<guest::Saves{.first_gpr = 30, .lr = false}>(0x40);
    // A layout known only at run time (a few sites pass a variable).
    for (const unsigned first : {14u, 22u, 31u, 32u}) {
        constexpr std::uint32_t base = 0x39800000, caller = base + 0x200;
        std::array<std::unique_ptr<State>, 2> states{std::make_unique<State>(), std::make_unique<State>()};
        std::array<RecordingObserver, 2> observers;
        for (unsigned side = 0; side < 2; ++side) {
            auto& state = *states[side];
            state.memory.map(base, 0x300);
            guest::Cpu c(state);
            c.set(1, caller);
            for (unsigned n = 2; n < 32; ++n) c.set(n, 0x11111111u * (n % 15));
            c.set_lr(0x10b0c0d0);
            state.memory.observer = &observers[side];
            volatile unsigned runtime_first = first;
            const guest::Saves saves{.first_gpr = runtime_first};
            if (side == 0) previous_prologue(c, 0x80, saves);
            else { guest::Frame frame(c, 0x10100000, 0x80, saves); state.memory.observer = nullptr; frame.leave(); }
            state.memory.observer = nullptr;
        }
        require(observers[0].writes == observers[1].writes && states[0]->memory.copy_out(base, 0x300) == states[1]->memory.copy_out(base, 0x300),
                "A run-time save layout's prologue differs from the previous one");
    }
    // Negative control: the comparison sees order alone (CR and LR swapped).
    {
        std::array<RecordingObserver, 2> observers;
        for (unsigned side = 0; side < 2; ++side) {
            auto state = std::make_unique<State>();
            state->memory.map(0x39a00000, 0x200);
            guest::Cpu c(*state);
            c.set(1, 0x39a00100);
            c.set_cr(2, 4);
            c.set_lr(0x10c0d0e0);
            state->memory.observer = &observers[side];
            if (side == 0) previous_prologue(c, 0x40, {.first_gpr = 31, .cr = true});
            else {
                c.put32(0x39a00100 - 4, c.r(31));
                c.put32(0x39a00100 + 8, c.lr());
                c.put32(0x39a00100 + 4, std::uint32_t(c.cr(2)) << 20);
                c.put32(0x39a00100 - 0x40, 0x39a00100);
            }
            state->memory.observer = nullptr;
        }
        require(observers[0].writes != observers[1].writes, "The prologue comparison did not see a reordered store");
    }
    std::cout << "Inline prologue matches the previous one for 10 constant and 4 run-time save layouts, observed and bulk\n";
}

void checks() {
    read_notification_checks();
    frame_unwinding_checks();
    prologue_shape_checks();
    frame_restore_checks();
    interrupted_epilogue_checks();
    frame_save_checks();
    hardware_bounds_checks();
    write_notification_checks();
    word_write_order_checks();
    register_frame_checks();
    frame_observation_checks();
    constexpr std::uint32_t base = 0x32000000;
    constexpr std::size_t span = 2048;
    Memory memory;
    std::array<bool, span> mapped{};
    require(!accepts(memory, base, 0) && !accepts(memory, base, 1), "Empty memory accepted a read");
    unsigned cases = 2;
    std::mt19937 random(0x01022001);
    const auto verify = [&](unsigned offset, unsigned size) {
        bool expected = false;
        if (size == 0) {
            // Existing API permits empty operations at either endpoint.
            expected = (offset < span && mapped[offset]) || (offset && offset <= span && mapped[offset - 1]);
        } else if (offset < span && size <= span - offset) {
            expected = std::all_of(mapped.begin() + offset, mapped.begin() + offset + size, [](bool value) { return value; });
        }
        require(accepts(memory, base + offset, size) == expected, "Mapped-byte oracle and range check disagree");
        if (size == 1) require(accepts_scalar<1>(memory, base + offset) == expected, "Byte bounds disagree");
        if (size == 2) require(accepts_scalar<2>(memory, base + offset) == expected, "Word bounds disagree");
        if (size == 4) require(accepts_scalar<4>(memory, base + offset) == expected, "Long bounds disagree");
        if (size == 8) require(accepts_scalar<8>(memory, base + offset) == expected, "Double bounds disagree");
        ++cases;
    };
    // Map out of order, overlap, and join intervals while leaving holes inside
    // the same OS page. OS page permissions cannot substitute for byte bounds.
    for (unsigned round = 0; round < 24; ++round) {
        unsigned offset = random() % (span - 64), count = 1 + random() % 64;
        memory.map(base + offset, count);
        std::fill(mapped.begin() + offset, mapped.begin() + offset + count, true);
        for (unsigned sample = 0; sample < 128; ++sample)
            verify(random() % (span + 32), random() % 33);
        for (unsigned size : {0u, 1u, 2u, 4u, 8u, 16u, 32u}) {
            verify(offset, size);
            verify(offset + count, size);
            if (offset) verify(offset - 1, size);
        }
    }
    for (unsigned offset = 0; offset <= span; ++offset)
        for (unsigned size : {0u, 1u, 4u, 8u, 32u}) verify(offset, size);
    memory.map(base, span);
    memory.write<8>(base + span - 8, UINT64_C(0x0123456789abcdef));
    require(memory.read<8>(base + span - 8) == UINT64_C(0x0123456789abcdef), "Big-endian payload changed");
    require(accepts(memory, base + span - 8, 8) && !accepts(memory, base + span - 7, 8), "End boundary changed");
    Memory high;
    high.map(0xfffffff0, 16);
    high.write<8>(0xfffffff8, UINT64_C(0xfedcba9876543210));
    require(high.read<8>(0xfffffff8) == UINT64_C(0xfedcba9876543210), "Last 32-bit bytes inaccessible");
    for (auto address : {UINT64_C(0xfffffff9), UINT64_C(0x100000000), UINT64_C(0xfffffffffffffffc)})
        rejected_wide_read(high, address);
    require(!accepts(high, 0xfffffff0, std::size_t(-1)), "Wrapping span accepted");
    for (auto address : {UINT64_C(0x100000000), UINT64_C(0xfffffffffffffffc)})
        require(!accepts_scalar<8>(high, address), "Wide scalar access accepted");
    // Exercise certified prefixes, partial starts, exact ends, cross-page
    // accesses, disjoint intervals on one page, and subsequent merges.
    Memory pages;
    constexpr std::uint32_t page_base = 0x34000000;
    std::vector<bool> page_bytes(4 * 65536 + 32);
    for (auto [offset, count] : std::array<std::pair<unsigned, unsigned>, 7>{{
            {65536 + 3, 65536 + 17}, {0, 65536 - 3}, {3 * 65536, 19},
            {65536 - 3, 6}, {2 * 65536 + 20, 65536 - 20},
            {3 * 65536 + 23, 65536 + 9}, {3 * 65536 + 19, 4}}}) {
        pages.map(page_base + offset, count);
        std::fill(page_bytes.begin() + offset, page_bytes.begin() + offset + count, true);
        const auto verify_scalar = [&]<unsigned N>(unsigned at) {
            bool expected = at + N <= page_bytes.size() &&
                std::all_of(page_bytes.begin() + at, page_bytes.begin() + at + N, [](bool b) { return b; });
            require(accepts_scalar<N>(pages, page_base + at) == expected, "Page boundary byte oracle disagrees");
            ++cases;
        };
        for (unsigned boundary : {0u, offset, offset + count, 65536u, 2 * 65536u, 3 * 65536u, 4 * 65536u}) {
            for (unsigned at = boundary > 8 ? boundary - 8 : 0; at <= boundary + 8; ++at) {
                verify_scalar.template operator()<1>(at);
                verify_scalar.template operator()<2>(at);
                verify_scalar.template operator()<4>(at);
                verify_scalar.template operator()<8>(at);
            }
        }
    }
    // The game's layout: code ends and data starts 12 bytes later in one
    // 64 KiB block; both sides and the gap keep exact bounds.
    {
        Memory layout;
        layout.map(0x10000000, 0x8b3a84);
        layout.map(0x108b3a90, 0x34be84);
        for (std::uint32_t address = 0x108b3a78; address <= 0x108b3a98; ++address) {
            const bool code = address + 4 <= 0x108b3a84, data = address >= 0x108b3a90;
            require(accepts_scalar<4>(layout, address) == (code || data), "Code/data block bounds");
            require(accepts_scalar<1>(layout, address) == (address < 0x108b3a84 || address >= 0x108b3a90), "Gap byte bounds");
            ++cases;
        }
        require(accepts_scalar<4>(layout, 0x108bfffc) && accepts_scalar<8>(layout, 0x108bfff8), "Data to the block end");
        require(!accepts_scalar<4>(layout, 0x10bff912) && accepts_scalar<4>(layout, 0x10bff910), "Data end");
    }
    high.map(0xffff0000, 65536);
    require(accepts_scalar<8>(high, 0xfffffff8), "Indexed top boundary inaccessible");
    require(!accepts_scalar<8>(high, 0xfffffff9), "Indexed top boundary overflow accepted");
    bool invalid_map = false;
    try { high.map(16, UINT64_MAX); }
    catch (const std::runtime_error& error) { invalid_map = std::string(error.what()) == "Invalid data mapping"; }
    require(invalid_map, "Wrapping map accepted");
    State state;
    state.budget = 1;
    state.step(0x10000000);
    require(state.executed == 1 && state.pc == 0x10000000, "Successful instruction accounting changed");
    bool exhausted = false;
    try { state.step(0x10000004); }
    catch (const std::runtime_error& error) { exhausted = std::string(error.what()) == "Native instruction budget exhausted"; }
    require(exhausted && state.executed == 2 && state.pc == 0x10000004, "Budget failure state changed");
    std::cout << cases << " mapped-byte oracle cases plus payload and 32-bit boundary checks passed\n";
}
void benchmark() {
    Memory memory;
    // Mapping shapes captured from the original saved-game load. Access mixes
    // are deliberately synthetic; they are not a full-game timing claim.
    const std::array<std::pair<std::uint32_t, unsigned>, 6> ranges{{
        {0x10000000, 9124484}, {0x108b3a90, 3424132}, {0x10bf7a20, 1036},
        {0x20000000, 35140288}, {0x60000000, 2072}, {0x70000000, 1048576}}};
    for (auto [start, size] : ranges) memory.map(start, size);
    std::mt19937 random(102);
    std::uint64_t checksum = 0;
    for (const auto& mix : std::array<std::vector<unsigned>, 6>{{
            {0}, {1}, {3}, {5}, {0, 1, 3, 5}, {0, 1, 3, 3, 3, 3, 5, 5}}}) {
        std::vector<std::uint32_t> addresses;
        for (unsigned i = 0; i < 4096; ++i) {
            const auto [start, size] = ranges[mix[i % mix.size()]];
            const auto address = start + (random() % ((size - 8) / 8)) * 8;
            addresses.push_back(address);
            memory.write<8>(address, i);
        }
        std::vector<double> samples;
        for (unsigned repeat = 0; repeat < 9; ++repeat) {
            const auto start = std::chrono::steady_clock::now();
            for (unsigned round = 0; round < 512; ++round)
                for (auto address : addresses) checksum += memory.read<8>(address);
            samples.push_back(std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - start).count() / (512 * addresses.size()));
        }
        std::sort(samples.begin(), samples.end());
        std::cout << "mix=";
        for (auto index : mix) std::cout << index;
        std::cout << " median_ns_per_read=" << samples[4] << " checksum=" << checksum << '\n';
    }
}
}
int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--benchmark") benchmark();
        else if (argc == 1) checks();
        else throw std::runtime_error("Usage: cm-memory-checks [--benchmark]");
        return 0;
    } catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
