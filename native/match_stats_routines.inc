// MATCH_STATS.CPP, the match record store (tools/match_stats_audit.py): entry, end, results, digest of the original body, hook.
// MATCH_STATS_ROUTINE runs in production; MATCH_STATS_DRAFT only in the check tools. The unit's other seven routines (the constructor
// and destructor, the slot query, the record reader, the fixture lookup, the index's load and save) run as generated pages.
MATCH_STATS_ROUTINE(0x1029e9e0, 0x1029eb20, R3, "0fda172a8a81fa25", [](Cpu& c) { c.set(3, match_stats::after_match(c, c.r(3), c.r(4), c.r(5))); })
MATCH_STATS_ROUTINE(0x1029eec0, 0x1029f314, R3, "50ee589ab9ffdcbc", [](Cpu& c) { c.set(3, match_stats::store_record(c, c.r(3), c.r(4), c.r(5), c.r(6))); })
MATCH_STATS_ROUTINE(0x1029f320, 0x1029f5f4, R3, "327caec4fa8aa55d", [](Cpu& c) { c.set(3, std::uint32_t(std::int32_t(match_stats::bucket(c, c.r(3), c.r(4), c.r(5))))); })
MATCH_STATS_ROUTINE(0x1029f920, 0x102a07b0, R3, "002ca3a160a5e8e5", [](Cpu& c) { c.set(3, match_stats::build_record(c, c.r(3), c.r(4), c.r(5), c.r(6))); })
MATCH_STATS_ROUTINE(0x102a0f80, 0x102a1064, R3, "8714d43b57928b85", [](Cpu& c) { c.set(3, std::uint32_t(match_stats::compare(c, c.r(3), c.r(4)))); })
