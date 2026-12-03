// Italian series entries exempt from the r4-r10 comparison at return (league_engine_checks.cpp compares them for every other entry: the
// strictest setting, since nothing has been proved yet). An entry goes here only with the listing's proof that no caller can read them: no
// direct caller reads them (tools/register_contract.py --after ENTRY), and no virtual, comparator or qsort path can hand them on (the
// vtable roles are reached through the pointer glue 0x10781320 by LEAGUE.CPP's and COMP.CPP's code: check each such caller too).
// One line each: 0xENTRY,  // the proof
0x1054eeb0,  // serie_c1a construct: only caller SETUP (0x103526a0) reads none of r4-r10 after it (register_contract.py --after)
0x10550110,  // serie_c1a collect_clubs: its two callers (construct, new_season) read only r3 after it (register_contract.py --after); no virtual slot
0x105506a0,  // serie_c1a create_playoff_stages: its only caller (advance_stage, whose own return is compared) reads none after it (register_contract.py --after)
0x10550a40,  // serie_c1a club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (engine/virtual_after.py)
0x10550c70,  // serie_c1a describe_fixture: vt +0x50: no direct caller; the 2 glue sites loading slot 0x50 read none of r4-r10 after the call (engine/virtual_after.py)
0x10550fd0,  // serie_c1a preset_fixtures: its only caller (construct) reads none after it (register_contract.py --after); no virtual slot
0x105545f0,  // serie_c1b construct: only caller SETUP (0x103526a0) reads none of r4-r10 after it (register_contract.py --after)
0x10555850,  // serie_c1b collect_clubs: its two callers (construct, new_season) read only r3 after it (register_contract.py --after); no virtual slot
0x10555e00,  // serie_c1b create_playoff_stages: its only caller (advance_stage, whose own return is compared) reads none after it (register_contract.py --after)
0x105561a0,  // serie_c1b club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (engine/virtual_after.py)
0x105563d0,  // serie_c1b describe_fixture: vt +0x50: no direct caller; the 2 glue sites loading slot 0x50 read none of r4-r10 after the call (engine/virtual_after.py)
0x10556730,  // serie_c1b preset_fixtures: its only caller (construct) reads none after it (register_contract.py --after); no virtual slot
0x10559d50,  // serie_c2a construct: only caller SETUP (0x103526a0) reads none of r4-r10 after it (register_contract.py --after)
0x1055afb0,  // serie_c2a collect_clubs: its two callers (construct, new_season) read only r3 after it (register_contract.py --after); no virtual slot
0x1055b540,  // serie_c2a create_playoff_stages: its only caller (advance_stage, whose own return is compared) reads none after it (register_contract.py --after)
0x1055b8a0,  // serie_c2a club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (engine/virtual_after.py)
0x1055bad0,  // serie_c2a describe_fixture: vt +0x50: no direct caller; the 2 glue sites loading slot 0x50 read none of r4-r10 after the call (engine/virtual_after.py)
0x1055bd60,  // serie_c2a preset_fixtures: its only caller (construct) reads none after it (register_contract.py --after); no virtual slot
0x1055f380,  // serie_c2b construct: only caller SETUP (0x103526a0) reads none of r4-r10 after it (register_contract.py --after)
0x105605e0,  // serie_c2b collect_clubs: its two callers (construct, new_season) read only r3 after it (register_contract.py --after); no virtual slot
0x10560b70,  // serie_c2b create_playoff_stages: its only caller (advance_stage, whose own return is compared) reads none after it (register_contract.py --after)
0x10560ed0,  // serie_c2b club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (engine/virtual_after.py)
0x10561100,  // serie_c2b describe_fixture: vt +0x50: no direct caller; the 2 glue sites loading slot 0x50 read none of r4-r10 after the call (engine/virtual_after.py)
0x10561390,  // serie_c2b preset_fixtures: its only caller (construct) reads none after it (register_contract.py --after); no virtual slot
0x105649b0,  // serie_c2c construct: only caller SETUP (0x103526a0) reads none of r4-r10 after it (register_contract.py --after)
0x10565c10,  // serie_c2c collect_clubs: its two callers (construct, new_season) read only r3 after it (register_contract.py --after); no virtual slot
0x105661a0,  // serie_c2c create_playoff_stages: its only caller (advance_stage, whose own return is compared) reads none after it (register_contract.py --after)
0x10566500,  // serie_c2c club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (engine/virtual_after.py)
0x10566730,  // serie_c2c describe_fixture: vt +0x50: no direct caller; the 2 glue sites loading slot 0x50 read none of r4-r10 after the call (engine/virtual_after.py)
0x105669c0,  // serie_c2c preset_fixtures: its only caller (construct) reads none after it (register_contract.py --after); no virtual slot
