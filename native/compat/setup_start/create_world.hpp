#pragma once
#include "create_services.hpp"
#include "game_unit_adapter.hpp"

namespace cm::aot::setup_start {
struct WorldBuilder : NewWorldServices {
    using NewWorldServices::NewWorldServices;
    bool build(Port* port) {
        if (!prepareDatabase()) return false;
        clubRows(prepareStaff());
        attachTeams();
        startProgress();
        if (!records() || !competitions(port) || !contracts() || !finishServices()) return false;
        keep(14, 3);
        c.compare(0, 3, 2);
        owned<try_modern_game_unit>(0x10119070, 0x10346b84);
        const auto ready = load(3, -0x79e4);
        keep(5, 1);
        const auto saved = load(4, -0x63c0);
        c.put8(ready, 1);
        keep(3, pool + 0xdd);
        c.put8(saved, 0);
        invoke<0x10739d60>(0x10346ba4);
        return true;
    }
    void run(Port* port) {
        begin();
        finish<13>(0xc90, build(port));
    }
};
inline void createWorld(State& s, Port* port) {
    WorldBuilder(s, 0x10343630, port).run(port);
}
} // namespace cm::aot::setup_start
