// ENG_PRM.CPP: routed, they run in production (the old eng_prm module was deleted on 2026-12-03).
LEAGUE_ENGINE_ROUTINE(0x10529840, 0x10529b7c, R3, "8865ca484ddfe02a", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::england::premier_league, c.r(3), c.r(4), c.r(5))); })  // SETUP
LEAGUE_ENGINE_ROUTINE(0x10529b80, 0x10529c14, R3, "931a371aa5c5be4b", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::england::premier_league, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x10529c20, 0x1052bbc0, R3, "8b16c09641d99859", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::england::premier_league, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x1052bbc0, 0x1052bd5c, R3, "1ed1eb6d534478c2", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::england::premier_league, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x1052bd60, 0x1052be10, R3, "56bffb4e9737bdf8", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::england::premier_league, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x1052be10, 0x1052c188, NONE, "26119a64c4e37587", [](Cpu& c) { league_engine::new_season(c, league_engine::england::premier_league, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x1052c190, 0x1052c41c, NONE, "4cb7a882de1cbd7f", [](Cpu& c) { league_engine::exchange_with_unplayed(c, league_engine::england::premier_league, c.r(3), false); })  // without the Conference
LEAGUE_ENGINE_ROUTINE(0x1052c420, 0x1052c768, NONE, "70ef8a2c8e01f084", [](Cpu& c) { league_engine::exchange_with_unplayed(c, league_engine::england::premier_league, c.r(3), true); })  // with the Conference
LEAGUE_ENGINE_ROUTINE(0x1052c770, 0x1052c9c8, NONE, "27e6f6bd27494a66", [](Cpu& c) { league_engine::link_divisions(c, league_engine::england::premier_league, c.r(3), c.r(4)); })  // +0xb8
