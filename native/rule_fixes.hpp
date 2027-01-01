#pragma once
// Corrections of the original's logic errors that Victor approved for play (docs/original-logic-quirks.md): the game
// runs them by default, with no setting. Everything that reproduces the original keeps its rules: replays and checkers
// never call initialize_rule_fixes, and the app keeps them off in a session being recorded (CM_AOT_LAUNCH_CAPTURE,
// CM_AOT_SEASON_REFERENCE), in the original match order (CM_MATCH_DAY_ORDER=original) and with any CM_*_ORIGINAL set.
// CM_RULE_FIXES=1/on or 0/off overrides all of it, for comparisons.
//
// Current fixes:
// - B3, captain selection (0x102102d0, 2026-12-20): the manager and player IDs determine the assessment
//   adjustment independently of the staff record's address.
// - B4, peak age (0x10131e10, 2026-12-02): a defender rating of 15 or more, not any nonzero one, gives the peak of 31.
// - B14, stats-less competition (0x100d5de0, 2026-12-04): a player's scaled rating skips the competition table when the
//   competition has no statistics object (HK in SI's 2002/03 data), where the original reads page zero.
// - B15, unscored slot offer (0x101aaa90, 2026-12-11): an offer filed for a club's own slot person, when the first
//   walk found nobody, gets score 0 instead of the stack word the original never wrote.
// - B16, club vacancies (0x101aaa90, 2026-12-21): store the actual leader's score. A club counts local
//   experience and titles for all coaches. Only unsolicited human approaches wait 60 days.
// - B17, board reviews (0x101a8ad0, 2026-12-24): rate the incumbent by current reputation without
//   a nationality penalty and compare against the same ranked candidates as an open club job.
// - B18, attendance (0x104b2730, 2026-12-27): stop the squared travel factor at zero so longer
//   trips cannot increase demand. This remains the fallback for unknown trips.
// - B19, attendance (0x104b0b90, 2026-12-28): use kilometres to the venue for either club when
//   coordinates are available. Retain event interest and rivalry bonuses.
// - B20, attendance (0x104b0b90, 2026-12-28): supplement verified city positions for
//   supporter trips without rewriting the database or save records.
// Approved 2027-01-01 for completed modules:
// - B30, visitor points (0x10381630): credit each manager's own season points.
// - B31, cup podium (0x10383410, 0x10383b70, 0x10384020): carry the actual club bonus into the report.
// - B32, team awards (0x1044aca0): fill a vacant starting place through compatible moves.
// - B33, World Cup (0x104455b0): rank substitutes by goals from the first pass.
// - B34, Polish and Russian monthly awards (0x106b3fc0, 0x106b47e0): start missing month tables.
// - B35, German Player of the Month (0x1043fda0): open both divisions to all ages.
// - B36, discipline (0x104537b0): keep the top fine category eligible for further draws.
namespace cm::aot {
bool rule_fixes_enabled();
// At the app's start (run_probe, aot_probe.cpp), before the game runs. Prints which rules the session runs.
void initialize_rule_fixes();
// A session that reproduces the original: a recording or season reference, the original match order, or any routine
// forced to its original (CM_*_ORIGINAL). The game-only changes (rule fixes, the rating cache) stay off in it.
bool session_reproduces_original();
}
