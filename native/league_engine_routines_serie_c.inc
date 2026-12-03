// The five Serie C divisions (ITA_SER_C1A/C1B/C2A/C2B/C2C.CPP): the league engine with their profiles
// (league_engine_italy.cpp). Drafts until the checker passes them. The comment after a virtual is its vtable slot.
// ITA_SER_C1A.CPP
LEAGUE_ENGINE_ROUTINE(0x1054eeb0, 0x1054f1e4, R3, "d86eec19a9b9d270", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::italy::serie_c1a, c.r(3), c.r(4), c.r(5))); })  // SETUP 0x103526a0
LEAGUE_ENGINE_ROUTINE(0x1054f1f0, 0x1054f2e4, R3, "79f076ca1bbeadbf", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::italy::serie_c1a, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x1054f2f0, 0x10550104, R3, "d12410f7fad36511", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::italy::serie_c1a, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x10550110, 0x10550254, R3, "1b53a7e0c24326a2", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::italy::serie_c1a, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x10550260, 0x1055033c, R3, "ac48ac02a8334f46", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::italy::serie_c1a, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10550340, 0x105505d8, NONE, "763370fd6073bc05", [](Cpu& c) { league_engine::new_season(c, league_engine::italy::serie_c1a, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x105505e0, 0x1055069c, NONE, "8015d7174fc168b7", [](Cpu& c) { league_engine::advance_stage(c, league_engine::italy::serie_c1a, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x105506a0, 0x10550a38, NONE, "5da6d2aaaa5bd3c3", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::italy::serie_c1a, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x10550a40, 0x10550c6c, R3, "87d0ed408a10c979", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::italy::serie_c1a, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x10550c70, 0x10550dcc, NONE, "51c12f54dc011154", [](Cpu& c) { league_engine::describe_fixture(c, league_engine::italy::serie_c1a, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
LEAGUE_ENGINE_ROUTINE(0x10550dd0, 0x10550ef8, NONE, "ccac2c49b9a996b0", [](Cpu& c) { league_engine::result_points(c, league_engine::italy::serie_c1a, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
LEAGUE_ENGINE_ROUTINE(0x10550f00, 0x10550fd0, NONE, "0ca32d6598a79db0", [](Cpu& c) { league_engine::prepare_moves(c, league_engine::italy::serie_c1a, c.r(3)); })  // +0xac
LEAGUE_ENGINE_ROUTINE(0x10550fd0, 0x105545ec, NONE, "dcf13734390ecdb2", [](Cpu& c) { league_engine::preset_fixtures(c, league_engine::italy::serie_c1a, c.r(3)); })
// ITA_SER_C1B.CPP
LEAGUE_ENGINE_ROUTINE(0x105545f0, 0x10554924, R3, "6816ac616edec040", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::italy::serie_c1b, c.r(3), c.r(4), c.r(5))); })  // SETUP 0x103526a0
LEAGUE_ENGINE_ROUTINE(0x10554930, 0x10554a24, R3, "331d936ce5725800", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::italy::serie_c1b, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x10554a30, 0x10555844, R3, "374acca2f8ee33a9", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::italy::serie_c1b, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x10555850, 0x10555994, R3, "8d52fc0f6f7f20df", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::italy::serie_c1b, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x105559a0, 0x10555a94, R3, "becf3c0c37c8b439", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::italy::serie_c1b, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10555aa0, 0x10555d38, NONE, "a9e2106f4f10379a", [](Cpu& c) { league_engine::new_season(c, league_engine::italy::serie_c1b, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x10555d40, 0x10555dfc, NONE, "cc78d23a7c1bc2c2", [](Cpu& c) { league_engine::advance_stage(c, league_engine::italy::serie_c1b, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x10555e00, 0x10556198, NONE, "daf1344ed81aeb37", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::italy::serie_c1b, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x105561a0, 0x105563cc, R3, "381ca1533a8a2307", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::italy::serie_c1b, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x105563d0, 0x1055652c, NONE, "ff80fb5aa3ad72d4", [](Cpu& c) { league_engine::describe_fixture(c, league_engine::italy::serie_c1b, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
LEAGUE_ENGINE_ROUTINE(0x10556530, 0x10556658, NONE, "110127a117bfe0c7", [](Cpu& c) { league_engine::result_points(c, league_engine::italy::serie_c1b, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
LEAGUE_ENGINE_ROUTINE(0x10556660, 0x10556730, NONE, "e2da0436e91da00d", [](Cpu& c) { league_engine::prepare_moves(c, league_engine::italy::serie_c1b, c.r(3)); })  // +0xac
LEAGUE_ENGINE_ROUTINE(0x10556730, 0x10559d4c, NONE, "4b4f162f217756ee", [](Cpu& c) { league_engine::preset_fixtures(c, league_engine::italy::serie_c1b, c.r(3)); })
// ITA_SER_C2A.CPP
LEAGUE_ENGINE_ROUTINE(0x10559d50, 0x1055a084, R3, "564ec148ce5989cf", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::italy::serie_c2a, c.r(3), c.r(4), c.r(5))); })  // SETUP 0x103526a0
LEAGUE_ENGINE_ROUTINE(0x1055a090, 0x1055a184, R3, "9d8e0853ab04a293", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::italy::serie_c2a, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x1055a190, 0x1055afa4, R3, "1c505c224547f80f", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::italy::serie_c2a, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x1055afb0, 0x1055b0f4, R3, "a882d924eedc2573", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::italy::serie_c2a, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x1055b100, 0x1055b1dc, R3, "7a791d3a7cf8b35a", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::italy::serie_c2a, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x1055b1e0, 0x1055b478, NONE, "fdde328c1d9b210f", [](Cpu& c) { league_engine::new_season(c, league_engine::italy::serie_c2a, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x1055b480, 0x1055b53c, NONE, "8c6f93875e526145", [](Cpu& c) { league_engine::advance_stage(c, league_engine::italy::serie_c2a, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x1055b540, 0x1055b894, NONE, "a349a7982efb8563", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::italy::serie_c2a, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x1055b8a0, 0x1055bacc, R3, "9a0be060becb087a", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::italy::serie_c2a, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x1055bad0, 0x1055bc2c, NONE, "baa7c71e260390e9", [](Cpu& c) { league_engine::describe_fixture(c, league_engine::italy::serie_c2a, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
LEAGUE_ENGINE_ROUTINE(0x1055bc30, 0x1055bd58, NONE, "d10883e23a99e9c5", [](Cpu& c) { league_engine::result_points(c, league_engine::italy::serie_c2a, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
LEAGUE_ENGINE_ROUTINE(0x1055bd60, 0x1055f37c, NONE, "dae796a8fc440df3", [](Cpu& c) { league_engine::preset_fixtures(c, league_engine::italy::serie_c2a, c.r(3)); })
// ITA_SER_C2B.CPP
LEAGUE_ENGINE_ROUTINE(0x1055f380, 0x1055f6b4, R3, "15a4bc28cfe88186", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::italy::serie_c2b, c.r(3), c.r(4), c.r(5))); })  // SETUP 0x103526a0
LEAGUE_ENGINE_ROUTINE(0x1055f6c0, 0x1055f7b4, R3, "09ccdcba37b6ca38", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::italy::serie_c2b, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x1055f7c0, 0x105605d4, R3, "e89a2d6da31a66a9", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::italy::serie_c2b, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x105605e0, 0x10560724, R3, "afa4af1d3cfbaaa3", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::italy::serie_c2b, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x10560730, 0x1056080c, R3, "d0145211e42221f6", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::italy::serie_c2b, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10560810, 0x10560aa8, NONE, "5a9080198f4d6ef6", [](Cpu& c) { league_engine::new_season(c, league_engine::italy::serie_c2b, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x10560ab0, 0x10560b6c, NONE, "c5fbf807d680b932", [](Cpu& c) { league_engine::advance_stage(c, league_engine::italy::serie_c2b, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x10560b70, 0x10560ec4, NONE, "abed82956dbbcfd2", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::italy::serie_c2b, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x10560ed0, 0x105610fc, R3, "29bb0e891d4dff55", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::italy::serie_c2b, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x10561100, 0x1056125c, NONE, "02ed3e7483e22c81", [](Cpu& c) { league_engine::describe_fixture(c, league_engine::italy::serie_c2b, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
LEAGUE_ENGINE_ROUTINE(0x10561260, 0x10561388, NONE, "803ffd913cb69f2d", [](Cpu& c) { league_engine::result_points(c, league_engine::italy::serie_c2b, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
LEAGUE_ENGINE_ROUTINE(0x10561390, 0x105649ac, NONE, "395363af89216498", [](Cpu& c) { league_engine::preset_fixtures(c, league_engine::italy::serie_c2b, c.r(3)); })
// ITA_SER_C2C.CPP
LEAGUE_ENGINE_ROUTINE(0x105649b0, 0x10564ce4, R3, "3632566e449b5832", [](Cpu& c) { c.set(3, league_engine::construct(c, league_engine::italy::serie_c2c, c.r(3), c.r(4), c.r(5))); })  // SETUP 0x103526a0
LEAGUE_ENGINE_ROUTINE(0x10564cf0, 0x10564de4, R3, "07bd77924cb9d44b", [](Cpu& c) { c.set(3, league_engine::destroy(c, league_engine::italy::serie_c2c, c.r(3), c.r(4))); })  // +0x08
LEAGUE_ENGINE_ROUTINE(0x10564df0, 0x10565c04, R3, "053cbdf971cbca25", [](Cpu& c) { c.set(3, league_engine::stage_calendar(c, league_engine::italy::serie_c2c, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
LEAGUE_ENGINE_ROUTINE(0x10565c10, 0x10565d54, R3, "f6bdaac34a1a8acf", [](Cpu& c) { c.set(3, league_engine::collect_clubs(c, league_engine::italy::serie_c2c, c.r(3))); })
LEAGUE_ENGINE_ROUTINE(0x10565d60, 0x10565e38, R3, "8f26d2318c83701a", [](Cpu& c) { c.set(3, league_engine::configure(c, league_engine::italy::serie_c2c, c.r(3))); })  // +0x94
LEAGUE_ENGINE_ROUTINE(0x10565e40, 0x105660d8, NONE, "6bebbe0896a3cb54", [](Cpu& c) { league_engine::new_season(c, league_engine::italy::serie_c2c, c.r(3)); })  // +0x10
LEAGUE_ENGINE_ROUTINE(0x105660e0, 0x1056619c, NONE, "d57a2f9479780141", [](Cpu& c) { league_engine::advance_stage(c, league_engine::italy::serie_c2c, c.r(3)); })  // +0x30
LEAGUE_ENGINE_ROUTINE(0x105661a0, 0x105664f4, NONE, "c53c15f04b9ac6a2", [](Cpu& c) { league_engine::create_playoff_stages(c, league_engine::italy::serie_c2c, c.r(3)); })
LEAGUE_ENGINE_ROUTINE(0x10566500, 0x1056672c, R3, "597dc0725f8b92b4", [](Cpu& c) { c.set(3, league_engine::club_event(c, league_engine::italy::serie_c2c, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(7), c.r(8))); })  // +0x4c
LEAGUE_ENGINE_ROUTINE(0x10566730, 0x1056688c, NONE, "ff878d64d9a11d3e", [](Cpu& c) { league_engine::describe_fixture(c, league_engine::italy::serie_c2c, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
LEAGUE_ENGINE_ROUTINE(0x10566890, 0x105669b8, NONE, "edcca601fc5cc5af", [](Cpu& c) { league_engine::result_points(c, league_engine::italy::serie_c2c, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
LEAGUE_ENGINE_ROUTINE(0x105669c0, 0x10569fdc, NONE, "3b3c988d5fb636de", [](Cpu& c) { league_engine::preset_fixtures(c, league_engine::italy::serie_c2c, c.r(3)); })
