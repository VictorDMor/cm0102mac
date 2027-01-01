# The original's logic quirks: a catalogue (2026-12-02)

The original rules remain the reference for comparisons. Victor approves each correction for normal play
(`native/rule_fixes.hpp`). These include B4's peak age (2026-12-02), B14's stats-less competition (2026-12-04),
B15's unscored slot offer (2026-12-11), B3's captain selection (2026-12-20),
B16's club job offers (2026-12-21), B17's board reviews (2026-12-24),
B18's travel factor for match attendance (2026-12-27), B19's kilometre
curve for known trips and B20's city positions (2026-12-28). On 2027-01-01
Victor approved B30–B36 for the fully reconstructed modules. The same
fixtures still exercise the original behaviour with corrections disabled.

Two sources:

- **A. Reads of memory the game never wrote** (stale stack): `cm-world-replay --stack-audit-all` on the reference
  week, then one run per reader with its bytes replaced, first by noise and then by zero (`--scramble-stack 7`,
  `CM_STACK_SCRAMBLE_PCS`, `CM_STACK_SCRAMBLE_ZERO`). A reader matters when the end state (digest outside the
  stacks) changes.
- **B. Logic quirks the rewrites kept on purpose**, from `docs/cpp-rewrites.md`; only those that can reach
  simulation, money, contracts, saved data or what the player knows.

Measurements below compare both versions on the same inputs where available.

## A. Decisions on stale stack

There are 125 reader sites in the reference week. Noise on a single site changes the end state for 28 of them,
and the RNG stream for 4 of those. The other 97 read leftovers that nothing downstream uses. "Values" is the
number of distinct leftovers the site saw (12 means at least 12). The reader's PC is the last guest call before
the read, because native owners leave the PC there.

| Reader | Module, routine | Values | Noise | Zero | What it is (as far as read) |
| --- | --- | --- | --- | --- | --- |
| 0x101de39c, 0x101debac, 0x101dee8c | MATCH_ENG 0x101de340/0x101deb50/0x101dee30: the simulated events' per-player match-rating adjusters | 1 (0x1097) | RNG | RNG | Always the same leftover, from the word sort 0x107684c0. Deterministic in practice; a fix would change every simulated match from that point on. |
| 0x1011cdfc | GAME 0x1011c330 (daily pass over people, s2) | 1 (0) | RNG | same | Always 0 in practice. Inert. |
| 0x1029fa38 | MATCH_STATS 0x1029f920 | 2 (0x10be, 0x8288) | state | state | Sort leftovers. |
| 0x1043355c | WEATHER 0x10433410 (called by the match set-up) | 1 (0x8288) | state | state | Sort leftover. |
| 0x1007f448 | CONTRACT_MANAGER 0x1007f200 | 12 | state | state | The terms struct a caller passes is copied whole into a heap offer record; one word still holds a register that `register_club_interest`'s prologue saved there. Garbage stored in contract offers. |
| 0x1008198c | CONTRACT_MANAGER 0x10080d30 (proposal copy) | 12 | state | state | A proposal copied into a record together with bytes its builder never wrote. |
| 0x103750e4, 0x103751f0 | STAFF_CONTRACTS 0x10374f50 (proposal) | 8, 12 | state | state | Read-modify-writes a bitfield byte of an uninitialised local struct, keeping the garbage bits, and copies it into heap records (seen 8 vs 10). Contract flags carry noise. |
| 0x10372454 | STAFF_CONTRACTS 0x103723b0 (prepare) | 2 | state | state | Not read yet. |
| 0x1035f5d0 | SHORTLIST_MANAGER scan 0x1035e9f0: "is the candidate under contract to us" | 12 | state | state | The contract lookup (0x10082f20) reads a leftover; 178,504 reads a week. Can change which candidates a club considers. |
| 0x1035eabc | Same scan: the transfer-window test | 12 | state | state | The window's start date comes back through a struct with unwritten bytes. |
| 0x1035eb34 | Same scan, the window's end | 12 | state | same | Zero is harmless here. |
| 0x10369e54 | SHORTLIST_MANAGER 0x10369080 (interest score) | 12 | state | state | Date-struct padding copied into records. |
| 0x103e286c | TRANSFER_MANAGER 0x103e25d0 (a manager's approaches) | 12 | state | state | Inside a new offer's construction. Not read yet. |
| 0x10412954 | TRANSFER_OFFER 0x104126d0 (building an offer row) | 4 | state | state | The row's last byte (sp+0x53) is never written; the copy keeps what was there. |
| 0x104163d0, 0x1037f0e8, 0x104a0248, 0x1047ef50 | TRANSFER_OFFER, STAFF_CONTRACTS, LEAGUE season setup, CUP | 1-2 | state | same | Harmless when zeroed. LEAGUE: a fixture record's column 0 is never written. |
| 0x1048d000 | FIX_MAN 0x1048ce90 | 1 | state | state | Constant leftover. |
| 0x107769a4, 0x10776a40, 0x1074acd4, 0x1076b748, 0x105c5134, 0x10bf7bbc | MAIN file controller, GUI_UTILS, graph drawing, import glue | 12 | state | state | Screens and files, not the simulation. |

"State" means the end state's bytes changed, which includes leftovers merely copied into heap records. A reader that
changes a decision almost always changes the draws after it, and only the four "RNG" rows did.

The shortlist scan's readers are a date's padding (read 2026-12-02). At 0x1035f640 the scan asks 0x10717b20 for
today plus 200 days into an 8-byte date at sp+0x60 and copies it to sp+0x48. Byte +4 is written (always 0 in the
audit's values) and bytes +5 to +7 are not. The scan compares only the day and the year, so the leftover is copied
and never decides anything. 0x1035eabc, 0x1035eb34 and 0x10369e54 are the same kind of date copy.

In practice, the readers whose leftover varies feed **contract offers, staff contract flags, the shortlist scan
and transfer offers**. Those are the decisions that today depend on what ran before them, not on football. In the
reference week none of them changed a draw: the effect stays in records and may grow over a season.

**Injury note padding (2026-12-29).** [The note writer](../native/injury_unit_status.cpp)
at 0x10186cd0 sets a four-byte key, kind and strength, then copies eight bytes.
In the 20–28 August replay the last two bytes of five notes came from earlier
register saves. Restoring those saves changed ten bytes in memory. The import
and file-write digests stayed identical. No change in injury severity was observed.

## B. Logic quirks the rewrites kept

| # | Where | Quirk | Likely intent | Reach |
| --- | --- | --- | --- | --- |
| 1 | MATCH_MAN 0x10210c50, computer lineups (`PlaceSelection::fill_by_rating`) | The best score is not reset for each person. **No effect** (checked 2026-12-02): it is only consulted once the person has a place (`r26 != -1`), and then it is the person's own; the same holds per place in `assign_best_per_place`. | - | None. |
| 2 | Same routine | The occupant of a place is rated with the candidate's side record (match condition, minutes, match rating). **No effect in practice** (measured 2026-12-02 with a count variant): the comparison ran 256-511 times in the reference week and 2,048-4,095 times in the driven multi-league holiday to day 250, never with two different records: this phase runs without a side (pre-match), where both are 0. | Rate each player with his own record. | None seen. |
| 3 | MATCH_MAN 0x102102d0 (`best_person`) | The staff address changes the score of some candidates. [Fixed in play](#b3-captain-selection) on 2026-12-20. | Keep an imperfect assessment stable for each manager and player. | Captain choice, also used during lineup preparation. |
| 4 | GAME 0x10131e10, development of a person (3 passes a year, 120 days apart) | **Peak age** (fixed in play 2026-12-02) (measured 2026-12-02, see below): after the position tests (attacker or attacking midfielder 15+: 28, midfielder: 29, defensive midfielder: 30), a separate `if` sets 31 for a sweeper of 15+ **or any defender rating other than 0** (0x10132128: `extsb.; beq`). In the 33-34 band the anticipation and positioning gain (+0x1e, +0x39) is open to any nonzero goalkeeper rating, where the 30-32 band asks for 20, and has no cap at 15. The band's strength (+0x3d) loses a point on a sample that is *not* a multiple of three. Pace (+0x36) falls twice above 15 in the 35-37 band, acceleration (+0x1b) once. Age is the signed low byte of +0x5c, and 0x100c2800 reads r9/r10. | Defender 15+, like the sweeper; goalkeeper 20, like the 30-32 band. | Peak age: 57% of attackers and midfielders. The rest are small or none (below). |
| 5 | GAME 0x1013d7a0, squad dislikes | The first pass leaves r22 at 10, and the third uses it as a squad slot: the contract tested and flagged is squad slot 10's, not the person's. **Dead in practice** (measured 2026-12-02): the dislike is recorded, and the contract flagged unhappy with the captain, the vice-captain or a team-mate (0x1037fa80 ORs 0x2000/0x1000/0x800 into contract +0x50), only when the person's id plus the day modulo 14 is 0 (0x1013eb74: `add.; bne`), so only for person 0. 0x1013edd0 has the same test. In 246 days of the driven holiday, 192 people reached the test and none passed it. With `(id + day) % 14` 15 would have, all against a team-mate. | The person's own contract, each person once a fortnight. | None now. Fixed, about 20 flags a year across the world. |
| 6 | GAME 0x1013b040, competition money chain | The block that spreads a row's money exists twice and the copies differ: one multiplies by the competition factor, the other does not. Then the club's floor wins over its ceiling. | One rule for both. | No capture reaches it (end-of-season money). |
| 7 | SHORTLIST_MANAGER 0x10361490 (`assess_candidate_contribution`) | Takes the running best of the scan as an argument, so a candidate's assessment depends on the candidates scanned before him. **Not an error** (read 2026-12-02): the argument is a floor, not a budget. The judge's rating 0x10216830 returns -10000 as soon as its running average falls below the floor (best squared times 2.5e-5 over 4), and the assessment rejects a rating more than 10000 below the best. The recruitment callers pass the shortlist row's level in the same place. It is a deliberate shortcut that stops rating candidates who cannot win. | - | None as a fault. |
| 8 | fog_of_war 0x106fe820, the daily floor of what a human manager knows | A manager with no club knows everyone without a contract fully, because club 0 equals club 0. | Unemployed managers know nothing special. | Human managers between jobs. |
| 9 | DATABASE 0x1009fd98, virtual staff | The "clamp" sets the count to count + 0x52d + kept instead of clamping. Two resolve clears hit the neighbouring field. | A clamp. | Generated staff. |
| 10 | PLAYER_REGEN | The appender of list C tests list D's count. List A's removal leaves byte +0x19 of the vacated entry. Registration accepts an id equal to the people count. | Bounds and clean removals. | Retirements and newgens. |
| 11 | MANAGER_MANAGER 0x101af7cc | One conversion is `fsubs`, so that rule rounds the score to single precision first. A path with a null person+0xc reads the caller's r26. | Double precision; a guard. | Manager ratings. |
| 12 | media (the press) | Two history searches have no loop increment and look only at row 0. The managers-list loop compares a rating with itself plus 750 and never passes. 0x10698f50 keeps the previous row's manager for a person with no club. | Search all rows; a working comparison. | News stories (text, not simulation). |
| 13 | AWOL | `training_event` reads the staff id again after its calls. `fitness_event` retries forever when no reporter exists. | Read once; give up. | Staff absences. |
| 14 | DATABASE 0x100d5de0, a player's scaled rating (daily long-service review, 0x1011c330 s5) | Its big path (club reputation times 500 above the rating) asks COMP_STATS 0x10459b50 for the statistics object (+8) of the club's competition without testing it. SI's 2002/03 data puts HK (Iceland, club 4731) in competition 87, "Reserve", which has no statistics object, so the original reads page zero (0x10459bb4: `lwz r3,0x5cc(r27)`) and the port faults (Victor's careers on that data, 2026-12-03/04). **Fixed in play** (2026-12-04): such a competition takes the plain path, the rating with the contract's +-500 and no table; the original's null-answer path (an assertion box and a rating of 0, so 50 morale lost) was not chosen. 0x10122b68 calls 0x10459b50 the same way and has had a guard since 2026-11-26. | A guard. | HK's players, about one review in fifty a day each. 0x10459b50 has 163 call sites; HK's competition screens may fault the same way. |
| 15 | MANAGER_MANAGER 0x101aaa90, a club's next manager (the rematch block) | When the first walk of the people finds nobody and the club's first or second slot names the person, the offer is filed with its score word (sp+0x54) never written; 0x101ac280 then replaces the offer only for a candidate scoring above that leftover. **Fixed in play 2026-12-11** (score 0, Victor's choice; the backward walk, the other fallback, writes 100). No capture reaches 0x101aaa90, so the leftover's values are unknown. | A defined score. | Who replaces a vacancy's planned manager. |
| 16 | MANAGER_MANAGER 0x101aaa90, 0x101ac280, 0x101ad080, 0x101b0f90 and 0x10196390 | The search saves the previous leader's score, filters by nationality and decides whether a human would move. The daily check vetoes even a successful application in the first 90 days. | [Club hiring rules for play](#b16-club-job-offers), approved 2026-12-21. | Invitations and applications for club jobs worldwide. |
| 17 | MANAGER_MANAGER 0x101a8ad0, 0x101ad080 and 0x101abda0 | Changing only the incumbent's nationality can change a dismissal decision after three years in the job. | [Board reviews in play](#b17-board-reviews), approved 2026-12-24. | Club managers under review, both human and AI. |
| 18 | STADIUM 0x104b2730, called twice by 0x104b0b90 | Squaring a negative travel factor increases turnout on long trips. | [Stop at zero before squaring](#b18-travel-and-attendance), approved 2026-12-27. | Both clubs when the venue uses distance-based demand. |
| 19 | STADIUM 0x104b0b90 | A country adjustment of 2 divides demand by 9, so the 15% floor erases distance differences after B18. | [Use kilometres](#b19-trips-in-kilometres), approved 2026-12-28. | Both clubs, independently, for trips with known coordinates. |
| 20 | STADIUM attendance | Some stadium cities have missing or unreliable coordinates. | [Use reviewed positions](#b20-reviewed-city-positions), approved 2026-12-28. | Distance estimates for known venues. |
| 21 | STADIUM 0x104b05f0 | [The search skips its last row](#b21-last-stadium). | Consider every eligible stadium. | A free ground can be missed. |
| 22 | HOST_COUNTRY 0x1049e3d0 | [The writer ignores short transfers](#b22-short-host-calendar-writes). | Detect an incomplete calendar. | The next load can fail even after a successful close. |
| 23 | Shared path conversion 0x1074c5d0 | [The byte count wraps after 255](#b23-long-paths). | Check the encoded length before conversion. | A long path can appear empty to the file lookup. |
| 24 | FILE_LLIST 0x10748ce0 and 0x107495b0 | [A failed seek can leave the stream open](#b24-history-stream-left-open). | Close the stream after reporting the failure. | Repeated failures could consume available file handles. |
| 25 | FILE_LLIST 0x10749fd0 | [The reader ignores a short link](#b25-incomplete-history-link). | Require a complete link before following it. | A partial read can redirect the history to another record. |
| 26 | MATCH_ENG 0x101f5350 | [The second player checks the first player's record](#b26-contact-without-the-first-player). | Check the player being evaluated. | A controlled case faults when only the second player is present. |
| 27 | GUI_UTILS 0x1074aa90 | [A missing tab ID leaves the selected action unset](#b27-missing-tab-id). | Define a neutral appearance when the selection is absent. | The caller's register can change a tab's colour and marker. |
| 28 | GUI_UTILS 0x1074a650 and 0x1074aa90 | [A failed allocation still leads to a copy](#b28-missing-choice-buffer). | Stop before copying if the buffer is missing. | A nonempty grid or tab list can fault under allocation failure. |
| 29 | GUIO 0x10726ae0 | [Combined colour updates use the last selected colour](#b29-combined-colour-updates). | Convert one colour at a time. | Only single-bit masks at all six direct callers. |
| 30 | STAFF_RECORDS 0x10381630 | Both managers receive the home season points. | [Credit each manager separately](#b30-visiting-managers). | Club and international standings. |
| 31 | STAFF_RECORDS and MATCH_DAY 0x101ced90 | The match report overwrites the club bonus. | [Carry the earned bonus into the report](#b31-cup-podium). | Cup winners, runners-up and third place. |
| 32 | TEAM_AWARD 0x1044aca0 | A single move can leave a feasible eleven incomplete. | [Find a chain of compatible moves](#b32-team-selection). | Team awards with a vacant starting place. |
| 33 | NATION_AWARDS 0x104455b0 | Starters can fill all three places before substitutes are considered. | [Rank goals from the first pass](#b33-world-cup-golden-boot). | World Cup Golden Boot only. |
| 34 | POLAND_AWARDS and RUSSIA_AWARDS | Missing ratings tables suppress the monthly callback. | [Start the monthly table](#b34-monthly-awards-in-poland-and-russia). | Both divisions in each country, including existing careers. |
| 35 | GERMANY_AWARDS 0x1043fda0 | The second division applies a junior age limit. | [Use the ordinary player rule](#b35-german-player-of-the-month). | Second division Player of the Month. |
| 36 | COMP_STATS 0x104537b0 | Category four reads back as −4. | [Read the three bits as unsigned](#b36-discipline-fines). | Clubs receiving further cards above 140 points. |

Left out as not affecting play: file, path and save-dialog quirks (UTILS, FILE_SCREENS), the French "d'" rule
(NEWS_SCREENS), copies that skip padding (CLUB_HISTORY, MATCH_MAN 0x1020d7d0), and unreachable code (MATCH_MAN
0x10209d10, EUROPEAN_CUP's first draw, DISPUTE's wide-range sampler).

## B16 club job offers

The original club search can discard foreign candidates below 3,750 current reputation.
Across continents it can also require 4,250 world reputation and a club rated at least 4,750.
In play, new club vacancies use a common assessment for human and AI managers. Local jobs
use current reputation. Abroad, clubs use world reputation, or the higher of home and world
when the destination matches either nationality. The club still considers the role, age,
attributes and the size of the job. A new leader sets the score to beat. Ties keep the leader.

Either nationality gives full familiarity. Otherwise the [country adjustment](../native/engine/management/club_jobs.hpp)
starts at 10% of a positive score and falls linearly to zero over 1,095 days managing clubs
in that country. The club's country gets the credit for league and cup wins, including
continental and world cups. Credits add up and stop at full familiarity.

| Competition reputation | Months credited |
| --- | ---: |
| 0–5 | 3 |
| 6–9 | 6 |
| 10–13 | 12 |
| 14–17 | 18 |
| 18–20 | 36 |

The current appointment supplies the live days. Earlier spells and honours come from the
manager's existing staff history. A win must fall in a confirmed managerial spell with that
club. Runners-up, promotions and national teams add nothing. Missing or broken history
leaves only the live appointment. The reader makes no changes to the save format.

An unsolicited approach to a human manager requires 60 elapsed days in the current job.
The search allows moves at the same division level or higher, comparing club reputation
for moves between countries. Unemployed managers are available immediately. You can
apply from the first day, including to smaller clubs, with the usual risk to board trust.
The wait is checked when the club searches, so a successful application can reach the
inbox immediately when the decision falls due. AI managers retain their own willingness
to move. National team jobs keep their original rules.

## B17 board reviews

When a [board review](../native/manager_manager_review.cpp) reaches the replacement comparison,
the incumbent must beat the [best alternative](../native/manager_manager_rematch.cpp) by more
than 450 points to avoid dismissal. Earlier decisions about performance, board confidence
and the timing of a review still apply. Other paths can dismiss a manager without this comparison.

In play the board rates its current manager on the same scale as prospective replacements.
It uses current reputation and skips the new hire's country adjustment from day one. It
excludes the incumbent from the [ranked search](../native/manager_manager_rematch_search.cpp)
and applies B16's invitation and contract checks to the alternatives. If none qualifies,
this comparison keeps the incumbent. The search issues no offers and skips the fallback
picks and random second choice used to fill an actual vacancy.

In paired runs on fresh copies of the `multi-week` starting snapshot, only the human manager's
nationality changed. Each pair used three years in the job, a board rating of 2,500, current
reputation of 5,767 and the same initial draws. The generated original reproduced all ten
split decisions. At Plymouth the alternative scored 4,382. The incumbent scored 5,867
as English and 3,638 as Brazilian under the original rules, and 9,342 in both cases in play.

| Decision across 92 clubs in the English league system | Original | In play |
| --- | ---: | ---: |
| Dismissed both | 58 | 36 |
| Kept both | 24 | 56 |
| Kept only the English manager | 10 | 0 |
| Kept only the Brazilian manager | 0 | 0 |

The new scoring also kept the manager at 22 clubs that previously dismissed both.
Using the old candidate pool with the new scores gave the same decisions in this sample.
The test observed the dismissal queue before stubbing history file calls to check employment
and the resulting vacancy. These controlled reviews do not estimate dismissal rates over a season.

## B18 travel and attendance

The original [travel calculation](../native/engine/match/attendance.hpp) squares
`1 - distance / range`. At twice the range, the factor returns to 100% before
country adjustments. The B18 fallback stops at zero once the effective
distance reaches the range (7.5 in the game's coordinate units). Special round
scaling still runs first. The existing interest, competition and country floors,
the 15% minimum used by the attendance calculation and the stadium limits still apply.
Shared gates and fixtures without a venue bypass distance. Reference runs retain
the original curve.

## B19 trips in kilometres

In play each club with a known trip uses `1 / (1 + d / 500 + (d / 600)²)`
as its travel factor. Here `d` is the distance in kilometres after the
existing special round adjustment. This replaces the country divisor
and general travel floors for that club. Event and high-interest minimums,
rivalry bonuses, stadium allocations and the final draw still apply.
The caller retains both original travel calls and their stack effects.

In the [controlled Belo Horizonte fixture](../Tests/match/attendance/travel.cpp)
the visiting club has 5,000 potential travellers and a country adjustment
of 2. The home allocation stays at 12,000 and the last draw subtracts 27.

| Visiting supporters | km (rounded) | Original | B18 alone | B19 |
| --- | ---: | ---: | ---: | ---: |
| Rio de Janeiro | 333 | 750 | 750 | 2,534 |
| Fortaleza | 1,886 | 891 | 750 | 341 |
| Manaus | 2,558 | 2,455 | 750 | 205 |

The [fixture](../native/compat/match_attendance/demand.hpp) exposes
`travel_km(home)` for the trip from each club's stadium to the match venue.
It computes the [great-circle distance](../native/engine/match/city.hpp) on
demand from decimal degrees, using a spherical Earth with radius 6,371 km.
The same city record gives zero even when the coordinates are unknown.
Missing stadium or city records, invalid coordinates and the database's
empty pair `(0, 0)` left unresolved by B20 give no estimate between cities. This query
never samples substitute cities or writes a save field. For an unknown trip
the game keeps B18, including the original substitute draw if a city record
is missing. A sampled city cannot establish a kilometre distance.

## B20 reviewed city positions

For real grounds in play, the [attendance lookup](../native/compat/match_attendance/geography.hpp)
matches each city's own federation and name, including Brazilian state suffixes.
The list is compiled into the app. The original travel calls, database, RNG and
save fields stay untouched. A missing stadium or city never enters this lookup.

The [place list](../native/engine/match/attendance_places.inc) separates two cases.
The first set fills only `(0, 0)`. The second covers individually reviewed errors
and replaces a valid position only when at least 100 km away. For example, the
longitude of Matosinhos has the wrong sign. Keeping Porto's position fixed gives
a 6.5 km trip instead of 1,447.5 km. The same controlled 5,000 away supporters
then yield 4,935 visitors instead of 514. Unmatched cities retain their data.

Coordinates and folded place names are adapted from [GeoNames cities500](https://www.geonames.org/export/)
(2026-12-28, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)). Comments give
GeoNames IDs and cross-checks. For blanks, require a unique place in the federation
and corroboration within 10 km by [UN/LOCODE 2025-1](https://unlocode.unece.org/publications/)
or another edition. Exclude ambiguous names and conflicting positions.
For [Cali](https://cdn.conmebol.com/wp-content/uploads/2022/09/ESPANOL-Revista-Medica-CA-FEM-2022.pdf#page=14)
the CONMEBOL venue list supplies the second identification. It also confirms
the short name of [Santa Cruz de la Sierra](https://cdn.conmebol.com/wp-content/uploads/2026/05/Hospitales-de-referencia-competencias-CONMEBOL-2026.pdf#page=32).
Additional checks for misplaced cities include [Guará](https://www.codeplan.df.gov.br/documents/d/codeplan/guara#page=30),
[Port Louis](https://ungegn.un.org/dashboard/cities/details?id=36) and
[Sestao](https://www.geonames.org/11994733/sestao.html).

## B21 last stadium

**Preserved, 2026-12-28.** The candidate scan stops before scoring the last
physical row. With one available stadium in a one-row index, the search
returns no ground. With two more rows after that stadium, the same search
selects it. A caller may still choose a ground through a fallback.
The [stadium world check](../Tests/stadium/world.cpp) exercises both layouts.

## B22 short host calendar writes

**Preserved, 2026-12-28.** The writer returns the close result even if the
two-byte count or the 40-byte rows were only partly written. For example,
if the header declares three rows and only two reach the file, a successful
close can mask the missing row. The reader checks the count and rejects
that truncated data. The [archive cases](../Tests/host_country/component.cpp)
simulate short transfers and close errors. They establish the failure mode,
not the frequency of real save failures.

## B23 long paths

**Preserved, 2026-12-28.** The converter copies bytes up to the first zero
and writes the length in one byte. For inputs of 255, 256 and 257 bytes,
the file lookup sees lengths of 255, 0 and 1. The [conversion tests](../Tests/file_open/component.cpp)
use allocated buffers large enough for each input. No career capture has
established that such a path reaches the converter during play. The final
stream open still receives the original C string.

## B24 history stream left open

**Preserved, 2026-12-29.** When adding to an existing chain, both writers
open the file, seek to the current tail and report an error if the seek
fails. That exit skips the close. A failure seeking to a reusable successor
does close the stream. The [write tests](../Tests/file_llist/component.cpp)
inject both failures and check the call order.

## B25 incomplete history link

**Preserved, 2026-12-29.** Each history row ends with the byte offset of
the next row. The reader checks the row transfer but follows the link even
if the four-byte transfer was short. In a [controlled case](../Tests/file_llist/component.cpp),
only the first two bytes of the link to offset 64 arrive. The other two
bytes retain 32 from the stack. The reader seeks to 32 and can return a
different, valid row. The frequency of these I/O failures in play is unknown.

## B26 contact without the first player

**Preserved, 2026-12-29.** When evaluating the second player in a contact,
the game first reads the record at offset 0x70 of the first player.
If only the second player is present, both implementations try to read
address 0x70. The [contact cases](../native/match_eng_contact_checks.cpp)
require that exact fault on both sides. Whether a live match can supply
this combination remains unconfirmed.

## B27 missing tab ID

**Preserved, 2026-12-29.** The tab builder looks up the selected ID and
keeps its action in register r22. If the ID is absent, r22 still holds
the caller's value. In a [paired test](../Tests/gui_utils/component.cpp),
the IDs are 901, 902 and 903, the actions are 41, 41 and 42, and the
selection is 999. With r22 set to 41, the last tab gets type 0x4002.
With 42 it gets type 2 and another colour. GUIO checks that extra bit
when drawing a marker at 0x10726424. Both controls keep action 42.
The test establishes a drawing difference. Whether a live screen can
pass a missing ID or a click would behave differently remains unknown.

## B28 missing choice buffer

**Preserved, 2026-12-29.** Both builders copy the choices into a temporary
array. When the allocator returns zero and the count is positive, the
first copy writes to address zero. The [failure tests](../Tests/gui_utils/component.cpp)
force this result for each builder and compare the calls and partial memory
at the fault. The captures do not establish that allocation fails in play.

## B29 combined colour updates

The [control colour converter](../native/compat/guio/records.hpp) reads all
selected fields before converting any of them. In a [controlled panel](../Tests/area_guio/world.cpp)
with red, green and blue source values, mask 7 writes the converted blue
to all three fields on both routes. The [display interpreter](../native/display_interpreter.cpp)
and [builder](../native/display_interpreter_build.cpp) pass 1, 2 or 4 at
each of their six direct sites. Each call therefore reads and writes one
field. Keep this as a compatibility note unless a caller with a combined
mask is found.

## B30 visiting managers

The original season additions at 0x10381b3c and 0x10381b4c reuse the
home score. Of 436 results with two managers in the long recording,
245 overcredited and 189 undercredited the visitor. In the
[Derby–Arsenal check](../Tests/staff_records/world.cpp), a 3–0 away win
earns 1,944 points. The visitor starts on 558 and now submits 2,502 to
the national Hall of Fame. Adding Derby's 136 produced 694. The separate
calendar ranking still gets 4,217. The [result](../native/compat/staff_records/result.hpp)
also credits the visiting manager when there is no home manager.

On copies of all 436 results, both season credits now equal the points
earned. In the earlier controlled English election using only 18 league
results, correcting the visiting credits moved Chelsea from 4,725 to
6,403 and Leeds from 7,030 to 5,299. Chelsea took third and the associated
1,000 board points. Those partial standings illustrate the effect on a vote.

## B31 cup podium

The [final](../native/compat/staff_records/finals.hpp) credits the club
immediately. Match day then applies a pending rating from the report.
In play that target includes the actual bonus, limited by the competition
threshold and by 750, 350 or 200 for the three places. The combined
rating stays between 1 and 10,000. A [controlled winner](../Tests/staff_records/world.cpp)
at 6,200 reaches 6,950 and finishes on 6,969 after a 19-point match gain.
The original report left 6,219. Above the threshold the same match still
takes 8,498 to 8,517.

## B32 team selection

The [selector](../native/compat/team_award/selection.hpp) keeps direct
placements and successful single moves. If a starting place is still
empty, it searches in formation order for the shortest chain of compatible
moves. It commits the moves only after finding a vacancy, keeping each
player's grade, club and shirt. The [English league fixture](../Tests/team_award/midfield.hpp)
requires a central player to go wide and a winger to change sides.
The team file now contains eleven starters and seven reserves. The
individual file grows from ten awards to eleven. An unreachable wing
remains vacant.

The same fixture checks all 2,401 sets of four midfield profiles with
at least one of left, right or centre. Trying all 24 assignments per set
finds 1,593 complete midfields. The original fills 1,551. Play fills all
1,593 and reaches the maximum possible count for the other 808.

## B33 World Cup Golden Boot

The [shared selector](../native/nation_awards_players.cpp) relaxes the
minimum number of starts only after allocating places. For the World
Cup goal prize, play accepts zero starts on the first pass. In the
[controlled tournament](../Tests/tournament_awards/cup.hpp), Amoroso
scores four in 135 minutes off the bench. He now wins ahead of three
and two goals. The original podium had three, two and one. The same
rule covers eight goals in seven appearances. Sorting and all other
prizes retain their eligibility rules.

## B34 monthly awards in Poland and Russia

Both [groups](../native/compat/domestic_awards/constructor.hpp) register
monthly prizes. The shared daily update skips a group without a ratings
table. Play creates a missing table for the current month, including
after a successful load with a zero presence byte. There is no attempt
to recreate past results. If the table is present, the existing loader
retains its date, appearances and grades. The [archive checks](../Tests/domestic_awards/month_archive.hpp)
compare both writers, both readers and allocation failure. The original
reader accepts the standard optional table.

The [monthly selectors](../native/compat/domestic_awards/month.hpp)
align the award calendar at the first eligible month of a new season.
Russia has no annual calendar advance. A controlled 13-month sequence
checks both [Russian player awards](../Tests/domestic_awards/play.hpp)
from April through November except June, and both [Polish manager
awards](../Tests/domestic_awards/turnover.hpp) from July through May.
These tests hold eligibility constant and isolate month-end processing.

## B35 German Player of the Month

Both German titles, 57 and 58, reward the ordinary player of the month.
The [second call](../native/compat/domestic_awards/month.hpp) now uses
the same unrestricted age as the first. In the [two-division check](../Tests/domestic_awards/limits.hpp),
three seniors average 9, 8 and 7 across three appearances each. Division
two used to give no prize, or reward a 20-year-old averaging 6. Both
divisions now reward 9. England's and Scotland's junior awards still stop
at 20 and 21 respectively.

## B36 discipline fines

The [competition result](../native/comp_stats_result.cpp) counts one
point per yellow and four per red. At a club reputation of 9,047 the
first three fines are 29,641, 55,235 and 115,470 at 66, 91 and 116
points. Above 140 a further booking or dismissal triggers a one-in-ten
draw for 115,470. The fourth payment increments the category to four,
which the original reads as negative on subsequent matches. Play keeps
the category at four and continues drawing once per eligible result.
Existing reset logic and neighbouring flags are unchanged. The
[balance and ledger checks](../Tests/match/discipline_fines.cpp) cover
both outcomes and a match without cards.

## B3 captain selection

When the judging rating is below the player ID modulo 20, the original uses the signed staff address
modulo 20 to adjust the score. In play, [the rule](../native/engine/match/captain.hpp) combines the
person IDs of the manager and player.
If only the staff record is available, its own ID identifies the evaluator. No staff means no adjustment.
The five observed steps (+10%, +6%, +2%, −2%, −6%), truncation and first-on-tie rule stay intact.
This calculation consumes no random draws and adds no saved state.

With 16 candidates per club and eight placements of the same records, the original changed its choice
for 169 of 1,276 lists across three captured worlds. The correction changed none on relocation.
This measures the selector in isolation. It does not estimate how often captains change over a season.

In a separate comparison on `ref-week`, both rules rated the same candidates while the game kept
the original choice. The new rule would have changed 12 of 808 preliminary picks and 8 of 808
captain picks among the starters. The preliminary pick at side +0x40 can add 100 to the placement
modifier (`Placement::side_and_nation`). Letting just the first changed pick through replaced one
starter. Replays therefore keep the original decisions so later events can follow the recording.

## B4 measured (2026-12-02)

A count variant of 0x10131e10 (not kept; it left the reference week's digest unchanged) on the reference week and on two
driven multi-league holidays to day 500, one with the original peak and one with the fixed peak (defender 15+). The
attribute names follow the community's player-file layout from +0x0f (goalkeeper, sweeper, defender, defensive
midfielder, midfielder, attacking midfielder, attacker, ...); the goalkeeper's handling and reflexes being pulled
together at +0x2a/+0x3a agree with it.

- **Peak age.** About 78,000 development passes in the run: 32% had peak 31 instead of 28 (16,435), 29 (7,919) or
  30 (687). Of the players whose positions give 28-30, 57% have a defender rating of 1-14, and so get 31; the other
  43% (defender 0) keep their peak. The change in current ability per pass, original against fixed (± one
  standard error about 0.12):

  | Age | 20 | 24 | 27 | 28 | 29 | 30 | 31 | 32 | 34 |
  | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
  | Affected, original | +3.2 | +3.1 | +2.6 | +2.6 | +2.1 | +1.8 | -0.1 | -1.2 | -3.4 |
  | Affected, fixed | +2.7 | +2.5 | +2.0 | +0.9 | -0.5 | -2.0 | -3.1 | -3.7 | -5.8 |
  | Control (defender 0), original | +2.4 | +2.0 | +1.1 | +0.4 | -0.5 | -1.6 | -2.6 | -3.7 | -5.2 |

  The control group does not move with the fix (every difference within two standard errors), and the fixed affected
  players follow the control's curve. With the original, an affected striker still gains about 5 points of current
  ability a year at 30, where his peers without a defender rating lose about 5. By 31 the gap is about 30 points,
  after a slightly faster rise before 28.
- **33-34 band gate.** 38% of the gate's openings came only from the nonzero goalkeeper rating, giving 113 extra
  points of anticipation or positioning in 500 days. Nine went past 15, the 30-32 band's cap. Small.
- **Strength at 33-34.** 56 cases in 500 days: 41 lost the point with the original test, 15 would with the others'
  test. Small.
- **Pace twice at 35-37.** 91 cases, 24 extra points lost. Small.
- **r9/r10 at 0x100c2800 and the signed age byte.** Garbage in r9/r10 before the call leaves the reference week's
  digest unchanged. No age reaches 128. Inert.

## Next, if a quirk is chosen

1. Build its fix as a variant that the original order never takes.
2. Run both over the same captures: the reference week, the multi-week capture and the driven holiday with a
   fixed clock.
3. Compare what the player would see: lineups (players in their best positions), ratings and ages over a season,
   contract terms, and shortlist picks.
4. Only then put it behind a setting.

Ranked by how visible each one should be in play: B4's peak age (measured: large; fixed in play), A's
staff-contract flag bits with B9 (contract and staff terms). Read or measured as not mattering: B1, B2, the rest of
B4, B5 (dead behind a second error; fixing both would add about 20 events a year), B7 (intended) and the shortlist
scan's date padding.
