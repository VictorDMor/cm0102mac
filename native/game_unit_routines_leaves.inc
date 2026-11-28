// GAME.CPP block `leaves` (game_unit_leaves.cpp): byte and halfword queries, the qsort comparators (descriptors 0x108b8aac and
// 0x108b8ab4; the sort reads r3 only), the watched-fixtures callback (descriptor 0x108b8abc) and the slot-table search.
GAME_UNIT_ROUTINE(0x1013aca0, 0x1013acec, R3, "9d524f0c1447f35f", [](Cpu& c) { c.set(3, std::uint32_t(std::int32_t(game_unit::add_clamped(c, std::int8_t(c.r(3)), std::int8_t(c.r(4)), std::int8_t(c.r(5)), std::int8_t(c.r(6)))))); })
GAME_UNIT_ROUTINE(0x1013acf0, 0x1013ad04, R3, "704d70a4aa63fa7d", [](Cpu& c) { c.set(3, std::uint32_t(game_unit::compare_halfwords(c, c.r(3), c.r(4)))); })
GAME_UNIT_ROUTINE(0x1013ad10, 0x1013ad48, R3, "c96afec6ec1b9443", [](Cpu& c) { c.set(3, std::uint32_t(game_unit::compare_records_by_pair(c, c.r(3), c.r(4)))); })
GAME_UNIT_ROUTINE(0x1013ad50, 0x1013ae10, R3, "9fc1785d9df642ec", [](Cpu& c) { c.set(3, game_unit::day_in_three_part_cycle(c, std::int16_t(c.r(3)), c.r(4))); })
GAME_UNIT_ROUTINE(0x1013ae10, 0x1013ae4c, R3, "c128ec07a890da8a", [](Cpu& c) { c.set(3, game_unit::is_marker_value(c, std::int16_t(c.r(3)))); })
GAME_UNIT_ROUTINE(0x10131dd0, 0x10131e08, R3, "fd86fe899c4fe4eb", [](Cpu& c) { c.set(3, game_unit::advance_watched_fixtures(c)); })
GAME_UNIT_ROUTINE(0x1013ef40, 0x1013effc, R3, "f56e413b06644e7c", [](Cpu& c) { c.set(3, game_unit::first_disliked_in_slots(c, c.r(3), c.r(4))); })
