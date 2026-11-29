// GAME.CPP block `daily` (game_unit_daily*.cpp): the daily pass over the people, a draft written in sections (game_unit_daily.hpp). Its one caller, the
// game driver 0x10119530 (at 0x1011984c), reads no register after it (register_contract.py --after 0x1011c330).
GAME_UNIT_DRAFT(0x1011c330, 0x10131070, NONE, "db31ef6f27d6c835", [](Cpu& c) { game_unit::daily_pass(c); })
