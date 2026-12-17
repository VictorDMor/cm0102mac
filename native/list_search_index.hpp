#pragma once
// The index behind the list search 0x101b1620 (list_search.cpp); private to it and runtime_diagnostics.cpp.
#include <cstdint>
#include <unordered_map>

namespace cm::aot {
// For each element key, the outcome of the original's walk (the first node holding it and its position), and the
// last node for a key that is absent. Guest memory stays the truth. The index is rebuilt when the container, its
// list header, count or head differ, or after any append, erase, assignment or node/list lifetime operation.
// A failed or interrupted operation can write links before it reaches a lifetime hook. Cursor movement alone
// does not affect the index. An inlined empty-list constructor rewrites count and head.
// The only list the search is asked about holds MANAGER_MANAGER's 0x28-byte offer records keyed by person id, and
// no code writes a linked record's key (docs/cpp-rewrites.md lists that list's writers).
struct ListSearchIndex {
    struct Hit { std::uint32_t position, node, data; };
    std::uint64_t mutations = 0;  // structural operations and lifetimes on this State
    bool built = false, usable = false;
    std::uint64_t built_at = 0;
    std::uint32_t container = 0, list = 0, head = 0;
    std::int16_t count = 0;
    std::uint64_t low = 0, high = 0;  // every address the walk reads, [low, high)
    std::uint32_t last_node = 0, last_data = 0;
    std::unordered_map<std::int32_t, Hit> first;
};
}
