// MANAGER_MANAGER.CPP setup block (manager_manager_routines.inc).
MANAGER_MANAGER_ROUTINE(0x10193630, 0x10193a18, NONE, "26cc1625c7cff249", [](Cpu& c) { manager_manager::create_club_object(c, c.r(3), c.r(4)); })
MANAGER_MANAGER_ROUTINE(0x10193a20, 0x10193b10, NONE, "fe9b652592bc5835", [](Cpu& c) { manager_manager::destroy_club_object(c, c.r(3), c.r(4)); })
MANAGER_MANAGER_ROUTINE(0x10193b10, 0x10194380, R3, "c809b36b5bcbf832", [](Cpu& c) { manager_manager::load_club_object(c, c.r(3), c.r(4)); })
MANAGER_MANAGER_ROUTINE(0x10194380, 0x10194db8, NONE, "6c73f364d51d25f6", [](Cpu& c) { manager_manager::save_club_object(c, c.r(3), c.r(4)); })
MANAGER_MANAGER_ROUTINE(0x10194dc0, 0x10195e0c, NONE, "e6cfd32dbb35e56b", [](Cpu& c) { manager_manager::start_club_rows(c, c.r(3)); })
