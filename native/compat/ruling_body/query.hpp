#pragma once
#include "ruling_body_adapter.hpp"
#include "guest_abi.hpp"

namespace cm::aot::rulebook {
using Word = std::uint32_t;
// The directory uses the integer ID. Suspension and text queries
// receive the address of the full staff record instead.
struct PersonId {
    Word value;
};
struct Staff {
    Word address;
};
struct Match {
    Word fixture, sheet;
    bool home, away, serve;
};
enum class Lookup { existing, create };

struct Body {
    Word address;

private:
    template <Word Entry> Word invoke(guest::Cpu& c, Word back) const {
        static_assert(ruling_body::Index::find(Entry) != ruling_body::Index::missing);
        // Keep generated routes authoritative for bounded builds,
        // original selectors, routine checkers and dispatch probes.
        c.call_in_place(Entry, back);
        return c.r(3);
    }

public:
    // Some callers populate their saved registers after publishing
    // arguments. Preserve that order, including faulting TOC loads.
    template <class Prepare> Word find(guest::Cpu& c, PersonId id, Lookup mode, Word back, Prepare prepare) const {
        c.set({{3, address}, {4, id.value}, {5, mode == Lookup::create}});
        prepare();
        return invoke<0x105bc2b0>(c, back);
    }
    Word find(guest::Cpu& c, PersonId id, Lookup mode, Word back) const {
        return find(c, id, mode, back, [] {});
    }
    void assign(guest::Cpu& c, PersonId id, Word ban, Word back) const {
        c.set({{3, address}, {4, id.value}, {5, ban}});
        invoke<0x105bc4f0>(c, back);
    }
    void clear(guest::Cpu& c, PersonId id, Word back, auto prepare) const {
        c.set({{3, address}, {4, id.value}});
        prepare();
        invoke<0x105bc5c0>(c, back);
    }
    void remove_reports(guest::Cpu& c, PersonId id, Word back) const {
        c.set({{3, address}, {4, id.value}});
        invoke<0x105bd4f0>(c, back);
    }
    bool suspended(guest::Cpu& c, Staff player, bool general, Word position, Word fixture, Word back) const {
        c.set({{3, address}, {4, player.address}, {5, general}, {6, position}, {7, fixture}});
        return std::int8_t(invoke<0x105bc600>(c, back)) != 0;
    }
    Word warning(guest::Cpu& c, PersonId id, Word league, Word back) const {
        c.set({{3, address}, {4, id.value}, {5, 0}, {6, 0}, {7, league}});
        return invoke<0x105bcef0>(c, back);
    }
    Word describe(guest::Cpu& c, Staff player, Word output, Word size, Word back) const {
        c.set({{3, address}, {4, player.address}, {5, output}, {6, size}});
        return invoke<0x105bca10>(c, back);
    }
    void process(guest::Cpu& c, Match match, Word back) const {
        c.set({{3, address}, {4, match.fixture}, {5, match.sheet}, {6, match.home}, {7, match.away}, {8, match.serve}});
        invoke<0x105bbee0>(c, back);
    }
};
} // namespace cm::aot::rulebook
