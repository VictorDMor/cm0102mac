#pragma once
#include "save_archive.hpp"
#include "staff_records_adapter.hpp"
#include "award_manager_adapter.hpp"
#include "awol_adapter.hpp"
#include "club_history_adapter.hpp"
#include "club_records_adapter.hpp"
#include "contract_manager_adapter.hpp"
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
#include "simulated_stats_adapter.hpp"
#include "squad_manager_adapter.hpp"
#include "stadium_adapter.hpp"
#include "tactics_adapter.hpp"
#include "training_manager_adapter.hpp"
#include "transfer_manager_adapter.hpp"

namespace cm::aot::setup_start {
struct WorldWriter : SaveArchive {
    using SaveArchive::SaveArchive;
    enum class Argument { filename, none, enabled };
    struct Stage {
        Word number, progressBack, diskBack;
    };
    Word prepareMemberCall(Stage stage, Argument argument) {
        // A one-argument service leaves r4 from progress untouched and
        // returns one instruction earlier than either two-argument form.
        if (argument == Argument::none) return stage.progressBack + 20;
        c.set(4, argument == Argument::enabled ? 1 : output());
        return stage.progressBack + 24;
    }
    template<auto Owner = nullptr>
    bool component(Stage stage, int slot, Word entry, Argument argument = Argument::filename) {
        if (!progress(stage.number, stage.progressBack, stage.diskBack)) return false;
        if (!present(keep(3, c.u32(c.toc(slot))))) return true;
        const auto back = prepareMemberCall(stage, argument);
        if constexpr (Owner == nullptr) external(entry, back);
        else owned<Owner>(entry, back);
        return true;
    }
    bool databaseTables() {
        if (!progress(5, 0x1034c9f0, 0x1034c988)) return false;
        const auto instance = keep(3, c.u32(c.toc(-0x7b54)));
        if (present(instance)) {
            const auto table = c.u32(instance);
            c.set(4, 1);
            c.set(12, c.u32(table + 0x24));
            external(0x10781320, 0x1034ca10);
            c.set(2, c.u32(at(0x14)));
        }
        return true;
    }
    bool records() {
        return component<try_modern_human_manager>({2, 0x1034c840, 0x1034c7d4}, -0x7a54, 0x1014b0a0) &&
               component({3, 0x1034c8d0, 0x1034c868}, -0x7b1c, 0x103109f0) && // scouts
               component<try_modern_news>({4, 0x1034c960, 0x1034c8f8}, -0x7bf0, 0x102ce320) &&
               databaseTables() &&
               component({6, 0x1034ca8c, 0x1034ca24}, -0x7a48, 0x104b74f0, Argument::none) && // UEFA
               component({7, 0x1034cb1c, 0x1034cab0}, -0x62e0, 0x10478c20, Argument::none) && // CONMEBOL
               component<try_modern_staff_records>({8, 0x1034cbac, 0x1034cb40}, -0x7b48, 0x10389270) && // staff records
               component<try_modern_match_stats>({9, 0x1034cc3c, 0x1034cbd4}, -0x7b4c, 0x102a0bd0) &&
               component<try_modern_player_stats>({10, 0x1034cccc, 0x1034cc64}, -0x7b3c, 0x103078a0) &&
               component<try_modern_club_history>({11, 0x1034cd5c, 0x1034ccf4}, -0x7ad4, 0x1000e060) &&
               component<try_modern_club_records>({12, 0x1034cdec, 0x1034cd84}, -0x7afc, 0x1001b120) &&
               component<try_modern_tactics>({13, 0x1034ce7c, 0x1034ce14}, -0x7a6c, 0x103b3290);
    }
    bool competitions() {
        return component<try_modern_host_country>({14, 0x1034cf0c, 0x1034cea4}, -0x7424, 0x1049e3d0, Argument::none) &&
               component<try_modern_discipline>({15, 0x1034cf9c, 0x1034cf30}, -0x7aa4, 0x100deda0) &&
               component<try_modern_award_manager>({16, 0x1034d02c, 0x1034cfc4}, -0x7bb4, 0x10436f60) &&
               component({17, 0x1034d0b4, 0x1034d054}, -0x7ba4, 0x101098d0) && // fines
               component<try_modern_awol>({18, 0x1034d144, 0x1034d0dc}, -0x7b24, 0x100036e0) &&
               component<try_modern_dispute>({19, 0x1034d1d4, 0x1034d16c}, -0x7484, 0x1070c040) &&
               component({20, 0x1034d264, 0x1034d1fc}, -0x7440, 0x106fff90) && // notes
               component<try_modern_injury_unit>({21, 0x1034d2f4, 0x1034d28c}, -0x7ba0, 0x10184e60) &&
               component<try_modern_national_teams>({22, 0x1034d384, 0x1034d31c}, -0x7a64, 0x102b96e0) &&
               component<try_modern_stadium>({23, 0x1034d414, 0x1034d3ac}, -0x742c, 0x104afa30, Argument::none) &&
               component<try_modern_fix_man>({24, 0x1034d4a4, 0x1034d438}, -0x7a60, 0x1048a580, Argument::enabled);
    }
    bool keyNations() {
        if (!progress(25, 0x1034d534, 0x1034d4cc)) return false;
        owned<try_modern_key_nation>(0x10191ee0, 0x1034d538);
        if (flag(c.r(3))) return true;
        stop({0x26b8, 0x158, 0x58, 0x1034d558});
        return false;
    }
    bool knowledge() {
        if (!progress(30, 0x1034d854, 0x1034d7ec)) return false;
        if (present(keep(3, c.u32(media)))) {
            c.set(4, output());
            owned<try_modern_media>(0x10647420, 0x1034d868);
        }
        if (!progress(31, 0x1034d8e4, 0x1034d878)) return false;
        // The original tests the media cell again, even when knowledge
        // has a different lifetime. The knowledge pointer may be null.
        if (present(c.u32(media))) {
            c.set({{3, c.u32(c.toc(-0x7978))}, {4, output()}});
            owned<try_modern_fog_of_war>(0x106fd6d0, 0x1034d900);
        }
        return true;
    }
    bool staff() {
        return component<try_modern_contract_manager>({26, 0x1034d614, 0x1034d5ac}, -0x7b7c, 0x10093030) &&
               component<try_modern_finance>({27, 0x1034d6a4, 0x1034d63c}, -0x7ab8, 0x100f9c50) &&
               component<try_modern_transfer_manager>({28, 0x1034d734, 0x1034d6cc}, -0x7b40, 0x103e1220) &&
               component<try_modern_player_regen>({29, 0x1034d7c4, 0x1034d75c}, -0x7b28, 0x102ea870) &&
               knowledge() &&
               component<try_modern_manager_manager>({32, 0x1034d97c, 0x1034d910}, -0x79f0, 0x10194380) &&
               component<try_modern_officials_manager>({33, 0x1034da0c, 0x1034d9a4}, -0x7428, 0x102d11d0) &&
               component<try_modern_simulated_stats>({34, 0x1034da9c, 0x1034da34}, -0x7444, 0x10372040) &&
               component<try_modern_training_manager>({35, 0x1034db2c, 0x1034dac4}, -0x7a7c, 0x103d0560) &&
               component<try_modern_squad_manager>({36, 0x1034dbbc, 0x1034db54}, -0x7a98, 0x104accf0);
    }
    bool attachments() {
        if (!progress(37, 0x1034dc4c, 0x1034dbe4)) return false;
        const auto raw = option(uncompressed);
        c.set({{3, output()}, {4, temp()}, {5, pool + 0x1246}, {6, kind}, {7, raw ? 3u : 4u}});
        owned<try_modern_zipdir>(0x107485f0, raw ? 0x1034dc74 : 0x1034dd04);
        if (flag(c.r(3))) return true;
        if (raw) explain({0x2790, 0x1cc0, 0x138, 0x50, 0x1034dc94});
        else explain({0x2798, 0x1cc0, 0x118, 0x48, 0x1034dd24});
        return false;
    }
    void publish() {
        auto& s = c.s;
        keep(17, 3);
        c.compare(0, 3, 2);
        c.set(3, c.u32(c.toc(-0x7414)));
        owned<try_modern_hall_of_fame>(0x10141990, 0x1034dda4);
        invoke<0x10355d60>(0x1034ddac, {output()});
        const bool replace = option(staged);
        if (s.platform) s.platform->quick_save_write_mode(s);
        if (replace) {
            if (flag(invoke<0x10739d60>(0x1034ddc4, {path})) && !unlink(path, 0x1034ddd4))
                explain({0x27b5, 0x1cf5, 0xf8, 0x40, 0x1034ddf4}, 0x1d15, 0x1d25);
            c.set({{3, output()}, {4, path}});
            service<0x107766c0, try_modern_file_controller, file_controller_entries>(
                0x1034de50, s.file_controller_original, s.file_controller_entry_original,
                s.file_controller_original_resume, s.file_controller_observer);
        }
        // The platform needs the rename result before the original sets
        // its saved markers. The final transaction may still veto success.
        if (s.platform) s.platform->quick_save_write_renamed(s);
        const auto year = c.u16(today + 2);
        const auto day = keep(5, Word(std::int32_t(std::int16_t(c.u16(today)))));
        c.put16(c.toc(-0x63c8) + 2, year);
        const auto previous = load(4, -0x63c8);
        const auto saved = load(8, -0x63c0);
        const auto dirty = load(6, -0x6434);
        const auto flags = c.u8(today + 4);
        c.put16(previous, day);
        c.set({{7, 0}, {9, 1}});
        c.put8(saved, 1);
        c.put8(dirty, 0);
        c.put8(previous + 4, flags);
    }
    bool serialize() {
        if (!prepare() || !header() || !records() || !competitions() || !keyNations() || !staff() || !attachments())
            return false;
        publish();
        return true;
    }
    void run() {
        begin();
        c.set(3, serialize());
        if (c.s.platform) c.s.platform->quick_save_write_end(c.s);
        finish<13>(0x1790, c.r(3));
    }
};
inline void saveWorld(State& s, Port* port) {
    if (s.platform && !s.platform->quick_save_write_begin(s)) {
        guest::Cpu c(s);
        c.set(3, 0);
        c.finish();
        return;
    }
    WorldWriter(s, 0x1034ba30, port).run();
}
} // namespace cm::aot::setup_start
