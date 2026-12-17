// COMP.CPP delegates the club row and the bench rules to the competition
// for a record id. Either virtual slot can point back to its own entry.
// Even the same receiver can change while the descriptor runs. Keep each
// guest frame but use a loop instead of growing the host call stack.
#include "comp_detail.hpp"

namespace cm::aot::comp {
namespace {
using Word = std::uint32_t;

struct Method {
    Word entry, slot, back, frame;
};
constexpr Method club_row{0x10451f80, 0x70, 0x10451fd8, 0x50};
constexpr Method fixture_rules{0x104530f0, 0x84, 0x10453144, 0x40};

struct Update {
    Word first, second, third;
};

// A live delegation is specific to this thread, State, native activation,
// guest stack and return address. Reentrant calls on other frames run
// independently. Destruction restores the previous link, even on a fault.
struct Delegation {
    static thread_local Delegation* current;
    Delegation* previous = current;
    State& state;
    GuestNativeScope* caller;
    const Method& method;
    Word stack;
    bool repeat = false;

    Delegation(Cpu& c, const Method& op) : state(c.s), caller(c.s.native_scope), method(op), stack(c.sp()) {
        current = this;
    }
    ~Delegation() { current = previous; }
    Delegation(const Delegation&) = delete;
    Delegation& operator=(const Delegation&) = delete;
};
thread_local Delegation* Delegation::current = nullptr;

// These saves descend, unlike the bulk frame helper. A forwarding cycle
// can hit the end of mapped stack memory on any one of the stores.
void save(Cpu& c, const Method& op, Update bytes) {
    const auto caller = c.sp();
    c.set(0, c.lr());
    if (op.entry == club_row.entry) {
        c.put32(caller - 4, c.r(31));
        c.set(31, bytes.third);
        c.put32(caller - 8, c.r(30));
        c.set(30, bytes.second);
        c.put32(caller - 12, c.r(29));
        c.set(29, bytes.first);
    }
    c.put32(caller + 8, c.r(0));
    c.put32(caller - op.frame, caller);
    c.set(1, caller - op.frame);
}

void restore(Cpu& c, const Method& op) {
    const auto caller = c.sp() + op.frame;
    c.set(0, c.u32(caller + 8));
    c.set(1, caller);
    c.set_lr(c.r(0));
    if (op.entry == club_row.entry) {
        c.set(31, c.u32(caller - 4));
        c.set(30, c.u32(caller - 8));
        c.set(29, c.u32(caller - 12));
    }
}

bool owns(Cpu& c, Word object) {
    const auto owner = c.i8(object + competition::owner);
    c.set(0, Word(owner));
    c.compare(0, owner, -1);
    return owner == -1;
}

void write_row(Cpu& c, Word object) {
    // The club and the trailing arguments are live at this call.
    c.set(3, c.u32(object + competition::stats));
    c.call(0x10459b50, 0x10451fe8);
    const auto row = c.r(3);
    c.put8(row + 0x76, c.r(29));
    c.put8(row + 0x77, c.r(30));
    c.put8(row + 0x78, c.r(31));
}

// The row update requires the table and the object. Missing either is
// a fallback to the receiver's own rules only for the fixture query.
void row_owner(Cpu& c, Word object) {
    c.set(3, c.u32(object + competition::record));
    c.set(9, c.toc(toc::competitions));
    c.set(0, c.u32(c.r(3)));
    c.set(3, c.u32(c.r(9)));
    c.set(0, c.r(0) * 4);
    c.set(3, c.u32(c.r(3) + c.r(0)));
}

bool rule_owner(Cpu& c, Word object) {
    c.set(5, c.toc(toc::competitions));
    c.set(6, c.u32(c.r(5)));
    c.compare_logical(0, c.r(6), 0);
    if (!c.r(6)) return false;
    c.set(5, c.u32(object + competition::record));
    c.set(0, c.u32(c.r(5)) * 4);
    c.set(0, c.u32(c.r(6) + c.r(0)));
    c.compare_logical(0, c.r(0), 0);
    if (!c.r(0)) return false;
    c.set(3, c.r(0));
    return true;
}

void write_rules(Cpu& c, Word object, Word fixture) {
    // Two live read-modify-writes. The first write can affect the
    // substitute count or the byte read by the second.
    const auto packed = fixture + 0x4e;
    c.set(5, c.u8(object + competition::bench));
    c.set(0, c.u8(packed));
    c.set(5, Word(std::int8_t(c.r(5))));
    c.set(0, (c.r(0) & 0x0f) | ((c.r(5) & 0x0f) << 4));
    c.put8(packed, c.r(0));
    c.set(3, c.u8(object + competition::substitutes));
    c.set(0, c.u8(packed));
    c.set(3, Word(std::int8_t(c.r(3))));
    c.set(0, (c.r(0) & 0xf0) | (c.r(3) & 0x0f));
    c.put8(packed, c.r(0));
}

bool forward(Cpu& c, const Method& op) {
    c.set(12, c.u32(c.r(3)));
    c.set(12, c.u32(c.r(12) + op.slot));
    Delegation next(c, op);
    c.call(callee::pointer_glue, op.back);
    return next.repeat;
}

template <const Method& op> void apply(Cpu& c, Word object, Word fixture, Update bytes) {
    unsigned pending = 0;
    for (;;) {
        GuestNativeScope scope(c.s, op.entry);
        save(c, op, bytes);
        scope.frame(c.sp());
        if constexpr (op.entry == club_row.entry) {
            if (owns(c, object)) {
                write_row(c, object);
                restore(c, op);
                break;
            }
            row_owner(c, object);
        } else if (owns(c, object) || !rule_owner(c, object)) {
            write_rules(c, object, fixture);
            restore(c, op);
            break;
        }

        if (!forward(c, op)) {
            c.set(2, c.u32(c.sp() + 0x14));
            restore(c, op);
            break;
        }

        // The descriptor has installed the next receiver and TOC.
        // Restore the caller's TOC only on its actual virtual return.
        ++pending;
        c.s.pc = op.entry;
        object = c.r(3);
        fixture = c.r(4);
        bytes = {c.r(6), c.r(7), c.r(8)};
    }
    while (pending) {
        --pending;
        const auto stack = c.sp();
        c.finish();
        if (c.s.pc != op.back) run_until(c.s, op.back);
        if (c.sp() != stack) throw std::logic_error("Competition update returned on a different stack");
        c.set(2, c.u32(stack + 0x14));
        restore(c, op);
    }
}
} // namespace

bool continue_update(Cpu& c, Word entry) {
    auto* next = Delegation::current;
    if (!next || next->method.entry != entry || &next->state != &c.s || next->caller != c.s.native_scope ||
        next->stack != c.sp() || c.lr() != next->method.back || !c.s.dispatch_scope ||
        c.s.dispatch_scope->return_pc() != next->method.back)
        return false;
    next->repeat = true;
    return true;
}

void set_club_bytes(Cpu& c, Word object, Word first, Word second, Word third) {
    apply<club_row>(c, object, 0, {first, second, third});
}

void pack_fixture_rules(Cpu& c, Word object, Word fixture) {
    apply<fixture_rules>(c, object, fixture, {});
}
} // namespace cm::aot::comp
