// MANAGER_MANAGER.CPP transfer block (manager_manager_routines.inc).
MANAGER_MANAGER_ROUTINE(0x101a0c20, 0x101a0f50, R3, "a8ec4e01f4286710", [](Cpu& c) { c.set(3, manager_manager::refusal_code(c, c.r(3), c.r(4), c.r(5))); })
MANAGER_MANAGER_ROUTINE(0x101a27d0, 0x101a2eb0, NONE, "f5f6150a096e15a3", [](Cpu& c) { manager_manager::apply_reply(c, c.r(3), c.r(4), c.r(5)); })
MANAGER_MANAGER_ROUTINE(0x101a2480, 0x101a27d0, R3, "ffd94102e3b7ee08", [](Cpu& c) { c.set(3, manager_manager::approach_reply(c, c.r(3), c.r(4), c.r(5))); })
MANAGER_MANAGER_ROUTINE(0x101b24d0, 0x101b2614, NONE, "beec79488ebe815c", [](Cpu& c) { manager_manager::post_refusal_news(c, c.r(4), c.r(5), c.r(6)); })
MANAGER_MANAGER_ROUTINE(0x1019c590, 0x1019d320, R3, "00e83db3c5306d44", [](Cpu& c) { c.set(3, std::uint32_t(manager_manager::people_text(c, c.r(4), c.r(5), c.r(6)))); })
