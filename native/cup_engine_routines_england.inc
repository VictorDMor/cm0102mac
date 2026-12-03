// The English cups ENG_CHARITY.CPP, ENG_FA_TROPHY.CPP, ENG_CC_CUP.CPP, ENG_FA_CUP.CPP and ENG_AUTO_CUP.CPP: the cup engine with their profiles (cup_engine_england.cpp). The first four routed:
// they run in production (the generated pages' 00/01 hooks stay only as the checker's reference for the 00/01 rules). The comment after an entry is its vtable slot or caller.
// ENG_CHARITY.CPP
CUP_ENGINE_ROUTINE(0x104c3280, 0x104c3554, R3, "1097e040a84fffb7", [](Cpu& c) { c.set(3, cup_engine::construct(c, cup_engine::england::charity, c.r(3), c.r(4), c.r(5))); })  // SETUP
CUP_ENGINE_ROUTINE(0x104c3560, 0x104c364c, R3, "f51a64354da3f3d1", [](Cpu& c) { c.set(3, cup_engine::destroy(c, cup_engine::england::charity, c.r(3), c.r(4))); })  // +0x08
CUP_ENGINE_ROUTINE(0x104c3650, 0x104c37d4, R3, "f63b1af3df6fc040", [](Cpu& c) { c.set(3, cup_engine::stage_calendar(c, cup_engine::england::charity, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
CUP_ENGINE_ROUTINE(0x104c37e0, 0x104c3a64, R3, "c946cdbd37c022ea", [](Cpu& c) { c.set(3, cup_engine::select_entrants(c, cup_engine::england::charity, c.r(3), c.lr() == rollover_site(cup_engine::england::charity))); })  // direct
CUP_ENGINE_ROUTINE(0x104c3a70, 0x104c3cc0, NONE, "925719a74e9cb3d2", [](Cpu& c) { cup_engine::new_season(c, cup_engine::england::charity, c.r(3)); })  // +0x10
CUP_ENGINE_ROUTINE(0x104c3cc0, 0x104c3d1c, R3, "b9f7e8e01d53f125", [](Cpu& c) { c.set(3, cup_engine::configure(c, cup_engine::england::charity, c.r(3))); })  // +0x94
// ENG_FA_TROPHY.CPP
CUP_ENGINE_ROUTINE(0x104c6930, 0x104c6c00, R3, "d61b93ff559eb4f3", [](Cpu& c) { c.set(3, cup_engine::construct(c, cup_engine::england::fa_trophy, c.r(3), c.r(4), c.r(5))); })  // SETUP
CUP_ENGINE_ROUTINE(0x104c6c00, 0x104c6cec, R3, "a24de1a65884e1a0", [](Cpu& c) { c.set(3, cup_engine::destroy(c, cup_engine::england::fa_trophy, c.r(3), c.r(4))); })  // +0x08
CUP_ENGINE_ROUTINE(0x104c6cf0, 0x104c714c, R3, "fc9411dbd4a3ce43", [](Cpu& c) { c.set(3, cup_engine::stage_calendar(c, cup_engine::england::fa_trophy, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
CUP_ENGINE_ROUTINE(0x104c7150, 0x104c7480, R3, "9bea90fd3e4f32df", [](Cpu& c) { c.set(3, cup_engine::select_entrants(c, cup_engine::england::fa_trophy, c.r(3), c.lr() == rollover_site(cup_engine::england::fa_trophy))); })  // direct
CUP_ENGINE_ROUTINE(0x104c7480, 0x104c76d0, NONE, "748df733738ed40f", [](Cpu& c) { cup_engine::new_season(c, cup_engine::england::fa_trophy, c.r(3)); })  // +0x10
CUP_ENGINE_ROUTINE(0x104c76d0, 0x104c772c, R3, "867f51234ce9a906", [](Cpu& c) { c.set(3, cup_engine::configure(c, cup_engine::england::fa_trophy, c.r(3))); })  // +0x94
// ENG_CC_CUP.CPP (the League Cup)
CUP_ENGINE_ROUTINE(0x104c1d00, 0x104c1fd4, R3, "f8b23a1f15c60ca5", [](Cpu& c) { c.set(3, cup_engine::construct(c, cup_engine::england::league_cup, c.r(3), c.r(4), c.r(5))); })  // SETUP
CUP_ENGINE_ROUTINE(0x104c1fe0, 0x104c20cc, R3, "f20dc8f7cd8f1271", [](Cpu& c) { c.set(3, cup_engine::destroy(c, cup_engine::england::league_cup, c.r(3), c.r(4))); })  // +0x08
CUP_ENGINE_ROUTINE(0x104c20d0, 0x104c26e4, R3, "64eed13d73ddf9e1", [](Cpu& c) { c.set(3, cup_engine::stage_calendar(c, cup_engine::england::league_cup, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
CUP_ENGINE_ROUTINE(0x104c26f0, 0x104c2940, R3, "f48bddeb93b44e7c", [](Cpu& c) { c.set(3, cup_engine::daily_update(c, cup_engine::england::league_cup, c.r(3), c.r(4), c.r(5))); })  // +0x1c
CUP_ENGINE_ROUTINE(0x104c2940, 0x104c2ee4, R3, "b08e733d53d751da", [](Cpu& c) { c.set(3, cup_engine::select_entrants(c, cup_engine::england::league_cup, c.r(3), false)); })  // direct: daily_update
CUP_ENGINE_ROUTINE(0x104c2ef0, 0x104c3138, NONE, "d9f05a1dab88b8e4", [](Cpu& c) { cup_engine::new_season(c, cup_engine::england::league_cup, c.r(3)); })  // +0x10
CUP_ENGINE_ROUTINE(0x104c3140, 0x104c319c, R3, "84d0528a59bf2f7c", [](Cpu& c) { c.set(3, cup_engine::configure(c, cup_engine::england::league_cup, c.r(3))); })  // +0x94
CUP_ENGINE_ROUTINE(0x104c31a0, 0x104c3250, R3, "e182b140daed7275", [](Cpu& c) { c.set(3, cup_engine::load_extra(c, cup_engine::england::league_cup, c.r(3), c.r(4))); })  // +0x28
CUP_ENGINE_ROUTINE(0x104c3250, 0x104c3280, R3, "05e97f944a66d9c1", [](Cpu& c) { c.set(3, cup_engine::save_extra(c, cup_engine::england::league_cup, c.r(3), c.r(4))); })  // +0x2c
// ENG_FA_CUP.CPP (the FA Cup)
CUP_ENGINE_ROUTINE(0x104c3d20, 0x104c400c, R3, "03ff7434c6a47d02", [](Cpu& c) { c.set(3, cup_engine::construct(c, cup_engine::england::fa_cup, c.r(3), c.r(4), c.r(5))); })  // SETUP
CUP_ENGINE_ROUTINE(0x104c4010, 0x104c40fc, R3, "9b45e6ba257e40cb", [](Cpu& c) { c.set(3, cup_engine::destroy(c, cup_engine::england::fa_cup, c.r(3), c.r(4))); })  // +0x08
CUP_ENGINE_ROUTINE(0x104c4100, 0x104c4930, R3, "3f17fead1d5157b1", [](Cpu& c) { c.set(3, cup_engine::stage_calendar(c, cup_engine::england::fa_cup, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
CUP_ENGINE_ROUTINE(0x104c4930, 0x104c584c, R3, "adcc8dc791b79de3", [](Cpu& c) { c.set(3, cup_engine::select_entrants(c, cup_engine::england::fa_cup, c.r(3), false)); })  // direct: daily_update
CUP_ENGINE_ROUTINE(0x104c5850, 0x104c5dc8, R3, "c0ab4aecd59bb821", [](Cpu& c) { c.set(3, std::uint32_t(cup_engine::random(c, cup_engine::england::fa_cup, std::int32_t(c.r(3))))); })  // direct: select_entrants, itself
CUP_ENGINE_ROUTINE(0x104c5dd0, 0x104c6020, NONE, "be822b43a568213c", [](Cpu& c) { cup_engine::new_season(c, cup_engine::england::fa_cup, c.r(3)); })  // +0x10
CUP_ENGINE_ROUTINE(0x104c6020, 0x104c607c, R3, "cbbce1b724525b1d", [](Cpu& c) { c.set(3, cup_engine::configure(c, cup_engine::england::fa_cup, c.r(3))); })  // +0x94
CUP_ENGINE_ROUTINE(0x104c6080, 0x104c63fc, R3, "941ee8cbdbbdcc3a", [](Cpu& c) { c.set(3, cup_engine::daily_update(c, cup_engine::england::fa_cup, c.r(3), c.r(4), c.r(5))); })  // +0x1c
CUP_ENGINE_ROUTINE(0x104c6400, 0x104c649c, R3, "91b8abbb6d4d2eea", [](Cpu& c) { c.set(3, cup_engine::load_extra(c, cup_engine::england::fa_cup, c.r(3), c.r(4))); })  // +0x28
CUP_ENGINE_ROUTINE(0x104c64a0, 0x104c6510, R3, "83c9ac8ddccb4cba", [](Cpu& c) { c.set(3, cup_engine::save_extra(c, cup_engine::england::fa_cup, c.r(3), c.r(4))); })  // +0x2c
CUP_ENGINE_ROUTINE(0x104c6510, 0x104c659c, NONE, "ee0c136491402071", [](Cpu& c) { cup_engine::news_action(c, cup_engine::england::fa_cup, c.r(3), c.r(4)); })  // NEWS.CPP's action (descriptor TOC -0x636c)
CUP_ENGINE_ROUTINE(0x104c65a0, 0x104c67a0, NONE, "54870ecdb1188abf", [](Cpu& c) { cup_engine::dialog_draw(c, cup_engine::england::fa_cup, c.r(3)); })  // the dialog's draw handler (TOC -0x465c)
CUP_ENGINE_ROUTINE(0x104c67a0, 0x104c6930, R3, "91e83f91f05d079e", [](Cpu& c) { c.set(3, cup_engine::dialog_answer(c, cup_engine::england::fa_cup, c.r(3))); })  // the dialog's answer handler (TOC -0x4660)
// ENG_AUTO_CUP.CPP (the Auto Windscreens Shield)
CUP_ENGINE_ROUTINE(0x104bfd60, 0x104c011c, R3, "c682a818bfc27a3c", [](Cpu& c) { c.set(3, cup_engine::construct(c, cup_engine::england::auto_cup, c.r(3), c.r(4), c.r(5))); })  // SETUP
CUP_ENGINE_ROUTINE(0x104c0120, 0x104c027c, R3, "93605494d35aa7fa", [](Cpu& c) { c.set(3, cup_engine::destroy(c, cup_engine::england::auto_cup, c.r(3), c.r(4))); })  // +0x08
CUP_ENGINE_ROUTINE(0x104c0280, 0x104c07fc, R3, "c9ce432dc851e79a", [](Cpu& c) { c.set(3, cup_engine::stage_calendar(c, cup_engine::england::auto_cup, c.r(3), std::int8_t(c.r(4)), c.r(5), c.r(6), c.r(7))); })  // +0x44
CUP_ENGINE_ROUTINE(0x104c0800, 0x104c0924, NONE, "4ae777a03a00ba4a", [](Cpu& c) { cup_engine::describe_fixture(c, cup_engine::england::auto_cup, c.r(3), c.r(4), c.r(5), c.r(6), c.r(8), c.r(9), c.u8(c.sp() + 0x3b), c.u8(c.sp() + 0x3f), c.u32(c.sp() + 0x40)); })  // +0x50
CUP_ENGINE_ROUTINE(0x104c0930, 0x104c0a50, R3, "103b4ee5d3f62138", [](Cpu& c) { c.set(3, cup_engine::select_entrants(c, cup_engine::england::auto_cup, c.r(3), false)); })  // direct: construct
CUP_ENGINE_ROUTINE(0x104c0a50, 0x104c0e60, NONE, "1624641166d44b92", [](Cpu& c) { cup_engine::new_season(c, cup_engine::england::auto_cup, c.r(3)); })  // +0x10
CUP_ENGINE_ROUTINE(0x104c0e60, 0x104c0ebc, R3, "062b9082cf323567", [](Cpu& c) { c.set(3, cup_engine::configure(c, cup_engine::england::auto_cup, c.r(3))); })  // +0x94
CUP_ENGINE_ROUTINE(0x104c0ec0, 0x104c0ef4, NONE, "1cb19b5f32969ad0", [](Cpu& c) { cup_engine::record_final_places(c, cup_engine::england::auto_cup, c.r(3)); })  // +0x38
CUP_ENGINE_ROUTINE(0x104c0f00, 0x104c1378, R3, "1a817e533720797e", [](Cpu& c) { c.set(3, cup_engine::select_pool(c, cup_engine::england::auto_cup, c.r(3))); })  // direct: construct, new_season
CUP_ENGINE_ROUTINE(0x104c1380, 0x104c155c, NONE, "b98b6fd55176aa96", [](Cpu& c) { cup_engine::create_sections(c, cup_engine::england::auto_cup, c.r(3)); })  // direct: construct, new_season
CUP_ENGINE_ROUTINE(0x104c1560, 0x104c161c, NONE, "9af2a4385991ae5f", [](Cpu& c) { cup_engine::advance_stage(c, cup_engine::england::auto_cup, c.r(3)); })  // +0x30
CUP_ENGINE_ROUTINE(0x104c1620, 0x104c1864, NONE, "689d63df06be9a25", [](Cpu& c) { cup_engine::create_final(c, cup_engine::england::auto_cup, c.r(3)); })  // direct: advance_stage
CUP_ENGINE_ROUTINE(0x104c1870, 0x104c19c4, R3, "afa1de483bc8b792", [](Cpu& c) { c.set(3, cup_engine::club_event(c, cup_engine::england::auto_cup, c.r(3), c.r(4), std::int8_t(c.r(5)), std::int8_t(c.r(6)), c.r(8), c.r(9))); })  // +0x4c
CUP_ENGINE_ROUTINE(0x104c19d0, 0x104c1c68, NONE, "dc8d9dea7bf02131", [](Cpu& c) { cup_engine::rank_teams(c, cup_engine::england::auto_cup, c.r(3)); })  // +0x64
CUP_ENGINE_ROUTINE(0x104c1c70, 0x104c1d00, NONE, "7bc744b8b3b253d5", [](Cpu& c) { cup_engine::result_points(c, cup_engine::england::auto_cup, c.r(3), c.r(4), std::int8_t(c.r(5)), c.r(6), c.r(7), c.r(8)); })  // +0x70
