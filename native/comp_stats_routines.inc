// COMP_STATS.CPP (tools/comp_stats_audit.py): entry, end, results, digest of the original body, hook.
// COMP_STATS_ROUTINE runs in production; COMP_STATS_DRAFT only in the check tools. Block 1: the statistic values of club and
// player rows and their record lookups, the two comparators and the two leaders.
COMP_STATS_ROUTINE(0x10457d00, 0x10457dbc, F1, "2b2d3c34b1dee530", [](Cpu& c) { c.set_f(1, comp_stats::club_stat(c, c.r(3), c.r(4), c.r(5))); })
COMP_STATS_ROUTINE(0x10457dc0, 0x10458274, F1, "d098a7f5634b8b1b", [](Cpu& c) { c.set_f(1, comp_stats::club_value(c, c.r(3), c.r(4), std::int8_t(c.r(5)))); })
COMP_STATS_ROUTINE(0x10458280, 0x1045833c, F1, "e5bcaa8a2be77340", [](Cpu& c) { c.set_f(1, comp_stats::player_stat(c, c.r(3), c.r(4), c.r(5))); })
COMP_STATS_ROUTINE(0x10458340, 0x10458c04, F1, "2591ac93846608f1", [](Cpu& c) { c.set_f(1, comp_stats::player_value(c, c.r(3), c.r(4), std::int8_t(c.r(5)))); })
COMP_STATS_ROUTINE(0x10459b50, 0x10459ca4, R3, "bd8ab613601cb41c", [](Cpu& c) { c.set(3, comp_stats::find_club_row(c, c.r(3), c.r(4))); })
COMP_STATS_ROUTINE(0x10459cb0, 0x10459db0, R3, "9db1967a86f428d9", [](Cpu& c) { c.set(3, comp_stats::find_player_row(c, c.r(3), c.r(4))); })
COMP_STATS_ROUTINE(0x10460e70, 0x10460f50, R3, "83e7e32e436310e1", [](Cpu& c) { c.set(3, std::uint32_t(comp_stats::compare_club_rows(c, c.r(3), c.r(4)))); })
COMP_STATS_ROUTINE(0x10460f50, 0x10461384, R3, "cc6aeb160bc19213", [](Cpu& c) { c.set(3, std::uint32_t(comp_stats::compare_player_rows(c, c.r(3), c.r(4)))); })
COMP_STATS_ROUTINE(0x10461530, 0x104615d8, R3, "b8434a2a32da3c16", [](Cpu& c) { c.set(3, comp_stats::record_club_leader(c, c.r(3))); })
COMP_STATS_ROUTINE(0x104615e0, 0x104616e8, R3, "0556ee57d2d7288b", [](Cpu& c) { c.set(3, comp_stats::record_player_leader(c, c.r(3))); })
