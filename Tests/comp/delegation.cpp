// COMP's competition updates can forward through the very same
// virtual entry. Check the whole stack, including interrupted calls.
#include "comp_adapter.hpp"
#include "guest_abi.hpp"
#include "guest_frame_observation.hpp"
#include "support/isolated_oracle.hpp"
#include "routine_check.hpp"

namespace {
using namespace cm::checks::isolated;
struct Method {
    Word entry, back, slot, frame;
};
constexpr Method club{0x10451f80, 0x10451fd8, 0x70, 0x50}, rules{0x104530f0, 0x10453144, 0x84, 0x40};
constexpr Word lookup = 0x10459b50, glue = 0x10781320, match = fixture + 0x600, packed = match + 0x4e;
constexpr Word object = fixture, table = fixture + 0x200, record = fixture + 0x300, vtable = fixture + 0x400,
               descriptor = fixture + 0x500, row = fixture + 0x700, other_toc = toc + 0x20000;
constexpr Word invalid = fixture + 0x10000;

enum class Path {
    row,
    delegate,
    redirect,
    cycle,
    bad_descriptor,
    bad_row,
    transfer,
    reject,
    no_table,
    no_object,
    live,
    missing_row_owner,
    broken_record,
    missing_slot,
    split_toc
};
struct Scenario {
    Path path;
    Word forwards;
    Word depth = 0x2000;
    bool original_descriptor = false;
    Method method = club;

    bool packs() const { return method.entry == rules.entry; }
};

auto input(Scenario plan) {
    auto s = std::make_unique<State>();
    s->pc = plan.method.entry;
    s->budget = 2000000;
    s->unique.fill(0x62);
    s->registers.fill(0xb3);
    s->memory.map(fixture, 0x800);
    s->memory.map(stack - plan.depth, plan.depth + 0x20);
    guest::Cpu c(*s);
    for (Word slot : {toc - 0x7b5c, other_toc - 0x7b5c}) {
        s->memory.map(slot, 4);
        c.put32(slot, table);
    }
    for (unsigned i = 0; i < 32; ++i) c.set(i, 0x54100000u + 0x12457u * i);
    c.set({{1, stack}, {2, toc}, {3, object}, {6, 0x141}, {7, 0x25a}, {8, 0x38f}});
    if (plan.packs()) c.set(4, match);
    c.set_lr(return_sentinel);
    c.put32(object, vtable);
    c.put32(object + 4, plan.path == Path::broken_record ? invalid : record);
    c.put32(object + 8, fixture + 0x660);
    c.put8(object + 0x44, plan.path == Path::row || plan.path == Path::live ? 0xff : 0);
    c.put8(object + 0x46, 0x85);
    c.put8(object + 0x47, 0xfb);
    c.put8(packed, 0x93);
    c.put32(table, plan.path == Path::no_table ? 0 : table + 0x40);
    c.put32(record, 2);
    c.put32(table + 0x48, plan.path == Path::no_object ? 0 : (plan.path == Path::missing_row_owner ? invalid : object));
    if (plan.path == Path::missing_slot) c.put32(object, invalid);
    c.put32(vtable + plan.method.slot, plan.path == Path::bad_descriptor
                                           ? invalid
                                           : (plan.path == Path::split_toc ? fixture + 0x7fc : descriptor));
    c.put32(fixture + 0x7fc, plan.method.entry);
    c.put32(descriptor, plan.path == Path::redirect ? 0x104a14f0 : plan.method.entry);
    c.put32(descriptor + 4, other_toc);
    s->import_descriptor_original = plan.original_descriptor;
    return s;
}

struct Run {
    Scenario plan;
    std::unique_ptr<State> state;
    Effects effects;
    std::string error;
    std::vector<std::pair<Word, decltype(State::registers)>> calls;
    GuestDispatchScope* ancestor = nullptr;
    unsigned forwards = 0, native_calls = 0;
    static inline Run* active;

    bool service(State& s) {
        guest::Cpu c(s);
        if (s.pc != plan.method.entry && s.pc != lookup && s.pc != glue) return false;
        calls.emplace_back(s.pc, s.registers);
        if (s.pc == glue) {
            require(c.lr() == plan.method.back, "Virtual return");
            if (plan.path == Path::reject) {
                c.put32(c.sp() + 0x14, toc);
                c.finish();
                return true;
            }
        }
        if (s.pc == plan.method.entry) {
            ++forwards;
            require(c.r(2) == other_toc && c.sp() == stack - plan.method.frame * forwards, "Forwarded TOC or stack");
            if (forwards == plan.forwards) {
                c.put8(object + 0x44, 0xff);
                if (plan.packs() && plan.path == Path::transfer) throw GuestContextTransfer{&s, ancestor};
                c.set(6, 0x33);
                c.set(7, 0x42);
                c.set(8, 0x51);
            }
        }
        if (s.pc != lookup) return false;
        require(c.r(3) == fixture + 0x660 && c.lr() == 0x10451fe8, "Statistics lookup");
        if (plan.path == Path::transfer) throw GuestContextTransfer{&s, ancestor};
        c.set(3, plan.path == Path::bad_row ? fixture + 0x800 - 0x77 : row);
        c.finish();
        return true;
    }

    Run(Scenario choice, bool original) : plan(choice), state(input(plan)) {
        auto& s = *state;
        effects.state = &s;
        if (plan.path == Path::live)
            effects.on_read = [](State& state, Effects& trace, Word at, unsigned) {
                if (at != object + 0x47 || trace.mutated) return;
                trace.mutated = true;
                guest::Cpu(state).put8(packed, 0xaa);
            };
        Scope<MemoryObserver> memory(s.memory.date_observer, &effects);
        Scope<Run> run(active, this);
        Scope<void(State&, Word)> frames(
            native_scope_probe, +[](State& state, Word entry) {
                if (&state == active->state.get() && entry == active->plan.method.entry) ++active->native_calls;
            });
        const auto hook = +[](State& s) { return active->service(s); };
        Scope<bool(State&)> probe(dispatch_probe, plan.path == Path::cycle ? nullptr : hook);
        GuestDispatchScope parent(s, return_sentinel);
        ancestor = &parent;
        try {
            if (original)
                comp_run_original(s, plan.method.entry);
            else if (plan.path == Path::cycle)
                run_owner_until(s, return_sentinel);
            else
                comp_run_rewrite(s, plan.method.entry);
        } catch (const GuestContextTransfer& transfer) {
            require(parent.resumes(transfer), "Wrong handler");
            error = "transfer";
        } catch (const std::runtime_error& e) {
            error = e.what();
        }
        require(s.dispatch_scope == &parent && !s.native_scope, "Club update leaked scopes");
    }
};

void compare(Scenario plan) {
    Run reference(plan, true), modern(plan, false);
    const auto label = hex_address(plan.method.entry) + " update " + std::to_string(int(plan.path)) + " at depth " +
                       std::to_string(plan.depth);
    const bool fault = plan.path == Path::bad_descriptor || plan.path == Path::bad_row || plan.path == Path::cycle ||
                       plan.path == Path::missing_row_owner || plan.path == Path::broken_record ||
                       plan.path == Path::missing_slot || plan.path == Path::split_toc;
    require(reference.error == modern.error, label + " " + reference.error + " vs " + modern.error);
    require(fault ? reference.error.starts_with("Unmapped data access at ")
                  : reference.error == (plan.path == Path::transfer ? "transfer" : ""),
            label + " unexpected boundary " + reference.error);
    require(reference.calls == modern.calls && modern.forwards == plan.forwards, label + " calls");
    require(reference.effects.bytes == modern.effects.bytes, label + " read/write order");
    auto& s = *modern.state;
    const Image expected(*reference.state);
    expected.compare(s, label, fault);
    guest::Cpu c(s);
    if (reference.error.empty())
        require(s.pc == return_sentinel && c.sp() == stack && c.r(2) == toc, label + " return");
    if (plan.path == Path::live) require(modern.effects.mutated && c.u8(packed) == 0xab, "Live substitution byte");
    if (plan.path == Path::delegate) {
        require(!reference.native_calls && modern.native_calls == plan.forwards + 1, label + " native calls");
        if (plan.packs()) {
            require(c.u8(packed) == 0x5b, "Packed rules");
            c.put8(packed, 0);
        } else {
            require(c.u8(row + 0x76) == 0x33 && c.u8(row + 0x77) == 0x42 && c.u8(row + 0x78) == 0x51,
                    label + " live row");
            c.put8(row + 0x77, 1);
        }
        try {
            expected.compare(s, label);
        } catch (const std::runtime_error& e) {
            if (std::string_view(e.what()).contains("memory")) return;
            throw;
        }
        throw std::runtime_error("Missed a changed row");
    }
}

// The knockout scan uses a signed byte for its row index. No row
// matches here. Observe two full cycles and interrupt the next lookup
// for counts the index cannot reach. Do not turn the loop into success.
void check_scan(Word count, bool original) {
    auto state = input({Path::row, 0});
    auto& s = *state;
    s.pc = 0x10450710;
    guest::Cpu c(s);
    c.set({{4, invalid}, {5, row}, {6, row + 4}, {7, row + 8}});
    c.put32(object + 0x30, 0xffffffff);
    c.put16(object + 0x3e, count);
    c.put8(object + 0x43, 2);
    s.memory.map(fixture + 0x20000, 0x8000);
    c.put32(object + 0xb0, fixture + 0x24000);
    c.put32(row, 0x12345678);
    GuestDispatchScope parent(s, return_sentinel);
    Word calls = 0;
    Effects effects;
    effects.state = &s;
    effects.on_read = [&](State&, Effects&, Word at, unsigned) {
        if (at != object + 0xb0) return;
        const auto index = calls++;
        const auto signed_row = Word(std::int32_t(std::int8_t(index)));
        require(c.r(3) == object && c.r(4) == signed_row && c.r(22) == index && c.r(24) == signed_row &&
                    c.lr() == 0x1045078c,
                "Knockout row arguments");
        if (index == 512) throw GuestContextTransfer{&s, &parent};
    };
    Scope<MemoryObserver> memory(s.memory.date_observer, &effects);
    try {
        if (original)
            comp_run_original(s, s.pc);
        else
            comp_run_rewrite(s, s.pc);
        require(count <= 127 && calls == count && s.pc == return_sentinel,
                "Unexpected stage completion for " + std::to_string(count) + " after " + std::to_string(calls) +
                    " lookups at " + hex_address(s.pc) + (original ? " original" : " rewrite"));
    } catch (const GuestContextTransfer& transfer) {
        require(count > 127 && calls == 513 && parent.resumes(transfer), "Unexpected stage interruption");
    }
    require(c.u32(row) == 0x12345678 && !s.native_scope && s.dispatch_scope == &parent, "Stage scan effect");
}
} // namespace
int main() try {
    for (Word count : {0u, 127u, 128u, 1000u, 10000u})
        for (bool original : {true, false}) check_scan(count, original);
    for (Method method : {club, rules}) {
        const auto check = [&](Path path, Word links = 0, Word depth = 0x2000, bool reference = false) {
            compare({path, links, depth, reference, method});
        };
        for (auto path : {Path::row, Path::redirect, Path::reject, Path::bad_descriptor, Path::broken_record,
                          Path::missing_slot, Path::split_toc})
            check(path);
        check(Path::transfer, 7);
        for (Word n : {1u, 2u, 17u, 64u}) {
            check(Path::delegate, n);
            check(Path::delegate, n, 0x2000, true);
        }
        for (Word bytes : {0u, 4u, 8u, 12u, 64u, 76u, 80u, 84u, 0x100000u}) check(Path::cycle, 0, bytes);
        if (method.entry == club.entry) {
            check(Path::bad_row, 3);
            check(Path::missing_row_owner);
        } else {
            check(Path::no_table);
            check(Path::no_object);
            check(Path::live);
        }
    }
    std::cout << "Club rows, fixture rules, interrupted returns and guest stack limits matched\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
