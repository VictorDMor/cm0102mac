#pragma once
#include "launch.hpp"
#include "staff_records_adapter.hpp"
#include "allocator_adapter.hpp"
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
#include "match_day_adapter.hpp"
#include "match_eng_adapter.hpp"
#include "match_stats_adapter.hpp"
#include "media_adapter.hpp"
#include "news_adapter.hpp"
#include "officials_manager_adapter.hpp"
#include "player_regen_adapter.hpp"
#include "player_stats_adapter.hpp"
#include "setup_adapter.hpp"
#include "simulated_stats_adapter.hpp"
#include "stadium_adapter.hpp"
#include "tactics_adapter.hpp"
#include "training_manager_adapter.hpp"
#include "transfer_manager_adapter.hpp"
#include "utils_adapter.hpp"
#include "virtual_staff_adapter.hpp"
#include "weather_adapter.hpp"

namespace cm::aot::setup_start {
// The first group of service cells is captured before any callbacks.
// Later services reload their cell after destruction, even for the clear.
struct WorldRelease : Launch {
    using Launch::Launch;
    bool acquire(Word cell) { return present(keep(3, c.u32(cell))); }

    template<auto Owner = nullptr> void destroy(Word entry, Word back) {
        c.set(4, 1);
        if constexpr (Owner == nullptr) external(entry, back);
        else owned<Owner>(entry, back);
    }
    template<auto Owner = nullptr> void captured(Word cell, Word entry, Word back) {
        if (!acquire(cell)) return;
        destroy<Owner>(entry, back);
        c.put32(cell, 0);
    }
    void clear(int slot) { c.put32(load(3, slot), 0); }
    template<auto Owner = nullptr> void release(int slot, Word entry, Word back) {
        if (!acquire(load(3, slot))) return;
        destroy<Owner>(entry, back);
        clear(slot);
    }
    void virtualRelease(int slot, Word back) {
        if (!acquire(load(3, slot))) return;
        const auto methods = keep(12, c.u32(c.r(3)));
        c.set(4, 1);
        c.set(12, c.u32(methods + 8));
        external(0x10781320, back);
        c.set(2, c.u32(c.sp() + 0x14));
        clear(slot);
    }
    void releaseBuffer(int slot, Word back) {
        if (!acquire(load(3, slot))) return;
        auto& s = c.s;
        service<0x10775170, try_modern_allocator, allocator_entries>(
            back, s.allocator_original, s.allocator_entry_original, s.allocator_original_resume, s.allocator_observer);
        clear(slot);
    }
    void releaseStorage() {
        if (!acquire(load(3, -0x7a98))) return;
        auto& s = c.s;
        service<0x107735a0, try_modern_cpp_object_storage, cpp_object_storage_entries>(
            0x1034e2f8, s.cpp_object_storage_original, s.cpp_object_storage_entry_original,
            s.cpp_object_storage_original_resume, s.cpp_object_storage_observer);
        clear(-0x7a98);
    }

    void releaseServices() {
        virtualRelease(-0x7b54, 0x1034e120);
        release(-0x7a64, 0x102aaf70, 0x1034e148); // national teams
        release<try_modern_virtual_staff>(-0x7b20, 0x10430030, 0x1034e16c);
        release(-0x7a48, 0x104b3af0, 0x1034e190); // European seeding
        release(-0x62e0, 0x10477ff0, 0x1034e1b4); // South American seeding
        release<try_modern_staff_records>(-0x7b48, 0x10381580, 0x1034e1d8); // staff records
        release<try_modern_match_stats>(-0x7b4c, 0x1029e970, 0x1034e1fc);
        release<try_modern_player_stats>(-0x7b3c, 0x103023e0, 0x1034e220);
        release<try_modern_host_country>(-0x7424, 0x1049bc00, 0x1034e244);
        release<try_modern_fix_man>(-0x7a60, 0x104883b0, 0x1034e268);
        release<try_modern_human_manager>(-0x7a54, 0x10145ea0, 0x1034e28c);
        release(-0x7b1c, 0x1030ef80, 0x1034e2b0); // scouts
        release<try_modern_news>(-0x7bf0, 0x102cbb70, 0x1034e2d4);
        releaseStorage();
        virtualRelease(-0x7b34, 0x1034e328);
        release<try_modern_contract_manager>(-0x7b7c, 0x10078350, 0x1034e350);
        release<try_modern_finance>(-0x7ab8, 0x100f8720, 0x1034e374);
        releaseBuffer(-0x7b9c, 0x1034e394);
        releaseBuffer(-0x7984, 0x1034e3b4);
        releaseBuffer(-0x765c, 0x1034e3d4);
        releaseBuffer(-0x7458, 0x1034e3f4);
        releaseBuffer(-0x7454, 0x1034e414);
        release<try_modern_player_regen>(-0x7b28, 0x102d85c0, 0x1034e438);
        release<try_modern_officials_manager>(-0x7428, 0x102d0dc0, 0x1034e45c);
        release<try_modern_simulated_stats>(-0x7444, 0x10370db0, 0x1034e480);
        release<try_modern_weather>(-0x7aac, 0x10432690, 0x1034e4a4);
        release(-0x7570, 0x106a8f60, 0x1034e4c8);
    }
    void reset() {
        c.set(3, c.toc(-0x4e18) + 0x1246);
        owned<try_modern_utils>(0x10747260, 0x1034e4e0);
        releaseBuffer(-0x7580, 0x1034e4f4);
        owned<try_modern_database>(0x100a4e50, 0x1034e504);
        c.set({{3, c.toc(-0x7b80)}, {4, 1}, {5, 0}, {6, 2001}, {7, Word(-1)}});
        owned<try_modern_date>(0x107158a0, 0x1034e51c);
        const auto first = load(6, -0x79ec);
        const auto second = load(5, -0x79e4);
        const auto started = load(4, -0x63c0);
        c.put8(first, 0);
        c.put8(second, 0);
        c.put8(started, 0);
    }
    void run() {
        save<13>();
        manager.base = load(13, -0x7bb0);
        const auto resetScreens = keep(14, c.r(3));
        const auto training = load(15, -0x7a7c);
        const auto media = load(16, -0x7b94);
        c.set(3, manager.base);
        const auto transfers = load(17, -0x7b40);
        const auto stadiums = load(18, -0x742c);
        const auto injuries = load(19, -0x7ba0);
        const auto service20 = load(20, -0x7440);
        const auto disputes = load(21, -0x7484);
        const auto absences = load(22, -0x7b24);
        const auto service23 = load(23, -0x7ba4);
        const auto awards = load(24, -0x7bb4);
        const auto discipline = load(25, -0x7aa4);
        const auto history = load(26, -0x7ad4);
        const auto records = load(27, -0x7afc);
        const auto tactics = load(28, -0x7a6c);
        const auto managers = load(29, -0x79f0);
        const auto fog = load(30, -0x7978);
        const auto day = load(31, -0x7420);
        push(0x90);
        owned<try_modern_screen_manager>(0x1073f4e0, 0x1034df04);
        if (flag(resetScreens)) {
            c.set(3, manager.base);
            owned<try_modern_screen_manager>(0x1073c4e0, 0x1034df14);
        }
        owned<try_modern_match_eng>(0x101fee90, 0x1034df18);
        captured<try_modern_match_day>(day, 0x101cb780, 0x1034df2c);
        owned<try_modern_setup>(0x10354e60, 0x1034df38);
        owned<try_modern_key_nation>(0x10191e20, 0x1034df3c);
        captured<try_modern_media>(media, 0x10646e00, 0x1034df50);
        captured<try_modern_fog_of_war>(fog, 0x106fd230, 0x1034df6c);
        captured<try_modern_manager_manager>(managers, 0x10193a20, 0x1034df88);
        captured<try_modern_club_history>(history, 0x1000cf20, 0x1034dfa4);
        captured<try_modern_club_records>(records, 0x1000ea50, 0x1034dfc0);
        captured<try_modern_tactics>(tactics, 0x103af060, 0x1034dfdc);
        captured<try_modern_discipline>(discipline, 0x100de660, 0x1034dff8);
        captured<try_modern_training_manager>(training, 0x103d0000, 0x1034e014);
        captured<try_modern_award_manager>(awards, 0x104362d0, 0x1034e030);
        captured<try_modern_transfer_manager>(transfers, 0x103df570, 0x1034e04c);
        captured<try_modern_injury_unit>(injuries, 0x10184310, 0x1034e068);
        captured(service23, 0x101095e0, 0x1034e084);
        captured<try_modern_awol>(absences, 0x10003300, 0x1034e0a0);
        captured<try_modern_dispute>(disputes, 0x1070bde0, 0x1034e0bc);
        captured(service20, 0x106ffbf0, 0x1034e0d8);
        captured<try_modern_stadium>(stadiums, 0x104af160, 0x1034e0f4);
        releaseServices();
        reset();
        finish<13>(0x90, 1);
    }
};
inline void releaseWorld(State& s, Port* port) { WorldRelease(s, 0x1034dea0, port).run(); }
} // namespace cm::aot::setup_start
