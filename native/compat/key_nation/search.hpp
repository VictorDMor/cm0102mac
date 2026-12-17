#pragma once
#include "call.hpp"
#include "guest_register_frame.hpp"
#include <optional>

namespace cm::aot::key_nation {
struct NationSearch {
    Word row, last;
    bool found() const { return row < rules::count; }
};

// No calls or writes occur between keys. Borrow the table only for this
// scan, and leave faults, observers and budget stops to the scalar loop.
inline std::optional<NationSearch> scan(State& s, Word table, Word key, Word loop) {
    constexpr Word bytes = (rules::count - 1) * Calendar::bytes + sizeof(Word);
    if (s.executed > s.budget || s.budget - s.executed < rules::count) return {};
    const auto* rows = GuestRegisterFrame::readable_span(s.memory, table, bytes);
    if (!rows) return {};
    s.step(loop);
    Word last = 0;
    for (Word i = 0; i < rules::count; ++i) {
        last = Word(read_be<4>(rows + i * Calendar::bytes));
        if (last == key) {
            s.charge(i);
            return NationSearch{i, last};
        }
    }
    s.charge(rules::count - 1);
    return NationSearch{rules::count, last};
}
} // namespace cm::aot::key_nation
