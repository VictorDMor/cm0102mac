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
0x105413d0,  // serie_a construct: only caller SETUP (0x103526a0) reads none of r4-r10 after it (register_contract.py --after)
0x10542b00,  // serie_a collect_clubs: its two callers (construct, new_season) read only r3 after it (register_contract.py --after); no virtual slot
0x105432a0,  // serie_a create_playoff_stages: its only caller (advance_stage, whose own return is compared) reads none after it (register_contract.py --after)
0x10543780,  // serie_a club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (engine/virtual_after.py)
0x10543c10,  // serie_a rank_pass_1: its only caller (new_season) reads none after it (register_contract.py --after); no virtual slot
0x10543e70,  // serie_a rank_pass_2: its only caller (new_season) reads none after it (register_contract.py --after); no virtual slot
0x10544430,  // serie_a news_report: its only caller (new_season) reads none after it (register_contract.py --after); no virtual slot
0x105445a0,  // serie_a sort_pass: its only caller (new_season) reads none after it (register_contract.py --after); no virtual slot
0x10544b80,  // serie_a load_extra: vt +0x28: no direct caller; the 4 glue sites loading slot 0x28 read none of r4-r10 after the call (engine/virtual_after.py)
0x10544bc0,  // serie_a save_extra: vt +0x2c: no direct caller; the 4 glue sites loading slot 0x2c read none of r4-r10 after the call (engine/virtual_after.py)
0x10544bf0,  // serie_a preset_fixtures: its only caller (construct) reads none after it (register_contract.py --after); no virtual slot
0x10548240,  // serie_b construct: only caller SETUP (0x103526a0) reads none of r4-r10 after it (register_contract.py --after)
0x10549be0,  // serie_b collect_clubs: its two callers (construct, new_season) read only r3 after it (register_contract.py --after); no virtual slot
0x1054a180,  // serie_b create_playoff_stages: its only caller (advance_stage, whose own return is compared) reads none after it (register_contract.py --after)
0x1054a470,  // serie_b club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (engine/virtual_after.py)
0x1054ab60,  // serie_b load_extra: vt +0x28: no direct caller; the 4 glue sites loading slot 0x28 read none of r4-r10 after the call (engine/virtual_after.py)
0x1054aba0,  // serie_b save_extra: vt +0x2c: no direct caller; the 4 glue sites loading slot 0x2c read none of r4-r10 after the call (engine/virtual_after.py)
0x1054abd0,  // serie_b preset_fixtures: its only caller (construct) reads none after it (register_contract.py --after); no virtual slot
0x1052c9d0,  // english_second construct: only caller SETUP (0x103512f8) reads none of r4-r10 after it (register_contract.py --after)
0x1052e770,  // english_second collect_clubs: its two callers (construct 0x1052cb14, new_season 0x1052eb0c) read only r3 after it (register_contract.py --after); no virtual slot
0x1052ed40,  // english_second create_playoff_stages: its only caller (advance_stage 0x1052ed20, whose own return is compared) reads none after it (register_contract.py --after)
0x1052ef30,  // english_second club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (ita_series/engine/virtual_after.py)
0x1052f0b0,  // english_second describe_fixture: vt +0x50: no direct caller; the 2 glue sites loading slot 0x50 read none of r4-r10 after the call (virtual_after.py)
0x1052f300,  // english_third construct: only caller SETUP (0x10351334) reads none of r4-r10 after it (register_contract.py --after)
0x105310c0,  // english_third collect_clubs: its two callers (construct 0x1052f45c, new_season 0x1053147c) read only r3 after it (register_contract.py --after); no virtual slot
0x105316b0,  // english_third create_playoff_stages: its only caller (advance_stage 0x10531690, whose own return is compared) reads none after it (register_contract.py --after)
0x105318a0,  // english_third club_event: vt +0x4c: as english_second's (virtual_after.py)
0x10531a20,  // english_third describe_fixture: vt +0x50: as english_second's (virtual_after.py)
0x105267c0,  // english_first construct: only caller SETUP (0x103512bc) reads none of r4-r10 after it (register_contract.py --after)
0x10528c60,  // english_first collect_clubs: its two callers (construct 0x10526904, new_season 0x1052904c) read only r3 after it (register_contract.py --after); no virtual slot
0x10529280,  // english_first create_playoff_stages: its only caller (advance_stage 0x10529260, whose own return is compared) reads none after it (register_contract.py --after)
0x10529470,  // english_first club_event: vt +0x4c: no direct caller; the 3 glue sites loading slot 0x4c read none of r4-r10 after the call (ita_series/engine/virtual_after.py)
0x105295f0,  // english_first describe_fixture: vt +0x50: no direct caller; the 2 glue sites loading slot 0x50 read none of r4-r10 after the call (virtual_after.py)
0x10524600,  // english_conference construct: only caller SETUP (0x10351380) reads none of r4-r10 after it (register_contract.py --after)
0x105262f0,  // english_conference collect_clubs: its two callers (construct 0x10524758, new_season 0x1052664c) read only r3 after it (register_contract.py --after); no virtual slot
0x10529840,  // english_premier construct: only caller SETUP (0x10351280) reads none of r4-r10 after it (register_contract.py --after)
0x1052bbc0,  // english_premier collect_clubs: its two callers (construct 0x10529994, new_season 0x1052bf3c) read only r3 after it (register_contract.py --after); no virtual slot
0x1052c190,  // english_premier rank_pass_1: its only caller (new_season 0x1052be80, whose own return is compared) reads none after it (register_contract.py --after)
0x1052c420,  // english_premier rank_pass_2: its only caller (new_season 0x1052be74, whose own return is compared) reads none after it (register_contract.py --after)
