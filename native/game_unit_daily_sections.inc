// GAME.CPP 0x1011c330 (the daily pass over the people, 21,328 instructions): its sections and their splice points. Read by
// tools/game_unit_audit.py (GAME_UNIT_SPLICES: the generator puts a hook on each GAME_UNIT_DAILY_ENTRY) and by
// native/game_unit_daily.cpp. Fixed with the section map (.local/rewrites/game_unit/c330_notes.md): section work never edits it.
//
// GAME_UNIT_DAILY_SECTION(name, first, end[, first2, end2]): the address ranges a section's C++ replaces.
// GAME_UNIT_DAILY_ENTRY(pc, name): a section entry the generated body can reach (the routine's entry 0x1011c330 is the
// driver's own and has no splice point). Every branch from one section to another targets one of these (checked by
// .local/rewrites/game_unit/c330/sections.py); each is reached with r13..r31, f14..f31 and the frame as the next section reads them.
GAME_UNIT_DAILY_SECTION(loop, 0x1011c330, 0x1011c598, 0x10130f5c, 0x10131070)
GAME_UNIT_DAILY_SECTION(s2, 0x1011c598, 0x10121b50, 0, 0)
GAME_UNIT_DAILY_SECTION(s3, 0x10121b50, 0x10124eac, 0, 0)
GAME_UNIT_DAILY_SECTION(s4, 0x10124eac, 0x10127a1c, 0, 0)
GAME_UNIT_DAILY_SECTION(s5, 0x10127a1c, 0x1012a3a0, 0, 0)
GAME_UNIT_DAILY_SECTION(s6, 0x1012a3a0, 0x1012d948, 0, 0)
GAME_UNIT_DAILY_SECTION(s7, 0x1012d948, 0x10130f5c, 0, 0)
GAME_UNIT_DAILY_ENTRY(0x10130f5c, loop)
GAME_UNIT_DAILY_ENTRY(0x1011c598, s2)
GAME_UNIT_DAILY_ENTRY(0x10121b50, s3)
GAME_UNIT_DAILY_ENTRY(0x10122498, s3)
GAME_UNIT_DAILY_ENTRY(0x10124eac, s4)
GAME_UNIT_DAILY_ENTRY(0x10127a1c, s5)
GAME_UNIT_DAILY_ENTRY(0x10128fbc, s5)
GAME_UNIT_DAILY_ENTRY(0x1012a3a0, s6)
GAME_UNIT_DAILY_ENTRY(0x1012cb38, s6)
GAME_UNIT_DAILY_ENTRY(0x1012d948, s7)
GAME_UNIT_DAILY_ENTRY(0x1012f430, s7)
GAME_UNIT_DAILY_ENTRY(0x1012faa4, s7)
