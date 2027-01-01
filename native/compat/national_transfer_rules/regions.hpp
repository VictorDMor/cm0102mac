#pragma once
#include "compat/transfer_rule_base/rules.hpp"
#include "transfer_rule_base_adapter.hpp"
#include "national_transfer_rules_adapter.hpp"

namespace cm::aot::national_transfer_rules {
using transfer_rule_base::Call;
using transfer_rule_base::Int;
using transfer_rule_base::Port;
using transfer_rule_base::Rules;
using transfer_rule_base::Word;

struct Region {
    Word id, constructor, initialize;
    Int table;
    bool operator==(const Region&) const = default;
};
inline constexpr Region europe{0, 0x105bf320, 0x105bf360, -0x5ee0};
inline constexpr Region argentina{1, 0x105bd570, 0x105bd5c0, -0x5ef4};
inline constexpr Region australia{2, 0x106bcb30, 0x106bcb80, -0x5d64};
inline constexpr Region belgium{3, 0x105bdc00, 0x105bdc60, -0x5ef0};
inline constexpr Region brazil{4, 0x105be6d0, 0x105be720, -0x5eec};
inline constexpr Region croatia{5, 0x106bce80, 0x106bcec0, -0x5d60};
inline constexpr Region denmark{6, 0x105bea70, 0x105beab0, -0x5ee8};
inline constexpr Region england{7, 0x105beb80, 0x105bebc0, -0x5ee4};
inline constexpr Region finland{8, 0x106bd110, 0x106bd160, -0x5d5c};
inline constexpr Region france{9, 0x105bf550, 0x105bf590, -0x5edc};
inline constexpr Region germany{10, 0x105c0300, 0x105c0340, -0x5ed8};
inline constexpr Region greece{11, 0x106bd5c0, 0x106bd610, -0x5d58};
inline constexpr Region holland{12, 0x105c0d70, 0x105c0dd0, -0x5ed4};
inline constexpr Region ireland{13, 0x106bd8f0, 0x106bd930, -0x5d54};
inline constexpr Region italy{14, 0x105c10a0, 0x105c10f0, -0x5ed0};
inline constexpr Region japan{15, 0x105c1d00, 0x105c1d40, -0x5ecc};
inline constexpr Region northernIreland{16, 0x106bdfb0, 0x106bdff0, -0x5d50};
inline constexpr Region norway{17, 0x105c2340, 0x105c2380, -0x5ec8};
inline constexpr Region poland{18, 0x106be3a0, 0x106be400, -0x5d4c};
inline constexpr Region portugal{19, 0x105c2a40, 0x105c2a80, -0x5ec4};
inline constexpr Region russia{20, 0x106be640, 0x106be680, -0x5d48};
inline constexpr Region scotland{21, 0x105c3260, 0x105c32b0, -0x5ec0};
inline constexpr Region spain{22, 0x105c37d0, 0x105c3820, -0x5ebc};
inline constexpr Region sweden{23, 0x105c4080, 0x105c40d0, -0x5eb8};
inline constexpr Region turkey{24, 0x106be9d0, 0x106bea30, -0x5d44};
inline constexpr Region usa{25, 0x105e0240, 0x105e0290, -0x5e58};
inline constexpr Region wales{26, 0x106bedf0, 0x106bee30, -0x5d40};

template<Region region> void construct(State& s, Port* port) {
    Call f(s, region.constructor, port);
    auto& c = f.c;
    f.save<32>();
    f.push(0x40);
    // Both constructors receive the saved receiver, even if an earlier
    // call returned a different value. Reload it before each override.
    const Word saved = c.sp() + 0x58;
    c.put32(saved, c.r(3));
    const auto receiver = [&] { return Rules{f.keep(3, c.u32(saved))}; };
    receiver();
    f.owned<try_modern_transfer_rule_base>(0x105c4120, region.constructor + 24);
    const Word table = f.load(0, region.table);
    c.put32(receiver().base, table);
    receiver();
    f.owned<try_modern_national_transfer_rules>(region.initialize, region.constructor + 44);

    if constexpr (region == belgium || region == holland || region == poland || region == turkey) {
        constexpr Word limit = region == belgium ? Word(-1) : region == holland ? 50 : region == poland ? 5 : 8;
        const auto rules = receiver();
        c.put8(rules.squadLimit(), f.keep(0, limit));
        c.put8(receiver().secondLimit(), limit);
    } else if constexpr (region == argentina || region == australia || region == brazil || region == usa) {
        constexpr Word limit = region == argentina ? 20 : region == australia ? 6 : region == brazil ? 3 : 4;
        const auto rules = receiver();
        c.put8(rules.squadLimit(), f.keep(0, limit));
    } else if constexpr (region == greece || region == italy || region == spain) {
        const auto rules = receiver();
        c.put8(rules.secondLimit(), f.keep(0, region == italy ? 40 : 6));
    } else if constexpr (region == finland || region == scotland || region == sweden) {
        const auto rules = receiver();
        c.put8(rules.flags(), f.keep(0, 1));
    }
    f.finish<32>(0x40, c.u32(saved));
}

template<Region region> void withoutWindows(State& s, Port* port) {
    static_assert(region == denmark || region == sweden || region == europe);
    Call f(s, region.initialize, port);
    auto& c = f.c;
    const Rules rules{c.r(3)};
    c.put8(rules.count(), f.keep(0, 0));
    if constexpr (region != europe) c.put32(rules.windows(), 0);
    c.finish();
}
} // namespace cm::aot::national_transfer_rules
