#pragma once
#include "group.hpp"
#include "calendar_adapter.hpp"
#include "compat/runtime/source_alert.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "month_ratings_adapter.hpp"
#include "rule_fixes.hpp"
#include "stdlib_core_adapter.hpp"

namespace cm::aot::domestic_awards {
// Legacy variants reuse the corresponding national manager slot.
// Modern France and Ireland rebuild their lists on very old saves.
struct Country {
    Word entry;
    Int vtable, nation, source;
    Word id;
    Word monthlyError = 0, format = 0;
    bool versioned = false;
};
inline constexpr Country argentina{0x10435880, -0x620c, -0x7508, -0x4a8c, 3};
inline constexpr Country belgium{0x10439fe0, -0x61fc, -0x7510, -0x4a60, 4};
inline constexpr Country brazil{0x1043a840, -0x61f8, -0x7b68, -0x4a5c, 5};
inline constexpr Country denmark{0x1043c980, -0x61f4, -0x750c, -0x4a58, 6};
inline constexpr Country england{0x1043d160, -0x61f0, -0x7a10, -0x4a54, 7, 106, 0x13};
inline constexpr Country france{0x1043e5b0, -0x61ec, -0x7a00, -0x4a50, 9, 0, 0, true};
inline constexpr Country germany{0x1043f350, -0x61e8, -0x7af4, -0x4a4c, 10, 80, 0x13};
inline constexpr Country holland{0x1043fe40, -0x61e4, -0x7a28, -0x4a48, 11};
inline constexpr Country italy{0x10440c70, -0x61dc, -0x7a14, -0x4a40, 13};
inline constexpr Country japan{0x104422a0, -0x61d8, -0x7a24, -0x4a3c, 14};
inline constexpr Country norway{0x10446d90, -0x61c8, -0x7504, -0x4a14, 15, 80, 0x12};
inline constexpr Country portugal{0x10447af0, -0x61c4, -0x79fc, -0x4a10, 16};
inline constexpr Country scotland{0x104483a0, -0x61c0, -0x7a1c, -0x4a0c, 17, 96, 0x14};
inline constexpr Country spain{0x10449710, -0x61bc, -0x7a18, -0x4a08, 18};
inline constexpr Country sweden{0x10449de0, -0x61b8, -0x7514, -0x4a04, 19};
inline constexpr Country usa{0x1044c0b0, -0x61b0, -0x7a20, -0x49f8, 20, 72, 0xf};

inline constexpr Country australia{0x106adfe0, -0x5dbc, -0x7650, -0x41b0, 24, 76, 0x15};
inline constexpr Country croatia{0x106ae880, -0x5db8, -0x7590, -0x41ac, 23};
inline constexpr Country finland{0x106aef60, -0x5db4, -0x7594, -0x41a8, 8, 81, 0x13};
inline constexpr Country greece{0x106afa70, -0x5db0, -0x7598, -0x41a4, 22};
inline constexpr Country ireland{0x106b01d0, -0x5dac, -0x7574, -0x41a0, 12, 87, 0x13, true};
inline constexpr Country northernIreland{0x106b0f30, -0x5da8, -0x7578, -0x419c, 25, 82, 0x1c};
inline constexpr Country oldFinland{0x106b1a10, -0x5da4, -0x7594, -0x4198, 8, 77, 0x17};
inline constexpr Country oldFrance{0x106b2310, -0x5da0, -0x7a00, -0x4194, 9};
inline constexpr Country oldIreland{0x106b32f0, -0x5d98, -0x7574, -0x418c, 12, 86, 0x17};
inline constexpr Country poland{0x106b3fc0, -0x5d94, -0x75a8, -0x4188, Group::polish};
inline constexpr Country russia{0x106b47e0, -0x5d90, -0x758c, -0x4184, Group::russian};
inline constexpr Country turkey{0x106b4eb0, -0x5d8c, -0x75b0, -0x4180, 26};
inline constexpr Country wales{0x106b5420, -0x5d88, -0x757c, -0x417c, 28, 73, 0x11};

struct Constructor : Call {
    using Call::Call;
    guest::Cpu& c = cpu;

    // The object slot is also visible to the load and allocation calls.
    Group object(Word bytes) {
        c.set(3, c.u32(c.sp() + bytes + 0x18));
        return {c.r(3)};
    }

    bool monthHistory(const Country& country, Word bytes, Word start) {
        c.set(3, 16);
        owned<try_modern_cpp_object_storage>(0x10773520, start + 0xa4);
        c.set(28, c.r(3));
        record(c.r(28));
        if (c.r(28)) {
            c.set(4, 0);
            owned<try_modern_month_ratings>(0x10443850, start + 0xb4);
        }
        c.put32(object(bytes).ratings(), c.r(28));
        c.set(0, c.u32(object(bytes).ratings()));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) return true;
        compat::source_alert(*this, c.r(31), c.r(30), {country.monthlyError, 0x40, 0x38, start + 0xe4},
                             {0, country.format, country.format + 13});
        c.set(3, c.toc(-0x7bac));
        c.set(0, 0);
        c.put8(c.r(3), 0);
        return false;
    }

    bool supportedVersion(Word back) {
        c.set(3, c.toc(-0x7b74));
        c.set(3, c.u32(c.r(3)));
        owned<try_modern_stdlib_core>(0x10775550, back);
        c.set({{4, 0x40000}, {0, 0x3e028}});
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        return Int(c.r(3)) >= Int(c.r(0));
    }

    // Both monthly callbacks use the base class's month transition.
    // Old groups can have no table at all. Supply an empty one after
    // registration or loading, without consuming another archive byte.
    void startMissingMonth(Group group) {
        if (c.u32(group.ratings()) || !c.u32(group.awards())) return;
        c.set(3, 16);
        owned<try_modern_cpp_object_storage>(0x10773520, 0x10446bc8);
        const Word table = c.r(3);
        if (!table) {
            c.put8(c.toc(-0x7bac), 0);
            return;
        }
        c.set(4, 0);
        owned<try_modern_month_ratings>(0x10443850, 0x10446bd8);
        const Word today = c.toc(-0x7b80);
        c.set(3, today);
        owned<try_modern_calendar>(0x10718360, 0x104444e4);
        c.put8(table + 12, c.r(3));
        c.put16(table + 14, c.u16(today + 2));
        c.put32(group.ratings(), table);
    }

    template<const Country& country> void run() {
        constexpr bool monthly = country.monthlyError != 0;
        // The extra seven instructions precede the load and shift all
        // subsequent return addresses, including the allocation errors.
        constexpr Word start = country.entry + (country.versioned ? 0x1c : 0);
        constexpr Word bytes = monthly ? 0x70 : 0x40;
        constexpr unsigned file = monthly ? 29 : 31;
        save<32>();
        spill(31);
        if constexpr (monthly) {
            c.set(31, c.toc(country.source));
            spill(30);
            c.set(30, c.toc(-0x7ba8));
            spill(29);
            c.set(29, c.r(4));
            spill(28);
        } else c.set(31, c.r(4));
        push(bytes);
        c.put32(c.sp() + bytes + 0x18, c.r(3));
        object(bytes);
        owned<try_modern_nation_awards>(0x10444390, country.entry + (monthly ? 0x34 : 0x20));
        c.set(6, c.toc(country.vtable));
        c.set(4, country.id);
        c.set(5, c.u32(c.sp() + bytes + 0x18));
        c.compare_logical(0, c.r(file), 0);
        c.set(3, c.toc(country.nation));
        c.set(0, 1);
        c.put32(Group{c.r(5)}.table(), c.r(6));
        c.set(5, c.toc(-0x7b98));
        c.set(3, c.u32(c.r(3)));
        c.set(6, c.u32(c.r(5)));
        c.set(5, c.r(3) * 296);
        const auto group = object(bytes);
        c.set(5, c.r(6) + c.r(5));
        c.put32(group.nation(), c.r(5));
        c.put32(object(bytes).id(), c.r(4));
        c.put8(object(bytes).active(), c.r(0));

        bool loaded = false;
        if (c.r(file) && (!country.versioned || supportedVersion(country.entry + (monthly ? 0x8c : 0x78)))) {
            object(bytes);
            c.set(4, c.r(file));
            owned<try_modern_nation_awards>(0x10446b00, start + (monthly ? 0x8c : 0x78));
            c.set(0, Word(std::int8_t(c.r(3))));
            record(c.r(0));
            loaded = c.r(0);
            if constexpr (Group::missingMonthTable(country.id)) {
                // A failed read already registered the prizes and raised
                // the load error. Do not consume them a second time.
                if (!loaded && rule_fixes_enabled()) {
                    object(bytes);
                    return restore<31>(bytes);
                }
            }
        }
        if (!loaded && (!monthly || monthHistory(country, bytes, start))) {
            if constexpr (monthly) c.set(12, c.u32(c.r(3)));
            else object(bytes);
            c.set(4, c.r(file));
            if constexpr (!monthly) c.set(12, c.u32(c.r(3)));
            c.set(12, c.u32(c.r(12) + 8));
            external(0x10781320, start + (monthly ? 0x138 : 0x9c));
            c.set(2, c.u32(c.sp() + 20));
        }
        if constexpr (Group::missingMonthTable(country.id)) {
            if (rule_fixes_enabled()) startMissingMonth(object(bytes));
        }
        object(bytes);
        restore<monthly ? 28 : 31>(bytes);
    }
};
template<const Country& country> void construct(State& s, Port* port) {
    Constructor(s, country.entry, port).run<country>();
}
} // namespace cm::aot::domestic_awards
