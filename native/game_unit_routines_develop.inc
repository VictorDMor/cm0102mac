// GAME.CPP block `develop` (game_unit_develop.cpp): the daily development of one person, written in three passes (A, B, C). Its one caller 0x1011c330 (at 0x10130ac4) reads r3 only.
GAME_UNIT_ROUTINE(0x10131e10, 0x1013aca0, R3, "56551ce7ea1a78bf", [](Cpu& c) { c.set(3, game_unit::develop_person(c, c.r(3))); })
