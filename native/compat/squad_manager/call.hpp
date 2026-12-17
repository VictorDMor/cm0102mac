#pragma once
#include "squad_manager_adapter.hpp"
#include "engine/squad_manager/numbers.hpp"
#include "compat/runtime/native_call.hpp"
#include "compat/runtime/source_alert.hpp"
#include "contract_manager_adapter.hpp"
#include "database_adapter.hpp"
#include "database_detail.hpp"
#include "zipdir_adapter.hpp"

namespace cm::aot::squad_manager {
using Word = std::uint32_t;
namespace rules = cm::engine::squad_manager;
namespace slot {
inline constexpr int text = -0x46fc, first_name = -0x46f4, second_name = -0x46f8;
inline constexpr int message = -0x7ba8, running = -0x7bac, current_contract = -0x7b78, contracts = -0x7b7c,
                     people = -0x7be4;
inline constexpr int leagues = -0x7b5c, league_count = -0x7b60, date = -0x7b80, manager = -0x7a98;
inline constexpr int first = -0x7a30, second = -0x7a4c, third = -0x7a2c, news = -0x7bf0, staff = -0x7be0;
inline constexpr int buffer = -0x7bb8, competitions = -0x7bbc;
} // namespace slot
struct Person {
    static constexpr Word player = database::person::player, role = 0x62, number = 0xe, registration = 0x6d,
                          bytes = 0x70;
};
struct Club {
    static constexpr Word competition = 0x14, league = 0x30;
};
struct Contract {
    static constexpr Word club = database::contract::club_index, status = 0x38, number = 0x40;
};
struct League {
    Word address;
    static constexpr Word flags = 0x4c;
};
class Call final : public compat::NativeCall {
public:
    using NativeCall::NativeCall;
    void manager(Word entry, Word back) {
        const auto& d = squad_manager_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_squad_manager>(entry, back, d.resume == entry, d.observer);
    }
    void archive(Word entry, Word back) {
        const auto& d = zipdir_diagnostics(static_cast<const State&>(cpu.s));
        member<try_modern_zipdir>(entry, back, d.resume == entry, d.observer);
    }
    void alert(Word pool, Word message, compat::AlertSite site) {
        compat::source_alert(*this, pool, message, site, {0x49, 0x5b, 0x68});
    }
    bool byte(unsigned reg) {
        cpu.set(0, Word(std::int8_t(cpu.r(reg))));
        record(cpu.r(0));
        return cpu.r(0) != 0;
    }
    bool numbers(League league) {
        cpu.set(0, cpu.u8(league.address + League::flags));
        cpu.set(0, rules::numbering_flag(cpu.r(0)));
        record(cpu.r(0));
        return cpu.r(0) != 0;
    }
};
} // namespace cm::aot::squad_manager
