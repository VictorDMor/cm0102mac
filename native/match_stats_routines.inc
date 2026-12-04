// MATCH_STATS.CPP, the match record store (tools/match_stats_audit.py): entry, end, results, digest of the original body, hook.
// MATCH_STATS_ROUTINE runs in production; MATCH_STATS_DRAFT only in the check tools. All twelve routines of the unit are C++: the record (the
// entry after a match, the store, the bucket, the build, the incidents' comparator) and the store's lifecycle (the constructor and destructor, the
// slot query, the record reader, the fixture lookup, the index's load and save).
MATCH_STATS_ROUTINE(0x1029e610, 0x1029e964, R3, "1276787be5372e8c", [](Cpu& c) { c.set(3, match_stats::construct_index(c, c.r(3), c.r(4), std::int32_t(c.r(5)))); })
MATCH_STATS_ROUTINE(0x1029e970, 0x1029e9d8, R3, "d55c98b88c9e0016", [](Cpu& c) { c.set(3, match_stats::destroy_index(c, c.r(3), c.r(4))); })
MATCH_STATS_ROUTINE(0x1029e9e0, 0x1029eb20, R3, "0fda172a8a81fa25", [](Cpu& c) { c.set(3, match_stats::after_match(c, c.r(3), c.r(4), c.r(5))); })
MATCH_STATS_ROUTINE(0x1029eb20, 0x1029ec3c, R3, "678e9b24bf404b27", [](Cpu& c) { c.set(3, match_stats::slot_holds(c, c.r(3), std::int32_t(c.r(4)), c.r(5), c.r(6), c.r(7), c.r(8))); })
MATCH_STATS_ROUTINE(0x1029ec40, 0x1029eebc, R3, "667135630384fd1e", [](Cpu& c) { c.set(3, match_stats::read_record(c, c.r(3), std::int32_t(c.r(4)), c.r(5))); })
MATCH_STATS_ROUTINE(0x1029eec0, 0x1029f314, R3, "50ee589ab9ffdcbc", [](Cpu& c) { c.set(3, match_stats::store_record(c, c.r(3), c.r(4), c.r(5), c.r(6))); })
MATCH_STATS_ROUTINE(0x1029f320, 0x1029f5f4, R3, "327caec4fa8aa55d", [](Cpu& c) { c.set(3, std::uint32_t(std::int32_t(match_stats::bucket(c, c.r(3), c.r(4), c.r(5))))); })
MATCH_STATS_ROUTINE(0x1029f600, 0x1029f918, R3, "452a49009ecc3c5a", [](Cpu& c) { c.set(3, match_stats::find_fixture(c, c.r(3), std::int32_t(c.r(4)), c.r(5))); })
MATCH_STATS_ROUTINE(0x1029f920, 0x102a07b0, R3, "002ca3a160a5e8e5", [](Cpu& c) { c.set(3, match_stats::build_record(c, c.r(3), c.r(4), c.r(5), c.r(6))); })
MATCH_STATS_ROUTINE(0x102a07b0, 0x102a0bcc, R3, "1cf0fc3111080fd9", [](Cpu& c) { c.set(3, match_stats::load_index(c, c.r(3), c.r(4))); })
MATCH_STATS_ROUTINE(0x102a0bd0, 0x102a0f7c, R3, "c943c9196b550de5", [](Cpu& c) { c.set(3, match_stats::save_index(c, c.r(3), c.r(4))); })
MATCH_STATS_ROUTINE(0x102a0f80, 0x102a1064, R3, "8714d43b57928b85", [](Cpu& c) { c.set(3, std::uint32_t(match_stats::compare(c, c.r(3), c.r(4)))); })
