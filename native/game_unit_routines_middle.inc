// GAME.CPP block `middle` (game_unit_middle.cpp): the game driver and the three passes over clubs and people that draw from the pooled generator. None returns a value.
GAME_UNIT_ROUTINE(0x10119530, 0x10119e88, NONE, "933d9ed099ea0a06", [](Cpu& c) { game_unit::run_game_loop(c); })
GAME_UNIT_ROUTINE(0x1011aa60, 0x1011b324, NONE, "cce0d4c6067693bd", [](Cpu& c) { game_unit::review_club_squads(c); })
GAME_UNIT_ROUTINE(0x1011b920, 0x1011c32c, NONE, "3920e0be49d6b5a2", [](Cpu& c) { game_unit::shift_squad_attitudes(c); })
GAME_UNIT_ROUTINE(0x1013cd10, 0x1013d7a0, NONE, "168f065784854b33", [](Cpu& c) { game_unit::review_player_window(c); })
