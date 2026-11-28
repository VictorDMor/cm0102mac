// GAME.CPP block `lifecycle` (game_unit_lifecycle.cpp): the application's run, start-up and shut-down, the day loop, the daily schedule and the
// pooled generator's draw. 0x10118ec0, 0x10118ef0 and 0x10119e90 return a value (r3).
GAME_UNIT_ROUTINE(0x10118ec0, 0x10118eec, R3, "82fd4b1e572aaa55", [](Cpu& c) { c.set(3, game_unit::run_application(c)); })
GAME_UNIT_ROUTINE(0x10118ef0, 0x10118fd4, R3, "9fa8aca72c872268", [](Cpu& c) { c.set(3, game_unit::start_application(c, c.r(3))); })
GAME_UNIT_ROUTINE(0x10118fe0, 0x1011906c, NONE, "3873c0dd8d408000", [](Cpu& c) { game_unit::end_application(c); })
GAME_UNIT_ROUTINE(0x10119070, 0x10119524, NONE, "9e22df73216c3595", [](Cpu& c) { game_unit::play_days(c); })
GAME_UNIT_ROUTINE(0x10131070, 0x1013151c, NONE, "a760bc45bbe5d1b7", [](Cpu& c) { game_unit::run_daily_schedule(c); })
GAME_UNIT_ROUTINE(0x10119e90, 0x1011aa54, R3, "1456d32d2384cc84", [](Cpu& c) { c.set(3, std::uint32_t(game_unit::pooled_draw(c, std::int32_t(c.r(3))))); })
