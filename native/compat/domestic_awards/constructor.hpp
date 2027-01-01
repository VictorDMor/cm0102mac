#pragma once
#include "group.hpp"
#include "compat/runtime/source_alert.hpp"
#include "cpp_object_storage_adapter.hpp"
#include "month_ratings_adapter.hpp"
#include "stdlib_core_adapter.hpp"

namespace cm::aot::domestic_awards {
// IDs are the original manager slots. In particular the two gaps
// before France and Italy are occupied by other national groups.
struct Country {
    Word entry;
    Int vtable, nation, source;
    Word id;
    Word monthlyError = 0, format = 0;
};
inline constexpr Country argentina{0x10435880, -0x620c, -0x7508, -0x4a8c, 3};
inline constexpr Country belgium{0x10439fe0, -0x61fc, -0x7510, -0x4a60, 4};
inline constexpr Country brazil{0x1043a840, -0x61f8, -0x7b68, -0x4a5c, 5};
inline constexpr Country denmark{0x1043c980, -0x61f4, -0x750c, -0x4a58, 6};
inline constexpr Country england{0x1043d160, -0x61f0, -0x7a10, -0x4a54, 7, 106, 0x13};
inline constexpr Country france{0x1043e5b0, -0x61ec, -0x7a00, -0x4a50, 9};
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

struct Constructor : Call {
    using Call::Call;
    guest::Cpu& c = cpu;

    // The object slot is also visible to the load and allocation calls.
    Group object(Word bytes) {
        c.set(3, c.u32(c.sp() + bytes + 0x18));
        return {c.r(3)};
    }

    bool monthHistory(const Country& country, Word bytes) {
        c.set(3, 16);
        owned<try_modern_cpp_object_storage>(0x10773520, country.entry + 0xa4);
        c.set(28, c.r(3));
        record(c.r(28));
        if (c.r(28)) {
            c.set(4, 0);
            owned<try_modern_month_ratings>(0x10443850, country.entry + 0xb4);
        }
        c.put32(object(bytes).ratings(), c.r(28));
        c.set(0, c.u32(object(bytes).ratings()));
        c.compare_logical(0, c.r(0), 0);
        if (c.r(0)) return true;
        compat::source_alert(*this, c.r(31), c.r(30), {country.monthlyError, 0x40, 0x38, country.entry + 0xe4},
                             {0, country.format, country.format + 13});
        c.set(3, c.toc(-0x7bac));
        c.set(0, 0);
        c.put8(c.r(3), 0);
        return false;
    }

    bool supportedVersion() {
        c.set(3, c.toc(-0x7b74));
        c.set(3, c.u32(c.r(3)));
        owned<try_modern_stdlib_core>(0x10775550, 0x1043e628);
        c.set({{4, 0x40000}, {0, 0x3e028}});
        c.compare(0, Int(c.r(3)), Int(c.r(0)));
        return Int(c.r(3)) >= Int(c.r(0));
    }

    template<const Country& country> void run() {
        constexpr bool monthly = country.monthlyError != 0, french = country.id == france.id;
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
        if (c.r(file) && (!french || supportedVersion())) {
            object(bytes);
            c.set(4, c.r(file));
            owned<try_modern_nation_awards>(0x10446b00, country.entry + (monthly ? 0x8c : french ? 0x94 : 0x78));
            c.set(0, Word(std::int8_t(c.r(3))));
            record(c.r(0));
            loaded = c.r(0);
        }
        if (!loaded && (!monthly || monthHistory(country, bytes))) {
            if constexpr (monthly) c.set(12, c.u32(c.r(3)));
            else object(bytes);
            c.set(4, c.r(file));
            if constexpr (!monthly) c.set(12, c.u32(c.r(3)));
            c.set(12, c.u32(c.r(12) + 8));
            external(0x10781320, country.entry + (monthly ? 0x138 : french ? 0xb8 : 0x9c));
            c.set(2, c.u32(c.sp() + 20));
        }
        object(bytes);
        restore<monthly ? 28 : 31>(bytes);
    }
};
template<const Country& country> void construct(State& s, Port* port) {
    Constructor(s, country.entry, port).run<country>();
}
} // namespace cm::aot::domestic_awards
