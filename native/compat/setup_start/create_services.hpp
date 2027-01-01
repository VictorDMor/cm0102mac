#pragma once
#include "create_clubs.hpp"
#include "debug_force_purchase.hpp"
#include "debug_force_staff_signing.hpp"
#include "debug_match_results.hpp"
#include "inter_amer_cup_retirement.hpp"
#include "key_nation_adapter.hpp"
#include "setup_adapter.hpp"

namespace cm::aot::setup_start {
struct NewWorldServices : NewWorldClubs {
    using NewWorldClubs::NewWorldClubs;
    // The counting pass performs no I/O. Two pairs of updates share a
    // number, so 46 actual progress calls have a maximum of 44.
    void startProgress() {
        c.set({{13, 44}, {14, 2}});
        c.compare(0, 2, 2);
        invoke<0x10727890>(0x10344214, {at(0xb58), pool + 0x122f});
        progress(1, 0x1034422c);
        c.set(3, pool + 0x1246);
        owned<try_modern_utils>(0x10747260, 0x10344234);
    }
    void progress(Word step, Word back) {
        const auto number = step - (step >= 28) - (step == 46);
        invoke<0x10743120>(back, {manager.base, at(0xb58), number, c.r(13), Word(-1)});
    }
    bool stage(Word step, Word back) {
        c.compare(0, 2, 2);
        const bool padded = step == 32 || step == 34 || step == 35 || step == 43;
        if (!space(back - (padded ? 0x64 : 0x60), back - 0x34)) return false;
        progress(step, back);
        return true;
    }
    bool missing(Word step, Word line, Word back) {
        const auto index = step - (step > 31) - (step > 34) - (step > 36) - (step > 42);
        return failure({line, 0x70c - index * 32, 0x1a4 - index * 8, back});
    }
    template<auto Owner>
    bool construct(objects::Object<Owner> object, Word step, Word back, Word line) {
        if (!stage(step, back)) return false;
        if (installObject(object, back, 15, 0)) return true;
        return missing(step, line, object.resume(back) + (object.checksMedia() ? 0x30 : 0x28));
    }
    bool matchStats() {
        c.compare(0, 2, 2);
        const auto options = keep(3, c.u32(value(-0x7ac8) + 4));
        record(options & 0x400);
        if (!(options & 0x400)) record(options & 0x800);
        const auto capacity = keep(15, options & 0x400 ? 5000 : options & 0x800 ? 20000 : 10000);
        const auto minimum = keep(16, (capacity * 0xdfc) >> 20);
        if (!space(0x10344af4, 0x10344b30, int(minimum))) return false;
        progress(11, 0x10344b64);
        if (installObject(objects::matchStats, 0x10344b64, 16, 0, capacity)) return true;
        return missing(11, 0x1b72, 0x10344ba8);
    }
    bool records() {
        if (!stage(2, 0x103442a4)) return false;
        owned<try_modern_key_nation>(0x10191c40, 0x103442a8);
        if (!flag(c.r(3))) return missing(2, 0x1aa8, 0x103442c8);
        return construct(objects::tactics, 3, 0x1034437c, 0x1abd) &&
               construct(objects::humanManager, 4, 0x10344470, 0x1ad2) &&
               construct(objects::scouts, 5, 0x10344564, 0x1ae7) &&
               construct(objects::news, 6, 0x10344658, 0x1afc) &&
               construct(objects::friendlies, 7, 0x1034474c, 0x1b11) &&
               construct(objects::uefa, 8, 0x10344840, 0x1b26) &&
               construct(objects::conmebol, 9, 0x10344934, 0x1b3b) &&
               construct(objects::staffRecords, 10, 0x10344a28, 0x1b50) &&
               matchStats() &&
               construct(objects::clubRecords, 12, 0x10344c60, 0x1b87) &&
               construct(objects::playerStats, 13, 0x10344d54, 0x1b9c) &&
               construct(objects::clubHistory, 14, 0x10344e48, 0x1bb1);
    }
    bool competitions(Port* port) {
        if (!construct(objects::hostCountry, 15, 0x10344f3c, 0x1bc6) ||
            !construct(objects::discipline, 16, 0x10345030, 0x1bdb) ||
            !construct(objects::awardManager, 17, 0x10345124, 0x1bf0) ||
            !construct(objects::fines, 18, 0x10345218, 0x1c04) ||
            !construct(objects::awol, 19, 0x1034530c, 0x1c18) ||
            !construct(objects::dispute, 20, 0x10345400, 0x1c2c) ||
            !construct(objects::notes, 21, 0x103454f4, 0x1c3f) ||
            !construct(objects::injuryUnit, 22, 0x103455e8, 0x1c54) ||
            !construct(objects::nationalTeams, 23, 0x103456dc, 0x1c69) ||
            !construct(objects::virtualStaff, 24, 0x103457d0, 0x1c7e) ||
            !construct(objects::stadium, 25, 0x103458c4, 0x1c93) ||
            !construct(objects::fixMan, 26, 0x103459b8, 0x1ca8) ||
            !construct(objects::postSquad, 27, 0x10345abc, 0x1cbd) ||
            !stage(28, 0x10345bb0)) return false;
        auto& s = c.s;
        clear_match_result_debugging(s);
        if (s.platform) s.platform->career_load_reset();
        clear_forced_purchases(s);
        clear_forced_staff_signings(s);
        // Restrict the historical competition policy to this one call.
        // Loading an archive invokes the same initializer without it.
        if (port) owned<try_modern_key_nation>(0x10191cd0, 0x10345bb4);
        else inter_amer_cup_initialize_new_career(s);
        if (!flag(c.r(3))) return missing(28, 0x1cce, 0x10345bd4);
        if (!stage(29, 0x10345c88)) return false;
        owned<try_modern_setup>(0x10354cb0, 0x10345c8c);
        if (!flag(c.r(3))) return missing(29, 0x1ce2, 0x10345cac);
        if (!construct(objects::squadManager, 30, 0x10345d64, 0x1cf7) || !stage(31, 0x10345e58)) return false;
        invoke<0x104aae40>(0x10345e64, {value(-0x7b34)});
        return true;
    }
    bool contracts() {
        if (!construct(objects::finance, 32, 0x10345ed8, 0x1d1c) ||
            !construct(objects::contractManager, 33, 0x10345fcc, 0x1d31)) return false;
        c.set(3, c.r(15));
        owned<try_modern_contract_manager>(0x10078400, 0x10346058);
        if (!stage(34, 0x103460cc)) return false;
        c.set(3, value(-0x7ab8));
        owned<try_modern_finance>(0x100fd1a0, 0x103460d8);
        if (!construct(objects::transferManager, 35, 0x1034614c, 0x1d59) || !stage(36, 0x10346240)) return false;
        invoke<0x1034e550>(0x10346244);
        return true;
    }
    bool finishServices() {
        if (!construct(objects::playerRegen, 37, 0x103462b4, 0x1d7e) ||
            !construct(objects::managerManager, 38, 0x103463a8, 0x1d93) ||
            !construct(objects::media, 39, 0x1034649c, 0x1da8) ||
            !construct(objects::fogOfWar, 40, 0x10346590, 0x1dbd) ||
            !construct(objects::officialsManager, 41, 0x1034668c, 0x1dd2) ||
            !stage(42, 0x10346780)) return false;
        c.set(3, value(-0x7a98));
        owned<try_modern_squad_manager>(0x104ace40, 0x1034678c);
        return construct(objects::simulatedStats, 43, 0x10346800, 0x1df7) &&
               construct(objects::weather, 44, 0x103468f4, 0x1e0c) &&
               construct(objects::trainingManager, 45, 0x103469e8, 0x1e21) &&
               construct(objects::finalOption, 46, 0x10346adc, 0x1e33);
    }
};
} // namespace cm::aot::setup_start
