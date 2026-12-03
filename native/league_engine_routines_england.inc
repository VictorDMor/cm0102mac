// The English leagues ENG_SECOND.CPP and ENG_THIRD.CPP: the league engine with their profiles (league_engine_england.cpp). Routed:
// they run in production. The comment after a virtual is its vtable slot.
// ENG_SECOND.CPP
LEAGUE_ENGINE_ROUTINE(0x1052c9d0, 0x1052ccfc, R3, "15dbd625605d847f", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::england::second_division, c.r(3), c.r(4), c.r(5))); })  // SETUP
LEAGUE_ENGINE_ROUTINE(0x1052cd00, 0x1052ce04, R3, "f62e2495ea81c021", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::england::second_division, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x1052ce10, 0x1052e770, R3, "d856d93b3cf12dfe", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::england::second_division, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x1052e770, 0x1052e908, R3, "a0a5756c5935ff9d", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::england::second_division, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x1052e910, 0x1052e9dc, R3, "71d022424b1bb7c9", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::england::second_division, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x1052e9e0, 0x1052ec78, NONE, "c226bfc8f59c7871", [](Cpu& c) { league_engine::new_season(c, league_engine::england::second_division, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x1052ec80, 0x1052ed3c, NONE, "7f8bc23e208251ef", [](Cpu& c) { league_engine::advance_stage(c, league_engine::england::second_division, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x1052ed40, 0x1052ef24, NONE, "d3973a6672264ffa", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::england::second_division, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x1052ef30, 0x1052f0ac, R3, "5c9779c62695ffa8", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::england::second_division, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x1052f0b0, 0x1052f188, NONE, "f2d1df4e088e6dbd", [](Cpu& c) { league_engine::describe_fixture(c, league_engine::england::second_division, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
LEAGUE_ENGINE_ROUTINE(0x1052f190, 0x1052f2f4, NONE, "60555c77f06fd530", [](Cpu& c) { league_engine::result_points(c, league_engine::england::second_division, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
// ENG_THIRD.CPP
LEAGUE_ENGINE_ROUTINE(0x1052f300, 0x1052f644, R3, "a8c63e8addf799b4", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::england::third_division, c.r(3), c.r(4), c.r(5))); })  // SETUP
LEAGUE_ENGINE_ROUTINE(0x1052f650, 0x1052f754, R3, "0126d545c56fecab", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::england::third_division, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x1052f760, 0x105310c0, R3, "b36cd10c90bea512", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::england::third_division, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x105310c0, 0x10531258, R3, "63cf3f523e0144e9", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::england::third_division, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x10531260, 0x10531348, R3, "d08f89da96aa0f99", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::england::third_division, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10531350, 0x105315e8, NONE, "81ca51f2da250274", [](Cpu& c) { league_engine::new_season(c, league_engine::england::third_division, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x105315f0, 0x105316ac, NONE, "46bd8fe8dab3fef1", [](Cpu& c) { league_engine::advance_stage(c, league_engine::england::third_division, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x105316b0, 0x10531894, NONE, "041ae66148bb7087", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::england::third_division, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x105318a0, 0x10531a1c, R3, "a34fa1b6963d59bb", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::england::third_division, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x10531a20, 0x10531af8, NONE, "077a2511e4cc4c0f", [](Cpu& c) { league_engine::describe_fixture(c, league_engine::england::third_division, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
LEAGUE_ENGINE_ROUTINE(0x10531b00, 0x10531c64, NONE, "ee167cae11e43c7e", [](Cpu& c) { league_engine::result_points(c, league_engine::england::third_division, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
