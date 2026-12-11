// MANAGER_MANAGER.CPP leaves block (manager_manager_routines.inc).
MANAGER_MANAGER_ROUTINE(0x101a9e00, 0x101aa50c, R3, "24cf757caed11fdd", [](Cpu& c) { manager_manager::departure_reason(c, c.r(3), c.r(4)); })
MANAGER_MANAGER_ROUTINE(0x101b2a30, 0x101b2f3c, NONE, "8c27e3f67514954d", [](Cpu& c) { manager_manager::post_outcome_news(c, c.r(3), c.r(4), c.r(5)); })
MANAGER_MANAGER_ROUTINE(0x101b1720, 0x101b1978, NONE, "4da3cd25b82366ed", [](Cpu& c) { manager_manager::post_move_reach_news(c, c.r(4), c.r(5)); })
MANAGER_MANAGER_ROUTINE(0x101b7830, 0x101b7954, NONE, "a1bd790d2f40c5e0", [](Cpu& c) { manager_manager::post_tenure_news(c, c.r(4)); })
MANAGER_MANAGER_ROUTINE(0x101b8e80, 0x101b8fac, NONE, "b9d594e18b46e204", [](Cpu& c) { manager_manager::post_manager_names_news(c, c.r(4)); })
MANAGER_MANAGER_ROUTINE(0x101b0020, 0x101b00f8, R3, "c9cb9ca6f513c1db", [](Cpu& c) { manager_manager::club_in_the_red(c, c.r(3), c.r(4)); })
MANAGER_MANAGER_ROUTINE(0x101b0f30, 0x101b0f84, NONE, "03f064702a2902a4", [](Cpu& c) { manager_manager::set_row_ratings(c, c.r(3), c.r(4), c.r(5)); })
MANAGER_MANAGER_ROUTINE(0x101bb900, 0x101bb9e4, NONE, "961fa83e2200e8b8", [](Cpu& c) { manager_manager::pick_request_text(c, c.r(4), c.r(5), c.r(6)); })
MANAGER_MANAGER_ROUTINE(0x101bdf00, 0x101bdf78, NONE, "b3cd22ffe34983b9", [](Cpu& c) { manager_manager::pick_pair_text(c, c.r(4), c.r(5), c.r(6)); })
// The COMP.CPP class's virtual stubs `li r3,0; blr` (the vtable at TOC -0x619c, words +0x70.., see tools/test_comp_audit.py).
MANAGER_MANAGER_ROUTINE(0x101b6ff0, 0x101b6ff8, R3, "eba071f473fdc6ba", [](Cpu& c) { manager_manager::virtual_stub_false(c); })
MANAGER_MANAGER_ROUTINE(0x101b75c0, 0x101b75c8, R3, "69f5cacfba282c07", [](Cpu& c) { manager_manager::virtual_stub_false(c); })
MANAGER_MANAGER_ROUTINE(0x101b8af0, 0x101b8af8, R3, "18fb86fd8f10f011", [](Cpu& c) { manager_manager::virtual_stub_false(c); })
