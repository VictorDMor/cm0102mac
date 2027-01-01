#pragma once
#include "launch.hpp"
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
#include "virtual_staff_adapter.hpp"
#include "weather_adapter.hpp"

namespace cm::aot::setup_start::objects {
// Both forms of world construction reserve the same objects. Additional
// arguments account for the distance from the progress return to the
// constructor return. The slot receives the allocation, not the return value.
enum class Input : Word { none = 0x14, archive = 0x18, capacity = 0x1c, year = 0x24, option = 0x20 };
template<auto Owner = nullptr> struct Object {
    Word bytes;
    int slot;
    Word constructor;
    Input input = Input::archive;
    Word resume(Word progressBack) const { return progressBack + Word(input); }
    bool checksMedia() const { return slot == -0x7978; }
};

inline constexpr Object<try_modern_tactics> tactics{0x5cc, -0x7a6c, 0x103acf80};
inline constexpr Object<try_modern_human_manager> humanManager{16, -0x7a54, 0x10145af0};
inline constexpr Object<> scouts{0xe8, -0x7b1c, 0x1030eb80};
inline constexpr Object<try_modern_news> news{0x14, -0x7bf0, 0x102cb930};
inline constexpr Object<> friendlies{0x28a4, -0x7b54, 0x1048ebb0, Input::none};
inline constexpr Object<> uefa{0x714, -0x7a48, 0x104b3880, Input::none};
inline constexpr Object<> conmebol{0x8c, -0x62e0, 0x10477d60, Input::none};
inline constexpr Object<try_modern_staff_records> staffRecords{0x18, -0x7b48, 0x10381110};
inline constexpr Object<try_modern_match_stats> matchStats{0x20, -0x7b4c, 0x1029e610, Input::capacity};
inline constexpr Object<try_modern_club_records> clubRecords{0x30, -0x7afc, 0x1000e6b0};
inline constexpr Object<try_modern_player_stats> playerStats{0x48, -0x7b3c, 0x10301540};
inline constexpr Object<try_modern_club_history> clubHistory{0x10, -0x7ad4, 0x1000cbc0};
inline constexpr Object<try_modern_host_country> hostCountry{8, -0x7424, 0x1049ba30, Input::none};
inline constexpr Object<try_modern_discipline> discipline{0x2c, -0x7aa4, 0x100de410};
inline constexpr Object<try_modern_award_manager> awardManager{0xe0, -0x7bb4, 0x10436080};
inline constexpr Object<> fines{12, -0x7ba4, 0x101094d0};
inline constexpr Object<try_modern_awol> awol{16, -0x7b24, 0x100031b0};
inline constexpr Object<try_modern_dispute> dispute{8, -0x7484, 0x1070bd00};
inline constexpr Object<> notes{0x1070, -0x7440, 0x106ffb40};
inline constexpr Object<try_modern_injury_unit> injuryUnit{0x2c, -0x7ba0, 0x101840e0};
inline constexpr Object<> nationalTeams{0x3c, -0x7a64, 0x102aadb0};
inline constexpr Object<try_modern_virtual_staff> virtualStaff{0x6c, -0x7b20, 0x1042fe10, Input::none};
inline constexpr Object<try_modern_stadium> stadium{0x1c, -0x742c, 0x104aef90, Input::none};
inline constexpr Object<try_modern_fix_man> fixMan{0x1184, -0x7a60, 0x10487ff0, Input::year};
inline constexpr Object<try_modern_squad_manager> squadManager{2, -0x7a98, 0x104aca50};
inline constexpr Object<> postSquad{0xa8, -0x7b34, 0x104aac20};
inline constexpr Object<try_modern_finance> finance{4, -0x7ab8, 0x100f84e0};
inline constexpr Object<try_modern_contract_manager> contractManager{0x3c, -0x7b7c, 0x10077ee0};
inline constexpr Object<try_modern_transfer_manager> transferManager{0xa7c, -0x7b40, 0x103df0d0};
inline constexpr Object<try_modern_player_regen> playerRegen{0x60, -0x7b28, 0x102d8230};
inline constexpr Object<try_modern_manager_manager> managerManager{0x1c, -0x79f0, 0x10193630};
inline constexpr Object<try_modern_media> media{0x18, -0x7b94, 0x10646d90};
inline constexpr Object<try_modern_fog_of_war> fogOfWar{0x40, -0x7978, 0x106fd120};
inline constexpr Object<try_modern_officials_manager> officialsManager{0x10, -0x7428, 0x102d0a50};
inline constexpr Object<try_modern_simulated_stats> simulatedStats{8, -0x7444, 0x1036ff60};
inline constexpr Object<try_modern_weather> weather{12, -0x7aac, 0x10432540, Input::none};
inline constexpr Object<try_modern_training_manager> trainingManager{0x67bc, -0x7a7c, 0x103cfe50};
inline constexpr Object<> finalOption{12, -0x7570, 0x106a8a50, Input::option};
} // namespace cm::aot::setup_start::objects
