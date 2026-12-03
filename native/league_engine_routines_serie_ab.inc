// Serie A and B (ITA_SER_A.CPP, ITA_SER_B.CPP): the league engine with their profiles (league_engine_italy.cpp).
// Drafts until the checker passes them. The comment after a virtual is its vtable slot.
// ITA_SER_A.CPP
LEAGUE_ENGINE_ROUTINE(0x105413d0, 0x10541714, R3, "5cb4d871e9d6f011", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::italy::serie_a, c.r(3), c.r(4), c.r(5))); })  // SETUP 0x103526a0
LEAGUE_ENGINE_ROUTINE(0x10541720, 0x105417b4, R3, "8ea7c0b8445c5b6e", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::italy::serie_a, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x105417c0, 0x10542b00, R3, "33cc2071971b870f", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::italy::serie_a, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x10542b00, 0x10542c74, R3, "c98f1ee8838b31b6", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::italy::serie_a, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x10542c80, 0x10542d64, R3, "5491523f2ec3f318", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::italy::serie_a, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10542d70, 0x105431d8, NONE, "acc8a3063103048a", [](Cpu& c) { league_engine::new_season(c, league_engine::italy::serie_a, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x105431e0, 0x1054329c, NONE, "40c2e940e6d7d183", [](Cpu& c) { league_engine::advance_stage(c, league_engine::italy::serie_a, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x105432a0, 0x10543774, NONE, "6c6d1fc208989ea0", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::italy::serie_a, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x10543780, 0x10543c10, R3, "107a8c85c73d0626", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::italy::serie_a, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x10543c10, 0x10543e68, NONE, "d5e776ac38f85468", [](Cpu& c) { league_engine::exchange_with_unplayed(c, league_engine::italy::serie_a, c.r(3), false); })
LEAGUE_ENGINE_ROUTINE(0x10543e70, 0x10544120, NONE, "d194905d0f7904f6", [](Cpu& c) { league_engine::exchange_with_unplayed(c, league_engine::italy::serie_a, c.r(3), true); })
LEAGUE_ENGINE_ROUTINE(0x10544120, 0x10544424, NONE, "ee94e5ab4fd495ca", [](Cpu& c) { league_engine::link_divisions(c, league_engine::italy::serie_a, c.r(3)); })  // +0xb8
LEAGUE_ENGINE_ROUTINE(0x10544430, 0x105445a0, NONE, "c3dc008a4e3e6d57", [](Cpu& c) { league_engine::regroup(c, league_engine::italy::serie_a, c.r(3), false); })
LEAGUE_ENGINE_ROUTINE(0x105445a0, 0x10544704, NONE, "09322db8b5c7265a", [](Cpu& c) { league_engine::regroup(c, league_engine::italy::serie_a, c.r(3), true); })
LEAGUE_ENGINE_ROUTINE(0x10544710, 0x10544a8c, R3, "7cf5d2e35525c2ad", [](Cpu& c) { c.set(3, league_engine::daily_update(c, league_engine::italy::serie_a, c.r(3), c.r(4), c.r(5))); })  // +0x1c
LEAGUE_ENGINE_ROUTINE(0x10544a90, 0x10544b74, NONE, "599c79ff66a41a36", [](Cpu& c) { league_engine::sort_tied_clubs(c, league_engine::italy::serie_a, c.r(3), c.r(4)); })
LEAGUE_ENGINE_ROUTINE(0x10544b80, 0x10544bb4, R3, "a58e4534a0e33dca", [](Cpu& c) { c.set(3, league_engine::load_extra(c, league_engine::italy::serie_a, c.r(3), c.r(4))); })  // +0x28
LEAGUE_ENGINE_ROUTINE(0x10544bc0, 0x10544bf0, NONE, "a9bd6bbb9f304df9", [](Cpu& c) { league_engine::save_extra(c, league_engine::italy::serie_a, c.r(3), c.r(4)); })  // +0x2c
LEAGUE_ENGINE_ROUTINE(0x10544bf0, 0x1054820c, NONE, "1563376b46f128e4", [](Cpu& c) { league_engine::preset_fixtures(c, league_engine::italy::serie_a, c.r(3)); })
// ITA_SER_B.CPP
LEAGUE_ENGINE_ROUTINE(0x10548240, 0x10548584, R3, "b7aa0f1c67ba2ab3", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::italy::serie_b, c.r(3), c.r(4), c.r(5))); })  // SETUP 0x103526a0
LEAGUE_ENGINE_ROUTINE(0x10548590, 0x10548624, R3, "4d61c422b3baeebe", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::italy::serie_b, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x10548630, 0x10549be0, R3, "e55dc42adb0f42b1", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::italy::serie_b, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x10549be0, 0x10549d40, R3, "28ffba51f5d9318b", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::italy::serie_b, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x10549d40, 0x10549e28, R3, "fa7498c29c6584e1", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::italy::serie_b, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10549e30, 0x1054a0bc, NONE, "59424201e72a500d", [](Cpu& c) { league_engine::new_season(c, league_engine::italy::serie_b, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x1054a0c0, 0x1054a17c, NONE, "76348a2b042a93fc", [](Cpu& c) { league_engine::advance_stage(c, league_engine::italy::serie_b, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x1054a180, 0x1054a46c, NONE, "a44987cda57e4f30", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::italy::serie_b, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x1054a470, 0x1054a8e4, R3, "9975245ca53e127e", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::italy::serie_b, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x1054a8f0, 0x1054aa6c, R3, "2a7af5fad2a09d8c", [](Cpu& c) { c.set(3, league_engine::daily_update(c, league_engine::italy::serie_b, c.r(3), c.r(4), c.r(5))); })  // +0x1c
LEAGUE_ENGINE_ROUTINE(0x1054aa70, 0x1054ab54, NONE, "d3cfdfe158f06d82", [](Cpu& c) { league_engine::sort_tied_clubs(c, league_engine::italy::serie_b, c.r(3), c.r(4)); })
LEAGUE_ENGINE_ROUTINE(0x1054ab60, 0x1054ab94, R3, "8b3307ad229bd113", [](Cpu& c) { c.set(3, league_engine::load_extra(c, league_engine::italy::serie_b, c.r(3), c.r(4))); })  // +0x28
LEAGUE_ENGINE_ROUTINE(0x1054aba0, 0x1054abd0, NONE, "9aaaad9d5b637ee0", [](Cpu& c) { league_engine::save_extra(c, league_engine::italy::serie_b, c.r(3), c.r(4)); })  // +0x2c
LEAGUE_ENGINE_ROUTINE(0x1054abd0, 0x1054eea4, NONE, "de9a9e3d54545f51", [](Cpu& c) { league_engine::preset_fixtures(c, league_engine::italy::serie_b, c.r(3)); })
