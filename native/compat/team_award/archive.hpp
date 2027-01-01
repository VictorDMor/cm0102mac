#pragma once
#include "team.hpp"
#include "award_base_adapter.hpp"
#include "compat/runtime/archive_read_alert.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::team_award {
struct Lifetime : Method {
    using Method::Method;
    Word receiver() const { return c.u32(c.sp() + 0x68); }

    void construct() {
        save<32>();
        for (unsigned i : {31, 30, 29}) spill(i);
        c.set(29, c.r(10));
        push(0x50);
        c.put32(c.sp() + 0x68, team.base);
        c.set(31, c.u32(c.sp() + 0x8c));
        c.set(30, c.u8(c.sp() + 0x8b));
        c.set({{0, c.u8(c.sp() + 0x93)}, {10, c.r(31)}});
        c.put32(c.sp() + 0x38, c.r(0));
        c.set(3, receiver());
        owned<try_modern_award_base>(0x10435ba0, 0x1044a60c);
        c.set(0, c.toc(-0x61b4));
        c.set(3, receiver());
        c.put32(c.r(3), c.r(0));
        Word back = 0x1044a624;
        for (Word offset : {0x20u, Team::from, Team::to}) {
            c.set(3, receiver() + offset);
            owned<try_modern_date>(0x10715880, back);
            back += 12;
        }
        c.set({{3, receiver()}, {5, 0}, {4, 3}, {0, Word(-1)}});
        c.put8(c.r(3) + 4, 0);
        c.put8(receiver() + Team::bench, 3);
        c.put8(receiver() + Team::period, c.r(29));
        c.put8(receiver() + Team::shape, c.r(30));
        c.put32(receiver() + Team::head, Word(-1));
        c.put32(receiver() + Team::tail, Word(-1));
        c.set(3, receiver());
        owned<try_modern_team_award>(0x1044b160, 0x1044a680);
        c.set(3, receiver());
        owned<try_modern_team_award>(0x1044b220, 0x1044a688);
        c.compare_logical(0, c.r(31), 0);
        if (c.r(31)) {
            c.set({{3, receiver()}, {4, c.r(31)}});
            // Even a short read returns the partially restored receiver.
            owned<try_modern_team_award>(0x1044a730, 0x1044a69c);
        }
        restore<29>(0x50, receiver());
    }

    void destroy() {
        save<32>();
        spill(31);
        c.set(31, c.r(4));
        spill(30);
        c.set(30, team.base);
        record(team.base);
        push(0x40);
        if (team.base) {
            c.set({{0, c.toc(-0x61b4)}, {4, 0}});
            c.put32(team.base, c.r(0));
            owned<try_modern_award_base>(0x10435c00, 0x1044a700);
            c.set(0, Word(std::int16_t(c.r(31))));
            record(c.r(0));
            if (Int(c.r(0)) > 0) {
                c.set(3, team.base);
                auto& s = c.s;
                service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
                    0x1044a710, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
                    s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
            }
        }
        restore<30>(0x40, team.base);
    }
};

inline void construct(State& s, Port* port) { Lifetime(s, 0x1044a5d0, port).construct(); }
inline void destroy(State& s, Port* port) { Lifetime(s, 0x1044a6d0, port).destroy(); }

// The 580-byte block contains all twenty rows, both dates, the count
// and padding. The shape and masks belong to the constructor, even on
// reload. A save also writes the size of the bench and both file offsets.
struct Archive : Method {
    using Method::Method;
    const Word stream = c.r(4);
    struct Field {
        Word offset, size, detail;
    };
    static constexpr Field fields[]{
        {0x20, 8, 0x21}, {Team::players, 580, 0x113}, {Team::bench, 1, 0x149},
        {Team::head, 4, 0x17c}, {Team::tail, 4, 0x1bc}
    };

    template<bool Reading> void run() {
        constexpr unsigned first = Reading ? 26 : 27;
        constexpr Word service = Reading ? 0x10747a80 : 0x10747cc0;
        constexpr Word start = Reading ? 0x1044a76c : 0x1044aa68, stride = Reading ? 0x8c : 0x70;
        save<first>();
        c.set({{first + 1, stream}, {first, team.base}});
        if constexpr (Reading) c.set(28, c.toc(-0x79e0));
        c.set(29, c.toc(Reading ? -0x79dc : -0x7bac));
        c.set(30, c.toc(-0x7ba8));
        c.set(31, c.toc(-0x49fc));
        push(0x120);
        for (Word i = 0; i < std::size(fields); ++i) {
            const auto& [offset, size, detail] = fields[i];
            const Word back = start + stride * i;
            c.set({{6, stream}, {3, team.base + offset}, {4, size}, {5, 1}});
            owned<try_modern_zipdir>(service, back);
            c.compare(0, Int(c.r(3)), 1);
            if (c.r(3) == 1) continue;
            const compat::AlertSite site{(Reading ? 105u : 150u) + 7 * i, 0xe0 - 32 * i, 0x58 - 8 * i, back + 32};
            if constexpr (Reading) {
                compat::archive_read_alert(*this, site, {0xf, detail, 0x58, 0x68});
                return finish<first>(0x120, 0);
            } else {
                compat::source_alert(*this, c.r(31), c.r(30), site, {0, 0x1fb, 0x208});
                c.set(0, 0);
                c.put8(c.r(29), 0);
                break;
            }
        }
        finish<first>(0x120, c.r(3));
    }
};
inline void load(State& s, Port* port) { Archive(s, 0x1044a730, port).run<true>(); }
inline void save(State& s, Port* port) { Archive(s, 0x1044aa30, port).run<false>(); }
} // namespace cm::aot::team_award
