// The English cups ENG_CHARITY.CPP and ENG_FA_TROPHY.CPP: the cup engine with their profiles (cup_engine_england.cpp). Routed:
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
