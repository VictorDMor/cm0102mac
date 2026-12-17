#pragma once
#include "fixture_filter_adapter.hpp"
#include "guest_abi.hpp"

namespace cm::aot::fixture_filter {
struct CompetitionRecord {
    std::uint32_t address;
};

namespace detail {
template <std::uint32_t Entry>
inline bool query(guest::Cpu& c, std::uint32_t manager, CompetitionRecord record, std::uint32_t back) {
    static_assert(Index::find(Entry) != Index::missing);
    c.set({{3, manager}, {4, record.address}});
    // The generated owner table also respects bounded builds. Probes and
    // routine checkers take the ordinary page through the same call.
    c.call_in_place(Entry, back);
    return std::uint8_t(c.r(3)) != 0;
}
} // namespace detail

struct Friendlies {
    std::uint32_t address;
    bool contains(guest::Cpu& c, CompetitionRecord record, std::uint32_t back) const {
        return detail::query<0x10494d20>(c, address, record, back);
    }
};

struct Statistics {
    std::uint32_t address;
    bool excludes(guest::Cpu& c, CompetitionRecord record, std::uint32_t back) const {
        return detail::query<0x104abf40>(c, address, record, back);
    }
};
} // namespace cm::aot::fixture_filter
