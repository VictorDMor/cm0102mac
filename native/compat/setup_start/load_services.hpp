#pragma once
#include "load_staff.hpp"
#include "award_manager_adapter.hpp"
#include "awol_adapter.hpp"
#include "club_history_adapter.hpp"
#include "club_records_adapter.hpp"
#include "contract_manager_adapter.hpp"
#include "database_adapter.hpp"
#include "date_adapter.hpp"
#include "discipline_adapter.hpp"
#include "dispute_adapter.hpp"
#include "finance_adapter.hpp"
#include "fix_man_adapter.hpp"
#include "fog_of_war_adapter.hpp"
#include "host_country_adapter.hpp"
#include "human_manager_adapter.hpp"
#include "injury_unit_adapter.hpp"
#include "key_nation_adapter.hpp"
#include "manager_manager_adapter.hpp"
#include "match_stats_adapter.hpp"
#include "media_adapter.hpp"
#include "national_teams_adapter.hpp"
#include "news_adapter.hpp"
#include "officials_manager_adapter.hpp"
#include "player_regen_adapter.hpp"
#include "player_stats_adapter.hpp"
#include "setup_adapter.hpp"
#include "simulated_stats_adapter.hpp"
#include "squad_manager_adapter.hpp"
#include "stadium_adapter.hpp"
#include "tactics_adapter.hpp"
#include "training_manager_adapter.hpp"
#include "transfer_manager_adapter.hpp"
#include "virtual_staff_adapter.hpp"
#include "weather_adapter.hpp"

namespace cm::aot::setup_start {
struct LoadServices : LoadStaff {
    using LoadStaff::LoadStaff;
    // The diagnostics use successive 32-byte filename and 8-byte suffix
    // buffers, including a separate pair for the second step marked 45.
    bool missing(Word step, Word line, Word back) {
        stop({line, 0x878 - step * 32, 0x1c0 - step * 8, back});
        return false;
    }
    // Argument setup changes the constructor return address.
    enum class Input : Word { none = 0x14, archive = 0x18, capacity = 0x1c, year = 0x24, option = 0x20 };
    struct Service {
        Word step, progressBack, bytes;
        int slot;
        Word constructor, line;
        Input input = Input::archive;
        Word number() const { return step == 46 ? 45 : step; }
        Word resume() const { return progressBack + Word(input); }
    };
    void arguments(Input input) {
        if (input == Input::archive) c.set(4, path);
        else if (input == Input::capacity) c.set({{4, path}, {5, 10000}});
        else if (input == Input::year) c.set({{4, c.u16(c.toc(-0x7b80) + 2)}, {5, 0}, {6, 1}});
        else if (input == Input::option) c.set(4, Word(std::int8_t(c.u8(c.toc(-0x7ab0)))));
    }
    Word storage(Word bytes, Word back) {
        auto& s = c.s;
        c.set(3, bytes);
        service<0x10773520, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            back, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        const auto block = keep(13, c.r(3));
        record(block);
        return block;
    }
    bool publish(Service item, Word block) {
        // The knowledge constructor tests media again instead of the block
        // it just requested. An unsuccessful allocation can pass this guard.
        const bool knowledge = item.step == 41;
        const auto checked = knowledge ? value(-0x7b94) : block;
        const auto where = load(3, item.slot);
        const bool ready = present(checked);
        c.put32(where, block);
        if (ready) return true;
        return missing(item.step, item.line, item.resume() + (knowledge ? 0x34 : 0x2c));
    }
    // Retain the storage returned by operator new even when the constructor
    // returns another value. The last stage repeats progress number 45.
    template<auto Owner = nullptr> bool construct(Service item) {
        if (!stage(item.number(), item.progressBack)) return false;
        const auto block = storage(item.bytes, item.progressBack + 8);
        if (block) {
            arguments(item.input);
            if constexpr (Owner == nullptr) external(item.constructor, item.resume());
            else owned<Owner>(item.constructor, item.resume());
        }
        return publish(item, block);
    }
    bool nations() {
        if (!stage(4, 0x10348cdc)) return false;
        owned<try_modern_database>(0x100c3cb0, 0x10348ce0);
        if (!stage(5, 0x10348d54)) return false;
        owned<try_modern_key_nation>(0x10190180, 0x10348d58);
        if (!flag(c.r(3))) return missing(5, 0x207f, 0x10348d7c);
        const auto year = c.u16(date() + 2);
        const auto today = c.toc(-0x7b80);
        const auto bits = c.u8(date() + 4);
        c.put16(today + 2, year);
        c.put16(today, keep(4, Word(std::int16_t(c.u16(date())))));
        c.put8(today + 4, bits);
        if (!stage(6, 0x10348e58)) return false;
        owned<try_modern_key_nation>(0x10191c40, 0x10348e5c);
        if (!flag(c.r(3))) return missing(6, 0x2096, 0x10348e80);
        return true;
    }
    template<auto Owner = nullptr> void detach(int slot, Word entry, Word back, Word person) {
        c.set({{3, value(slot)}, {4, person}});
        if constexpr (Owner == nullptr) external(entry, back);
        else owned<Owner>(entry, back);
    }
    void clearManager(Word person) {
        const auto news = c.toc(-0x7bf0);
        c.put8(person + 0x6b, 0);
        c.set({{3, c.u32(news)}, {4, person}});
        owned<try_modern_news>(0x102cdc80, 0x1034911c);
        const auto reset = [&](Word target, Word back) {
            c.set({{3, value(-0x7a54)}, {4, 0}, {5, person}});
            owned<try_modern_human_manager>(target, back);
        };
        reset(0x10147fd0, 0x10349130);
        reset(0x10148340, 0x10349144);
        reset(0x101492d0, 0x10349158);
        detach<try_modern_contract_manager>(-0x7b7c, 0x1007fa30, 0x10349168, person);
        detach<try_modern_contract_manager>(-0x7b7c, 0x10084a80, 0x10349178, person);
        detach<try_modern_contract_manager>(-0x7b7c, 0x10084b10, 0x10349188, person);
        detach<try_modern_national_teams>(-0x7a64, 0x102b8180, 0x10349198, person);
        detach(-0x7b48, 0x10388cc0, 0x103491a8, person);
        detach(-0x7b48, 0x10388df0, 0x103491b8, person);
        c.put8(person + 0x6b, 0);
        for (Word offset : {0x28, 0x2c, 0x30}) c.put8(keep(8, c.u32(person + offset)), 0);
        c.set({{3, person + 0x34}, {4, 1}, {5, 0}, {6, 1966}, {7, Word(-1)}});
        owned<try_modern_date>(0x107158a0, 0x103491f0);
        c.put16(person + 0x5c, 1966);
        c.put32(person + 0x20, 0);
        c.put32(person + 0x24, 0);
        invoke<0x1073f900>(0x10349214, {manager.base, person, Word(-1)});
    }
    bool managers() {
        if (!construct<try_modern_tactics>({7, 0x10348f40, 0x5cc, -0x7a6c, 0x103acf80, 0x20ab}) ||
            !construct<try_modern_human_manager>({8, 0x10349044, 16, -0x7a54, 0x10145af0, 0x20c0})) return false;
        // Walk the reserved tail backwards even when fewer than sixteen
        // managers are active. The callbacks may replace the staff table.
        keep(13, 0);
        do {
            const auto count = value(-0x7be4);
            const auto base = keep(4, value(-0x7be0));
            const auto person = keep(14, base + (count - c.r(13) - 1) * 0x70);
            const auto status = c.u8(person + 0x6b);
            c.compare(0, status, 5);
            if (status == 5) clearManager(person);
            keep(13, c.r(13) + 1);
            c.compare(0, c.r(13), 16);
        } while (c.r(13) < 16);
        return true;
    }
    bool records() {
        return construct({9, 0x10349294, 0xe8, -0x7b1c, 0x1030eb80, 0x20fa}) && // scouts
               construct<try_modern_news>({10, 0x10349398, 0x14, -0x7bf0, 0x102cb930, 0x210f}) &&
               construct({11, 0x1034949c, 0x28a4, -0x7b54, 0x1048ebb0, 0x2124, Input::none}) &&
               construct({12, 0x1034959c, 0x714, -0x7a48, 0x104b3880, 0x2139, Input::none}) && // UEFA
               construct({13, 0x1034969c, 0x8c, -0x62e0, 0x10477d60, 0x214e, Input::none}) && // CONMEBOL
               construct({14, 0x1034979c, 0x18, -0x7b48, 0x10381110, 0x2163}) && // staff records
               construct<try_modern_match_stats>({15, 0x103498a0, 0x20, -0x7b4c, 0x1029e610, 0x2178, Input::capacity}) &&
               construct<try_modern_club_records>({16, 0x103499a8, 0x30, -0x7afc, 0x1000e6b0, 0x218d}) &&
               construct<try_modern_player_stats>({17, 0x10349aac, 0x48, -0x7b3c, 0x10301540, 0x21a2}) &&
               construct<try_modern_club_history>({18, 0x10349bb0, 0x10, -0x7ad4, 0x1000cbc0, 0x21b7});
    }
    bool competitions() {
        return construct<try_modern_host_country>({19, 0x10349cb4, 8, -0x7424, 0x1049ba30, 0x21cc, Input::none}) &&
               construct<try_modern_discipline>({20, 0x10349db4, 0x2c, -0x7aa4, 0x100de410, 0x21e1}) &&
               construct<try_modern_award_manager>({21, 0x10349eb8, 0xe0, -0x7bb4, 0x10436080, 0x21f6}) &&
               construct({22, 0x10349fbc, 12, -0x7ba4, 0x101094d0, 0x220a}) && // fines
               construct<try_modern_awol>({23, 0x1034a0c0, 16, -0x7b24, 0x100031b0, 0x221e}) &&
               construct<try_modern_dispute>({24, 0x1034a1c4, 8, -0x7484, 0x1070bd00, 0x2232}) &&
               construct({25, 0x1034a2c8, 0x1070, -0x7440, 0x106ffb40, 0x2245}) && // notes
               construct<try_modern_injury_unit>({26, 0x1034a3cc, 0x2c, -0x7ba0, 0x101840e0, 0x2259}) &&
               construct({27, 0x1034a4d0, 0x3c, -0x7a64, 0x102aadb0, 0x226e}) && // national teams
               construct<try_modern_virtual_staff>({28, 0x1034a5d4, 0x6c, -0x7b20, 0x1042fe10, 0x2283, Input::none}) &&
               construct<try_modern_stadium>({29, 0x1034a6d4, 0x1c, -0x742c, 0x104aef90, 0x2298, Input::none}) &&
               construct<try_modern_fix_man>({30, 0x1034a7d4, 0x1184, -0x7a60, 0x10487ff0, 0x22ad, Input::year});
    }
    bool rebuild() {
        if (!stage(31, 0x1034a8e4)) return false;
        owned<try_modern_key_nation>(0x10191cd0, 0x1034a8e8);
        if (!flag(c.r(3))) return missing(31, 0x22c1, 0x1034a90c);
        if (!stage(32, 0x1034a9cc)) return false;
        owned<try_modern_setup>(0x10354cb0, 0x1034a9d0);
        if (!flag(c.r(3))) return missing(32, 0x22d5, 0x1034a9f4);
        if (!construct<try_modern_squad_manager>({33, 0x1034aab4, 2, -0x7a98, 0x104aca50, 0x22ea}) ||
            !construct({34, 0x1034abb8, 0xa8, -0x7b34, 0x104aac20, 0x22ff})) return false;
        invoke<0x104aae40>(0x1034ac50, {c.r(13)});
        return true;
    }
    bool personnel() {
        return construct<try_modern_finance>({35, 0x1034acc4, 4, -0x7ab8, 0x100f84e0, 0x2317}) &&
               construct<try_modern_contract_manager>({36, 0x1034adc8, 0x3c, -0x7b7c, 0x10077ee0, 0x232c}) &&
               construct<try_modern_transfer_manager>({37, 0x1034aecc, 0xa7c, -0x7b40, 0x103df0d0, 0x2341}) &&
               construct<try_modern_player_regen>({38, 0x1034afd0, 0x60, -0x7b28, 0x102d8230, 0x2356}) &&
               construct<try_modern_manager_manager>({39, 0x1034b0d4, 0x1c, -0x79f0, 0x10193630, 0x236a}) &&
               construct<try_modern_media>({40, 0x1034b1d8, 0x18, -0x7b94, 0x10646d90, 0x237f}) &&
               construct<try_modern_fog_of_war>({41, 0x1034b2dc, 0x40, -0x7978, 0x106fd120, 0x2394}) &&
               construct<try_modern_officials_manager>({42, 0x1034b3e8, 0x10, -0x7428, 0x102d0a50, 0x23a9}) &&
               construct<try_modern_simulated_stats>({43, 0x1034b4ec, 8, -0x7444, 0x1036ff60, 0x23be}) &&
               construct<try_modern_weather>({44, 0x1034b5f0, 12, -0x7aac, 0x10432540, 0x23d3, Input::none}) &&
               construct<try_modern_training_manager>({45, 0x1034b6f0, 0x67bc, -0x7a7c, 0x103cfe50, 0x23e8});
    }
    bool finalizeServices() {
        if (!atLeast(0x1034b78c, 0x3e032)) {
            c.set({{13, 0}, {14, 0}});
            for (;;) {
                const auto count = std::int32_t(value(-0x7be4));
                c.compare(0, std::int32_t(c.r(14)), count);
                if (std::int32_t(c.r(14)) >= count) break;
                c.set(3, value(-0x7be0) + c.r(13));
                owned<try_modern_database>(0x100c2800, 0x1034b7b8);
                keep(13, c.r(13) + 0x70);
                keep(14, c.r(14) + 1);
            }
        }
        return construct({46, 0x1034b844, 12, -0x7570, 0x106a8a50, 0x2403, Input::option});
    }
    bool loadTables() {
        return extract() && header() && nations() && managers() && records() && competitions() && rebuild() &&
               personnel() && finalizeServices();
    }
};
} // namespace cm::aot::setup_start
