// ENG_CONF.CPP and ENG_FIRST.CPP: routed, they run in production (their old modules were deleted on 2026-12-03).
// ENG_CONF.CPP
LEAGUE_ENGINE_ROUTINE(0x10524600, 0x10524940, R3, "9ee4aa53a4e110f5", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::england::conference, c.r(3), c.r(4), c.r(5))); })  // SETUP
LEAGUE_ENGINE_ROUTINE(0x10524940, 0x10524a44, R3, "23ecfad50a86fd48", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::england::conference, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x10524a50, 0x105262e8, R3, "48e59ef0c26548be", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::england::conference, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x105262f0, 0x10526460, R3, "c995848ac00f2a77", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::england::conference, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x10526460, 0x1052651c, R3, "d51997a21f244011", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::england::conference, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10526520, 0x105267b8, NONE, "8abf484d6c12a9ab", [](Cpu& c) { league_engine::new_season(c, league_engine::england::conference, c.r(3)); })  // +0x10
// ENG_FIRST.CPP
LEAGUE_ENGINE_ROUTINE(0x105267c0, 0x10526aec, R3, "f26fa18090eaa657", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::england::first_division, c.r(3), c.r(4), c.r(5))); })  // SETUP
LEAGUE_ENGINE_ROUTINE(0x10526af0, 0x10526bf4, R3, "7d4302379c5656f0", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::england::first_division, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x10526c00, 0x10528c60, R3, "74c1595191bf24b0", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::england::first_division, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x10528c60, 0x10528e4c, R3, "01ceb389d62607c3", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::england::first_division, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x10528e50, 0x10528f1c, R3, "c54e75fc7110a0f6", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::england::first_division, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10528f20, 0x105291b8, NONE, "b4f18ca865945bf7", [](Cpu& c) { league_engine::new_season(c, league_engine::england::first_division, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x105291c0, 0x1052927c, NONE, "39adac2f0a2599bc", [](Cpu& c) { league_engine::advance_stage(c, league_engine::england::first_division, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x10529280, 0x10529464, NONE, "6e6f5e721cf2581f", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::england::first_division, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x10529470, 0x105295ec, R3, "497009c0a9651c53", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::england::first_division, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x105295f0, 0x105296c8, NONE, "01e61cfaacb4903e", [](Cpu& c) { league_engine::describe_fixture(c, league_engine::england::first_division, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
LEAGUE_ENGINE_ROUTINE(0x105296d0, 0x10529834, NONE, "c91b710e66b70b50", [](Cpu& c) { league_engine::result_points(c, league_engine::england::first_division, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
